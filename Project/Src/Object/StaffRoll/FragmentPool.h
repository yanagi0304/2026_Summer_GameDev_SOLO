#pragma once

#include <vector>

#include "../../pch.h"

#include "LetterAtlas.h"

// 割れたブロックの破片1つ
struct BlockFragment
{
	bool active = false;

	VECTOR pos = {};		// 中心
	VECTOR vel = {};		// 速度(1フレーム)
	VECTOR angle = {};		// 回転(ラジアン)
	VECTOR angleSpeed = {};	// 回転の速さ(ラジアン/フレーム)
	VECTOR half = {};		// 大きさの半分

	UVRect uv = {};			// 元の文字の、どの部分か
	COLOR_U8 color = {};

	int life = 0;			// 残りフレーム
};

// 破片を使い回す入れ物
// 割れるたびに new / delete しないよう、最大数ぶんを先に確保しておき、空いている所に入れる
class FragmentPool
{
public:

	// 最大数ぶん確保する
	void Init(int maxCount);

	// 空いている所に入れる(満杯なら何もしない。破片が少し減るだけで、困ることはない)
	void Spawn(const BlockFragment& fragment);

	// 動かす。寿命が尽きたか、killY より下へ落ちたら消す
	void Update(float gravity, float killY);

	// 描く。消える前の fadeFrames フレームは、だんだん薄くする
	void Draw(int atlasHandle, int fadeFrames)const;

	// すべて消す
	void Clear(void);

private:

	std::vector<BlockFragment> list;
};
