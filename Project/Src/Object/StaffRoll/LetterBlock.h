#pragma once

#include "../../pch.h"

#include "LetterAtlas.h"

// 1文字分のブロック
// 位置は「流れる前(スクロール量0)の中心」で持ち、実際の高さはスクロール量を足して求める
// (全部のブロックが同じ速さで上がるので、1つずつ動かすより、スクロール量1つで済ませる方が軽くて分かりやすい)
class LetterBlock
{
public:

	enum class STATE
	{
		Idle,	// 置いてあるだけ
		Bounce,	// 叩かれて跳ね上がっている
		Broken,	// 割れた
	};

	LetterBlock(const UVRect& uv, float x, float baseY, float size, float depth, COLOR_U8 color);

	// 叩く(置いてあるだけの時だけ、跳ね上がりを始める)
	void Hit(void);

	// 更新。割れた瞬間だけ true を返す
	bool Update(int bounceTime, float bounceHeight);

	// 描画(スクロール量を足した位置に描く)
	void Draw(float scroll, int atlasHandle)const;

	// 足場になるか(割れたら足場ではなくなる)
	bool IsSolid(void)const { return state != STATE::Broken; }
	bool IsIdle(void)const { return state == STATE::Idle; }

#pragma region 当たり判定の箱

	// 跳ね上がりの見た目は含めない

	float Left(void)const { return x - size * 0.5f; }
	float Right(void)const { return x + size * 0.5f; }
	float Bottom(float scroll)const { return baseY + scroll - size * 0.5f; }
	float Top(float scroll)const { return baseY + scroll + size * 0.5f; }

#pragma endregion

	float GetX(void)const { return x; }
	float GetY(float scroll)const { return baseY + scroll; }
	float GetSize(void)const { return size; }
	float GetDepth(void)const { return depth; }
	const UVRect& GetUV(void)const { return uv; }
	COLOR_U8 GetColor(void)const { return color; }

private:

	STATE state;

	// 正面に貼る範囲
	UVRect uv;

	// 中心の横位置と、スクロール量0の時の中心の高さ
	float x;
	float baseY;

	// 一辺の長さと奥行き
	float size;
	float depth;

	// 色(役割の行は青っぽくするなど)
	COLOR_U8 color;

	// 跳ね上がりの経過フレームと、今の跳ね上がり量
	int timer;
	float bounceY;
};
