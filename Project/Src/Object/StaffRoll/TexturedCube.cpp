#include "TexturedCube.h"

namespace
{
	// 面ごとの明るさ(正面・上・下・横・奥)
	constexpr float FRONT_BRIGHT = 1.0f;
	constexpr float TOP_BRIGHT = 0.8f;
	constexpr float BOTTOM_BRIGHT = 0.45f;
	constexpr float SIDE_BRIGHT = 0.6f;
	constexpr float BACK_BRIGHT = 0.4f;

	// 1面 = 三角形2つ = 頂点6個
	constexpr int FACE_NUM = 6;
	constexpr int VERTEX_PER_FACE = 6;

	COLOR_U8 Darken(COLOR_U8 c, float rate)
	{
		return GetColorU8(
			static_cast<int>(c.r * rate),
			static_cast<int>(c.g * rate),
			static_cast<int>(c.b * rate),
			c.a);
	}

	VERTEX3D MakeVertex(const VECTOR& pos, float u, float v, COLOR_U8 color)
	{
		VERTEX3D vtx = {};
		vtx.pos = pos;
		vtx.norm = VGet(0.0f, 0.0f, -1.0f);
		vtx.dif = color;
		vtx.spc = GetColorU8(0, 0, 0, 0);
		vtx.u = u;
		vtx.v = v;
		return vtx;
	}
}

void TexturedCube::Draw(const VECTOR& center, const VECTOR& half, const MATRIX& rot, const UVRect& uv, COLOR_U8 color, int handle)
{
	// ローカルの点 → 回転 → 中心へ移動
	const auto toWorld = [&](float x, float y, float z) {
		return VAdd(VTransform(VGet(x * half.x, y * half.y, z * half.z), rot), center);
		};

	VERTEX3D vtx[FACE_NUM * VERTEX_PER_FACE];
	int n = 0;

	// 四角形(左上・右上・左下・右下)を三角形2つにして追加する
	const auto addQuad = [&](
		const VECTOR& tl, const VECTOR& tr, const VECTOR& bl, const VECTOR& br,
		float u0, float v0, float u1, float v1, COLOR_U8 c)
		{
			vtx[n++] = MakeVertex(tl, u0, v0, c);
			vtx[n++] = MakeVertex(tr, u1, v0, c);
			vtx[n++] = MakeVertex(bl, u0, v1, c);
			vtx[n++] = MakeVertex(tr, u1, v0, c);
			vtx[n++] = MakeVertex(br, u1, v1, c);
			vtx[n++] = MakeVertex(bl, u0, v1, c);
		};

	// 正面以外は、区画の左上の少し内側(下地の枠の色)の1点で塗る
	const float su = uv.u0 + (uv.u1 - uv.u0) * 0.02f;
	const float sv = uv.v0 + (uv.v1 - uv.v0) * 0.02f;

	// 正面(-Z)
	addQuad(toWorld(-1, 1, -1), toWorld(1, 1, -1), toWorld(-1, -1, -1), toWorld(1, -1, -1),
		uv.u0, uv.v0, uv.u1, uv.v1, Darken(color, FRONT_BRIGHT));
	// 上
	addQuad(toWorld(-1, 1, 1), toWorld(1, 1, 1), toWorld(-1, 1, -1), toWorld(1, 1, -1),
		su, sv, su, sv, Darken(color, TOP_BRIGHT));
	// 下
	addQuad(toWorld(-1, -1, -1), toWorld(1, -1, -1), toWorld(-1, -1, 1), toWorld(1, -1, 1),
		su, sv, su, sv, Darken(color, BOTTOM_BRIGHT));
	// 左
	addQuad(toWorld(-1, 1, 1), toWorld(-1, 1, -1), toWorld(-1, -1, 1), toWorld(-1, -1, -1),
		su, sv, su, sv, Darken(color, SIDE_BRIGHT));
	// 右
	addQuad(toWorld(1, 1, -1), toWorld(1, 1, 1), toWorld(1, -1, -1), toWorld(1, -1, 1),
		su, sv, su, sv, Darken(color, SIDE_BRIGHT));
	// 奥(回転している破片では見える)
	addQuad(toWorld(1, 1, 1), toWorld(-1, 1, 1), toWorld(1, -1, 1), toWorld(-1, -1, 1),
		su, sv, su, sv, Darken(color, BACK_BRIGHT));

	DrawPolygon3D(vtx, n / 3, handle, FALSE);
}
