#pragma once

#include <functional>
#include <map>
#include <memory>
#include <optional>

#include "../../Common/CharacterBase/CharacterStateBase.h"

#include "../../Weapon/Manager/State/ShooterStateBase.h"

#include "../../../Common/Vector3.h"

class AsteroidSwarm;
class GroundMotionController;
struct Transform;

// 射撃型の敵の攻撃状態(立ち止まって撃つ)
//
// 撃ち方の中身は、プレイヤーと同じ射撃ステート(ShooterCubeState など)を使う。
//   Cube  : 手元に1個出す
//   Split : 27個に分割して並べる
//   Fire  : まとめて撃つ
// プレイヤーはボタンで次の段階へ進むが、敵は時間で進む。
// 撃った後は少し待ち、目標が見えていて射程内なら、また Cube から繰り返す。
// 目標が見えなくなる、射程から外れると onFinished を呼ぶ
class EnemyShootState : public CharacterStateBase
{
public:

	struct Params
	{
		float cubeFrames = 30.0f;		// 1個を出してから分割するまで
		float splitFrames = 45.0f;		// 分割してから撃つまで
		float intervalFrames = 120.0f;	// 撃ってから次の1個を出すまで
		float recoveryFrames = 30.0f;	// 撃った直後の硬直(この間は射撃をやめない)
	};

	// 状態が使う、Enemyの機能
	struct Callbacks
	{
		// 射撃を始めてよいか / 続けてよいか
		std::function<bool(void)> canStart;
		std::function<bool(void)> canContinue;

		// 目標の方向(向きを合わせる用。水平成分だけ使う)
		std::function<Vector3(void)> getTargetDirection;

		// 弾を出す中心の位置
		std::function<Vector3(void)> getCenterPos;

		// 弾を撃つ向き(目標がいなければ nullopt。その場合は正面へ撃つ)
		std::function<std::optional<Vector3>(void)> getAimDir;

		// アニメーションの再生
		std::function<void(int)> playAnime;

		// 射撃をやめる時(次の状態への遷移は、Enemy側で決める)
		std::function<void(void)> onFinished;
	};

	/// <param name="ownerTrans">持ち主のTransform(弾を並べる向きに使う)</param>
	/// <param name="swarm">撃つ弾の群れ(この状態より長く残っていること)</param>
	EnemyShootState(const Params& params, GroundMotionController& motion, const Callbacks& callbacks,
		const Transform& ownerTrans, AsteroidSwarm& swarm);

	// 射撃できる状況なら、この状態へ遷移する
	void OwnStateConditionUpdate(void)override;

	void Enter(void)override;
	void Update(void)override;
	void Exit(void)override;

private:

	// 射撃の段階を切り替える
	void ChangeStep(SHOOTER_STATE next);

	void FaceTarget(void);

	const Params params;
	GroundMotionController& motion;
	const Callbacks callbacks;

	// プレイヤーと同じ射撃ステート
	std::map<SHOOTER_STATE, std::unique_ptr<ShooterStateBase>> steps;
	SHOOTER_STATE step;

	// 今の段階に入ってからのフレーム数
	float timer;
};
