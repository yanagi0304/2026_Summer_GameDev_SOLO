#include "CutMesh.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <tuple>

namespace
{
	// この距離より近い頂点は、同じ位置とみなす（法線やUVの違いで分かれた頂点をつなぐ）
	constexpr float WELD_SIZE = 0.01f;

	// かたまりが別のかたまりの部品かを調べるときの余裕
	constexpr float CONTAIN_MARGIN = 0.1f;

	// グループの代表番号を返す（Union-Find）
	size_t FindRoot(std::vector<size_t>& parent, size_t i)
	{
		while (parent[i] != i) {
			parent[i] = parent[parent[i]];
			i = parent[i];
		}
		return i;
	}

	void Unite(std::vector<size_t>& parent, size_t a, size_t b)
	{
		parent[FindRoot(parent, a)] = FindRoot(parent, b);
	}

	// かたまりを囲む箱
	struct Bounds
	{
		Vector3 minPos;
		Vector3 maxPos;
		bool valid = false;

		void Add(const Vector3& p)
		{
			if (!valid) {
				minPos = p;
				maxPos = p;
				valid = true;
				return;
			}

			minPos.x = (std::min)(minPos.x, p.x);
			minPos.y = (std::min)(minPos.y, p.y);
			minPos.z = (std::min)(minPos.z, p.z);
			maxPos.x = (std::max)(maxPos.x, p.x);
			maxPos.y = (std::max)(maxPos.y, p.y);
			maxPos.z = (std::max)(maxPos.z, p.z);
		}

		// 相手が自分の部品か（真上から見て内側にあり、高さが重なっている）
		// 屋上に載っていて上へはみ出す部品も、部品とみなす
		bool HasPart(const Bounds& o) const
		{
			return o.minPos.x >= minPos.x - CONTAIN_MARGIN && o.maxPos.x <= maxPos.x + CONTAIN_MARGIN
				&& o.minPos.z >= minPos.z - CONTAIN_MARGIN && o.maxPos.z <= maxPos.z + CONTAIN_MARGIN
				&& o.minPos.y <= maxPos.y + CONTAIN_MARGIN && o.maxPos.y >= minPos.y - CONTAIN_MARGIN;
		}
	};
}

std::vector<CutMesh> CutMesh::SplitIslands(void) const
{
	std::vector<size_t> parent(vertices.size());
	std::iota(parent.begin(), parent.end(), static_cast<size_t>(0));

	// 同じ位置の頂点をつなぐ
	std::map<std::tuple<long long, long long, long long>, size_t> welded;

	for (size_t i = 0; i < vertices.size(); i++) {

		const Vector3& p = vertices[i].pos;
		const auto key = std::make_tuple(
			std::llround(p.x / WELD_SIZE),
			std::llround(p.y / WELD_SIZE),
			std::llround(p.z / WELD_SIZE));

		const auto result = welded.emplace(key, i);
		if (!result.second) { Unite(parent, i, result.first->second); }
	}

	// 同じ三角形の頂点をつなぐ
	for (const CutSubMesh& sub : subMeshes) {
		for (size_t i = 0; i + 2 < sub.indices.size(); i += 3) {
			Unite(parent, sub.indices[i], sub.indices[i + 1]);
			Unite(parent, sub.indices[i], sub.indices[i + 2]);
		}
	}

	// かたまりごとの範囲（三角形に使われている頂点だけ数える）
	std::map<size_t, Bounds> bounds;

	for (const CutSubMesh& sub : subMeshes) {
		for (const unsigned int index : sub.indices) {
			bounds[FindRoot(parent, index)].Add(vertices[index].pos);
		}
	}

	// 別のかたまりの部品になっているかたまりは、本体へまとめる
	for (const auto& inner : bounds) {
		for (const auto& outer : bounds) {

			if (inner.first == outer.first) { continue; }
			if (!outer.second.HasPart(inner.second)) { continue; }

			Unite(parent, inner.first, outer.first);
			break;
		}
	}

	// かたまりごとのメッシュに振り分ける
	std::vector<CutMesh> result;
	std::map<size_t, size_t> islandOf;
	std::vector<int> newIndex(vertices.size(), -1);

	for (const CutSubMesh& sub : subMeshes) {
		for (size_t i = 0; i + 2 < sub.indices.size(); i += 3) {

			const size_t root = FindRoot(parent, sub.indices[i]);

			const auto it = islandOf.emplace(root, result.size());
			if (it.second) { result.emplace_back(); }

			CutMesh& island = result[it.first->second];

			if (island.subMeshes.empty() || island.subMeshes.back().materialIndex != sub.materialIndex) {
				island.subMeshes.emplace_back(sub.materialIndex);
			}

			for (size_t k = 0; k < 3; k++) {

				const unsigned int src = sub.indices[i + k];

				if (newIndex[src] < 0) {
					newIndex[src] = static_cast<int>(island.vertices.size());
					island.vertices.push_back(vertices[src]);
				}

				island.subMeshes.back().indices.push_back(static_cast<unsigned int>(newIndex[src]));
			}
		}
	}

	return result;
}

