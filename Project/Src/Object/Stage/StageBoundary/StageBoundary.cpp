#include "StageBoundary.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "../../../pch.h"

namespace
{
	// 床があるかを調べるマスの大きさ
	constexpr float CELL = 100.0f;

	// 外周のうち、これより短い辺はまとめる
	constexpr float EDGE_MIN = 400.0f;

	// 床がない所にかかる壁を、内側へずらす刻みと上限
	constexpr float INSET_STEP = 50.0f;
	constexpr float INSET_MAX = 3000.0f;

	// 床の端から、さらに内側へ離す距離（キャラクターの半径より少し大きく）
	constexpr float MARGIN = 60.0f;

	// 床の有無のマス目
	struct FloorMap
	{
		float minX = 0.0f;
		float minZ = 0.0f;
		int width = 0;
		int height = 0;
		std::vector<char> cells;

		// 周りのマスも含めて、床があるか（タイルの細い隙間は、床があるとみなす）
		bool HasFloor(float x, float z) const
		{
			const int cx = static_cast<int>(std::floor((x - minX) / CELL));
			const int cz = static_cast<int>(std::floor((z - minZ) / CELL));
			for (int dz = -1; dz <= 1; dz++) {
				for (int dx = -1; dx <= 1; dx++) {
					const int ix = cx + dx;
					const int iz = cz + dz;
					if (ix < 0 || iz < 0 || ix >= width || iz >= height) { continue; }
					if (cells[iz * width + ix]) { return true; }
				}
			}
			return false;
		}
	};

	float Turn(const Vector3& o, const Vector3& a, const Vector3& b)
	{
		return (a.x - o.x) * (b.z - o.z) - (a.z - o.z) * (b.x - o.x);
	}

	// 上から見た外周（凸包。反時計回り）
	std::vector<Vector3> MakeHull(std::vector<Vector3> points)
	{
		std::sort(points.begin(), points.end(), [](const Vector3& a, const Vector3& b) {
			return (a.x != b.x) ? a.x < b.x : a.z < b.z;
		});

		std::vector<Vector3> hull;
		for (int side = 0; side < 2; side++) {
			const size_t start = hull.size();
			for (const Vector3& p : points) {
				while (hull.size() >= start + 2 && Turn(hull[hull.size() - 2], hull.back(), p) <= 0.0f) { hull.pop_back(); }
				hull.push_back(p);
			}
			hull.pop_back();
			std::reverse(points.begin(), points.end());
		}

		// 短い辺をまとめる
		std::vector<Vector3> result;
		for (const Vector3& p : hull) {
			if (result.empty() || (p - result.back()).LengthSq() >= EDGE_MIN * EDGE_MIN) { result.push_back(p); }
		}
		return result;
	}
}

