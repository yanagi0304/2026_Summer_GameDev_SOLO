#pragma once

#include <algorithm>
#include <map>
#include <utility>
#include <vector>

#include "../../../Common/Vector3.h"

// 立体の煙に使う、半径1の球を作る
// 正二十面体の面を subdivide 回細かく分けるので、頂点が均等に並ぶ
// (分割2回で162頂点、3回で642頂点)
inline void CreateSphereMesh(int subdivide, std::vector<Vector3>& points, std::vector<int>& triangles)
{
	const float g = 1.6180339f;
	const Vector3 base[12] =
	{
		{ -1.0f, g, 0.0f }, { 1.0f, g, 0.0f }, { -1.0f, -g, 0.0f }, { 1.0f, -g, 0.0f },
		{ 0.0f, -1.0f, g }, { 0.0f, 1.0f, g }, { 0.0f, -1.0f, -g }, { 0.0f, 1.0f, -g },
		{ g, 0.0f, -1.0f }, { g, 0.0f, 1.0f }, { -g, 0.0f, -1.0f }, { -g, 0.0f, 1.0f },
	};

	points.clear();
	for (const Vector3& point : base) { points.push_back(point.Normalized()); }

	triangles =
	{
		0, 11, 5,	0, 5, 1,	0, 1, 7,	0, 7, 10,	0, 10, 11,
		1, 5, 9,	5, 11, 4,	11, 10, 2,	10, 7, 6,	7, 1, 8,
		3, 9, 4,	3, 4, 2,	3, 2, 6,	3, 6, 8,	3, 8, 9,
		4, 9, 5,	2, 4, 11,	6, 2, 10,	8, 6, 7,	9, 8, 1,
	};

	for (int level = 0; level < subdivide; ++level)
	{
		// 同じ辺の中点は、1つの頂点を共有する
		std::map<std::pair<int, int>, int> middles;
		const auto middle = [&](int a, int b)
		{
			const std::pair<int, int> key = (std::minmax)(a, b);
			const auto found = middles.find(key);
			if (found != middles.end()) { return found->second; }

			const Vector3 point = (points[a] + points[b]).Normalized();
			points.push_back(point);
			const int index = static_cast<int>(points.size()) - 1;
			middles.emplace(key, index);
			return index;
		};

		std::vector<int> next;
		for (size_t i = 0; i < triangles.size(); i += 3)
		{
			const int a = triangles[i];
			const int b = triangles[i + 1];
			const int c = triangles[i + 2];
			const int ab = middle(a, b);
			const int bc = middle(b, c);
			const int ca = middle(c, a);
			next.insert(next.end(), { a, ab, ca,	b, bc, ab,	c, ca, bc,	ab, bc, ca });
		}
		triangles = std::move(next);
	}
}
