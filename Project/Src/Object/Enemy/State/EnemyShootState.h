#pragma once

#include <functional>

#include "../../Common/CharacterBase/CharacterStateBase.h"

#include "../../Weapon/Manager/State/ShooterStateBase.h"

#include "../../../Common/Vector3.h"

class GroundMotionController;

// 射撃型の敵の攻撃状態(立ち止まって撃つ)
//
// 撃つ中身(1個出す→27個に分割→発射)は、プレイヤーと同じ ShooterManager が行う。
// この状態は、プレイヤーがボタンを押す代わりに、時間が来たら次の段階へ進めるだけ。
//   Cube  : 手元に1個出す
//   Split : 27個に分割して並べる
//   Fire  : まとめて撃つ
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

		// 武器(ShooterManager)の操作
		std::function<void(void)> advance;			// 次の段階へ進める
		std::function<void(void)> reset;			// 何も出していない状態に戻す
		std::function<SHOOTER_STATE(void)> getStep;	// 今の段階

		// 射撃をやめる時(次の状態への遷移は、Enemy側で決める)
		std::function<void(void)> onFinished;
	};

	EnemyShootState(const Params& params, GroundMotionController& motion, const Callbacks& callbacks);

	// 射撃できる状況なら、この状態へ遷移する
	void OwnStateConditionUpdate(void)override;

	void Enter(void)override;
	void Update(void)override;
	void Exit(void)override;

private:

	void FaceTarget(void);

	const Params params;
	GroundMotionController& motion;
	const Callbacks callbacks;

	// 今の段階に入ってからのフレーム数
	float timer;
};