void StageBoundary::Build(const void* newOwner, int modelHandle)
{
	walls.clear();
	owner = newOwner;

	const MV1_REF_POLYGONLIST ref = MV1GetReferenceMesh(modelHandle, -1, TRUE, TRUE);
	if (ref.PolygonNum <= 0 || ref.Polygons == nullptr || ref.Vertexs == nullptr) { return; }

	// 床がある所に印を付ける
	FloorMap map;
	map.minX = ref.MinPosition.x;
	map.minZ = ref.MinPosition.z;
	map.width = static_cast<int>((ref.MaxPosition.x - ref.MinPosition.x) / CELL) + 1;
	map.height = static_cast<int>((ref.MaxPosition.z - ref.MinPosition.z) / CELL) + 1;
	map.cells.assign(static_cast<size_t>(map.width) * map.height, 0);

	std::vector<Vector3> points;
	points.reserve(static_cast<size_t>(ref.PolygonNum) * 3);

	for (int i = 0; i < ref.PolygonNum; i++) {

		Vector3 p[3];
		for (int k = 0; k < 3; k++) {
			p[k] = Vector3(ref.Vertexs[ref.Polygons[i].VIndex[k]].Position);
			p[k].y = 0.0f;
			points.push_back(p[k]);
		}

		const int x0 = static_cast<int>(((std::min)({ p[0].x, p[1].x, p[2].x }) - map.minX) / CELL);
		const int x1 = static_cast<int>(((std::max)({ p[0].x, p[1].x, p[2].x }) - map.minX) / CELL);
		const int z0 = static_cast<int>(((std::min)({ p[0].z, p[1].z, p[2].z }) - map.minZ) / CELL);
		const int z1 = static_cast<int>(((std::max)({ p[0].z, p[1].z, p[2].z }) - map.minZ) / CELL);

		for (int z = (std::max)(0, z0); z <= (std::min)(map.height - 1, z1); z++) {
			for (int x = (std::max)(0, x0); x <= (std::min)(map.width - 1, x1); x++) {

				char& cell = map.cells[static_cast<size_t>(z) * map.width + x];
				if (cell) { continue; }

				// マスの中心が三角形の中にあるか
				const Vector3 center(map.minX + (x + 0.5f) * CELL, 0.0f, map.minZ + (z + 0.5f) * CELL);
				const float a = Turn(p[0], p[1], center);
				const float b = Turn(p[1], p[2], center);
				const float c = Turn(p[2], p[0], center);
				if ((a >= 0.0f && b >= 0.0f && c >= 0.0f) || (a <= 0.0f && b <= 0.0f && c <= 0.0f)) { cell = 1; }
			}
		}
	}

	const std::vector<Vector3> hull = MakeHull(points);
	if (hull.size() < 3) { return; }

	// 外周の辺ごとに壁を作る
	for (size_t i = 0; i < hull.size(); i++) {

		const Vector3 edge = (hull[(i + 1) % hull.size()] - hull[i]).Normalized();

		Wall wall;
		wall.point = hull[i];
		wall.inward = Vector3(-edge.z, 0.0f, edge.x);
		walls.push_back(wall);
	}

	// 壁の真下に床がない所があれば、なくなるまで内側へずらす
	const auto isInside = [](const Vector3& pos, size_t ignore) {
		for (size_t i = 0; i < walls.size(); i++) {
			if (i != ignore && (pos - walls[i].point).Dot(walls[i].inward) < 0.0f) { return false; }
		}
		return true;
	};

	const float reach = (ref.MaxPosition.x - ref.MinPosition.x) + (ref.MaxPosition.z - ref.MinPosition.z);

	for (size_t i = 0; i < walls.size(); i++) {

		const Vector3 along(walls[i].inward.z, 0.0f, -walls[i].inward.x);

		for (float inset = 0.0f; inset < INSET_MAX; inset += INSET_STEP) {

			bool allFloor = true;
			for (float d = -reach; d <= reach && allFloor; d += CELL) {
				const Vector3 pos = walls[i].point + along * d;
				if (isInside(pos, i) && !map.HasFloor(pos.x, pos.z)) { allFloor = false; }
			}
			if (allFloor) { break; }

			walls[i].point += walls[i].inward * INSET_STEP;
		}
	}

	for (Wall& wall : walls) { wall.point += wall.inward * MARGIN; }
}

void StageBoundary::Clear(const void* target)
{
	if (owner != target) { return; }

	walls.clear();
	owner = nullptr;
}

bool StageBoundary::Clamp(Vector3& pos, Vector3& velocity)
{
	bool hit = false;

	// 角では2枚の壁に当たるので、2回調べる
	for (int pass = 0; pass < 2; pass++) {
		for (const Wall& wall : walls) {

			const float distance = (pos - wall.point).Dot(wall.inward);
			if (distance >= 0.0f) { continue; }

			pos -= wall.inward * distance;

			const float outSpeed = velocity.Dot(wall.inward);
			if (outSpeed < 0.0f) { velocity -= wall.inward * outSpeed; }

			hit = true;
		}
	}

	return hit;
}