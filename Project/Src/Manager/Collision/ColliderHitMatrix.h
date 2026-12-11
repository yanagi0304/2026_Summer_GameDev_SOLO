#pragma once

#include <array>
#include <cstdint>

#include "../../Object/Common/Collider/ColliderTagDefine.h"

// タグどうしが当たり判定をするかどうかの表(衝突マトリクス)
//
// ・グループ分け(CollisionManager::TAG_TO_GROUP_LIST)は、組み合わせを作る前の大まかな絞り込み
// ・この表は、組み合わせができた後の細かいルール(タグ単位)
//
// 初期値は「全部当たる」で、当たらない組み合わせだけを Build() に書く
// 表は対称(AとBが当たらないなら、BとAも当たらない)。登録する関数が両方向を同時に書き換える
class ColliderHitMatrix
{
public:

	// 2つのタグが当たり判定をするか
	static bool CanHit(COLLIDER_TAG a, COLLIDER_TAG b)
	{
		return (Table()[Index(a)] & Bit(b)) != 0;
	}

	ColliderHitMatrix(void) = delete;

private:

	// 表の大きさ(COLLIDER_TAG::None = -1 も表に含めるため、+1 する)
	static constexpr int TAG_NUM = static_cast<int>(COLLIDER_TAG::Max) + 1;

	// 当たる相手をビットで持つ(1ビット = 1タグ)
	using Mask = std::uint32_t;
	static_assert(TAG_NUM <= 32, "タグが32個を超えたら、Maskをuint64_tにする");

	using MaskTable = std::array<Mask, TAG_NUM>;

	// タグ → 表の番号(None = -1 が 0 になる)
	static constexpr int Index(COLLIDER_TAG tag) { return static_cast<int>(tag) + 1; }

	// タグ → ビット
	static constexpr Mask Bit(COLLIDER_TAG tag) { return Mask(1) << Index(tag); }

	// AとBを当たらないようにする(両方向)
	static constexpr void Ignore(MaskTable& table, COLLIDER_TAG a, COLLIDER_TAG b)
	{
		table[Index(a)] &= ~Bit(b);
		table[Index(b)] &= ~Bit(a);
	}

	// Aを、onlyとだけ当たるようにする(両方向)
	static constexpr void HitOnly(MaskTable& table, COLLIDER_TAG a, COLLIDER_TAG only)
	{
		for (int i = 0; i < TAG_NUM; i++) {
			const COLLIDER_TAG other = static_cast<COLLIDER_TAG>(i - 1);
			if (other != only) { Ignore(table, a, other); }
		}
	}

	// 表を作る(コンパイル時に1回だけ計算される)
	static constexpr MaskTable Build(void)
	{
		MaskTable table{};

		// 初期値は全部当たる
		for (Mask& mask : table) { mask = ~Mask(0); }

		// 弾どうしは当たらない(アステロイドは27個まとめて撃つので、判定が無駄に増える)
		Ignore(table, COLLIDER_TAG::Asteroid, COLLIDER_TAG::Asteroid);
		Ignore(table, COLLIDER_TAG::Asteroid, COLLIDER_TAG::EnemyAsteroid);
		Ignore(table, COLLIDER_TAG::EnemyAsteroid, COLLIDER_TAG::EnemyAsteroid);

		// 自分の弾は自分に当たらない(ハウンドは横に広がるので、体を通ることがある)
		Ignore(table, COLLIDER_TAG::Asteroid, COLLIDER_TAG::Player);

		// オートシールドの検知範囲は大きいので、敵の弾とだけ当たる
		HitOnly(table, COLLIDER_TAG::AutoShild, COLLIDER_TAG::EnemyAsteroid);
		HitOnly(table, COLLIDER_TAG::EnemyAutoShield, COLLIDER_TAG::Asteroid);

		// メッシュ同士の判定は重いので、断片は断片同士・ビル・床と判定しない(FragmentMotionがレイで調べる)
		Ignore(table, COLLIDER_TAG::Fragment, COLLIDER_TAG::Fragment);
		Ignore(table, COLLIDER_TAG::Fragment, COLLIDER_TAG::Mannequin);
		Ignore(table, COLLIDER_TAG::Fragment, COLLIDER_TAG::Stage);

		return table;
	}

	// 表本体
	static const MaskTable& Table(void)
	{
		static constexpr MaskTable table = Build();
		return table;
	}
};