float CutMesh::SurfaceArea(bool excludeCap) const
{
	float total = 0.0f;

	for (const CutSubMesh& sub : subMeshes) {

		// フタは元のモデルに無かった面なので、損傷率には含めない
		if (excludeCap && sub.materialIndex == -1) { continue; }

		// 3つで1三角形。端数は無視する
		for (size_t i = 0; i + 2 < sub.indices.size(); i += 3) {

			const Vector3& a = vertices[sub.indices[i]].pos;
			const Vector3& b = vertices[sub.indices[i + 1]].pos;
			const Vector3& c = vertices[sub.indices[i + 2]].pos;

			// 外積の長さは平行四辺形の面積なので、半分にすると三角形の面積
			total += (b - a).Cross(c - a).Length() * 0.5f;
		}
	}

	return total;
}

void CutMesh::ToPositionsAndIndices(std::vector<Vector3>& outPositions, std::vector<unsigned int>& outIndices) const
{
	outPositions.clear();
	outIndices.clear();

	outPositions.reserve(vertices.size());
	for (const CutVertex& vertex : vertices) { outPositions.emplace_back(vertex.pos); }

	for (const CutSubMesh& sub : subMeshes) {
		outIndices.insert(outIndices.end(), sub.indices.begin(), sub.indices.end());
	}
}

CutMesh CutMesh::MakeBox(const Vector3& size)
{
	CutMesh mesh;
	CutSubMesh sub(0);

	const float half[3] = { size.x * 0.5f, size.y * 0.5f, size.z * 0.5f };

	// 面内の4隅（-1 or +1）
	const float cornerU[4] = { -1.0f,  1.0f, 1.0f, -1.0f };
	const float cornerV[4] = { -1.0f, -1.0f, 1.0f,  1.0f };

	// X,Y,Z軸ごとに +面 と -面 を作る
	for (int axis = 0; axis < 3; axis++) {

		const int uAxis = (axis + 1) % 3;
		const int vAxis = (axis + 2) % 3;

		for (int sign = -1; sign <= 1; sign += 2) {

			const unsigned int base = static_cast<unsigned int>(mesh.vertices.size());

			for (int c = 0; c < 4; c++) {
				float p[3] = {};
				float n[3] = {};

				p[axis] = half[axis] * static_cast<float>(sign);
				p[uAxis] = half[uAxis] * cornerU[c];
				p[vAxis] = half[vAxis] * cornerV[c];

				n[axis] = static_cast<float>(sign);

				CutVertex vertex;
				vertex.pos = Vector3(p[0], p[1], p[2]);
				vertex.normal = Vector3(n[0], n[1], n[2]);
				vertex.u = (cornerU[c] + 1.0f) * 0.5f;
				vertex.v = (cornerV[c] + 1.0f) * 0.5f;

				mesh.vertices.push_back(vertex);
			}

			// 巻き順は確認用なので厳密ではない（切断の計算には影響しない）
			if (sign > 0) {
				sub.indices.insert(sub.indices.end(), { base, base + 1, base + 2, base, base + 2, base + 3 });
			}
			else {
				sub.indices.insert(sub.indices.end(), { base, base + 2, base + 1, base, base + 3, base + 2 });
			}
		}
	}

	mesh.subMeshes.push_back(sub);

	return mesh;
}

void CutMesh::DrawWire(unsigned int color, const Vector3& offset) const
{
	for (const CutSubMesh& sub : subMeshes) {
		for (size_t i = 0; i + 2 < sub.indices.size(); i += 3) {

			const Vector3 p0 = vertices[sub.indices[i + 0]].pos + offset;
			const Vector3 p1 = vertices[sub.indices[i + 1]].pos + offset;
			const Vector3 p2 = vertices[sub.indices[i + 2]].pos + offset;

			DrawLine3D(p0.ToVECTOR(), p1.ToVECTOR(), color);
			DrawLine3D(p1.ToVECTOR(), p2.ToVECTOR(), color);
			DrawLine3D(p2.ToVECTOR(), p0.ToVECTOR(), color);
		}
	}
}
