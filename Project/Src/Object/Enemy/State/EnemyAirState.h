#pragma once

#include <functional>

#include "../../Common/CharacterBase/CharacterStateBase.h"

#include "../../../Common/Vector3.h"

class GroundMotionController;

// 敵の、跳びながら追跡する状態(屋上や空中の目標を追う)
// 地上の経路探索は使わず、目標へまっすぐ向かう。壁があれば越えられる高さまで跳び、
// 足場がなければグラスホッパーを踏み直して高さを保つ
class EnemyAirState : public CharacterStateBase
{
public:

	struct Params
	{
		// 移動速度
		float moveSpeed = 15.0f;

		// 目標にこれ以上近づかない距離(水平)
		float stopDistance = 120.0f;

		// 目標が高い所にいる時、登り始める距離(水平)
		float climbDistance = 1500.0f;
	};

	struct Callbacks
	{
		std::function<Vector3(void)> getPos;
		std::function<Vector3(void)> getVelocity;
		std::function<Vector3(void)> getGoal;

		// この状態で追うべきか(屋上や空中にいるか)
		std::function<bool(void)> isNeeded;

		// 障害物に当たるか調べる(始点, 向き, 距離)
		std::function<bool(const Vector3&, const Vector3&, float)> isBlocked;

		// グラスホッパーで跳ぶ(傾ける方向)
		std::function<void(const Vector3&)> hop;

		// 地上の追跡に戻る
		std::function<void(void)> onFinished;

		std::function<void(void)> playAnimeRun;
		std::function<void(void)> playAnimeAir;
		std::function<void(void)> playAnimeIdle;
	};

	EnemyAirState(const Params& params, GroundMotionController& motion, const Callbacks& callbacks);

	// 追うべき時は、自分の状態に遷移
	void OwnStateConditionUpdate(void)override;

	void Enter(void)override;
	void Update(void)override;

private:

	// 地面にいる時の動き
	void UpdateGround(const Vector3& dir, float distance, float rise, bool wall);

	// 空中にいる時の動き
	void UpdateAir(const Vector3& dir, float distance, float rise, bool wall);

	// 進む先に壁があるか
	bool IsWallAhead(const Vector3& dir, float distance) const;

	// グラスホッパーで跳ぶ。登ろうとしているのに登れていなければ、横へ回り込む
	void Hop(const Vector3& tilt, bool climbing);

	const Params params;
	GroundMotionController& motion;
	const Callbacks callbacks;

	// 次に跳べるまでの時間(フレーム)
	float hopCooldown;

	// 前に跳んだ時の高さと、続けて登れなかった回数
	float lastHopHeight;
	int failCount;

	// 横へ回り込む残り時間(フレーム)と向き
	float sideTimer;
	float sideSign;
	Vector3 sideDir;

	// 目標への水平な向き
	Vector3 goalDir;

	// 再生しているアニメーション
	enum class ANIME { None, Run, Air, Idle };
	ANIME anime;

	// アニメーションを切り替える
	void PlayAnime(ANIME next);
};