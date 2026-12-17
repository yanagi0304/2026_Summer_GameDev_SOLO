#pragma once

#include <deque>
#include <functional>
#include <vector>

#include "../../pch.h"

struct StaffRollParams;

// スタッフロールで撃つアステロイド
// 本編のアステロイド(Asteroid)は、物理挙動と当たり判定管理(CollisionManager)の上で動くので、
// 当たり判定管理を使わないこのシーンでは、同じモデル・色・軌跡だけを使う軽い弾にした
// まっすぐ横へ飛びながら加速し、ブロックに当たったら消える(当たったブロックは StaffRollStage が叩く)
class StaffRollAsteroid
{
public:

	// 当たりを調べる関数(弾の中心と半径を受け取り、何かに当たったら true を返す)
	using HitFunc = std::function<bool(const VECTOR& pos, float radius)>;

	StaffRollAsteroid(void);

	// モデルを読み、弾の大きさに合わせる倍率を求める(同期で読む)
	void Load(const StaffRollParams& param);

	// 弾の入れ物を確保する
	void Init(int maxCount);

	// 撃てる間隔を数える。撃てる状態なら true
	bool UpdateCooldown(void);

	// まとめて撃つ。pos: 撃ち出す位置 / dirX: 右なら +1、左なら -1
	void Fire(const StaffRollParams& param, const VECTOR& pos, float dirX);

	// 弾を進める。hit で当たったら消す。画面の横幅(halfW)から大きく出たものも消す
	void Update(const StaffRollParams& param, const HitFunc& hit, float halfW);

	void Draw(void)const;
	void Release(void);

private:

	// 弾1つ
	struct Bullet
	{
		bool active = false;
		VECTOR pos = {};
		VECTOR dir = {};		// 進む向き(長さ1)
		float speed = 0.0f;		// 今の速さ
		float speedRate = 1.0f;	// この弾の速さの倍率(弾ごとにばらつかせる)
		float flown = 0.0f;		// 撃ってから飛んだ距離
		VECTOR angle = {};		// 見た目の回転
		std::deque<VECTOR> trail;	// 軌跡(新しい順)
	};

	std::vector<Bullet> bullets;

	// 元のモデル(全部の弾で使い回し、描く前に位置を変える)
	int model;

	// モデルを、弾の大きさに合わせる倍率
	float modelScale;

	// モデルの中心(原点からのずれ)
	VECTOR modelCenter;

	// 弾の半径
	float radius;

	// 次に撃てるまでの残りフレーム
	int cooldown;

	// 見た目の回転の速さ(ラジアン/フレーム)
	float spin;
};
