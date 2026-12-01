#include "EnemyShootState.h"

#include "../../../Manager/TimeScale/TimeScale.h"

#include "../../Common/MotionController/GroundMotionController.h"

#include "../../Weapon/Manager/State/ShooterIdleState.h"
#include "../../Weapon/Manager/State/ShooterCubeState.h"
#include "../../Weapon/Manager/State/ShooterSplitState.h"
#include "../../Weapon/Manager/State/ShooterFireState.h"

EnemyShootState::EnemyShootState(const Params& params, GroundMotionController& motion, const Callbacks& callbacks,
	const Transform& ownerTrans, AsteroidSwarm& swarm) :
	params(params),
	motion(motion),
	callbacks(callbacks),
	steps(),
	step(SHOOTER_STATE::Idle),
	timer(0.0f)
{
	steps.emplace(SHOOTER_STATE::Idle, std::make_unique<ShooterIdleState>(swarm));
	steps.emplace(SHOOTER_STATE::Cube, std::make_unique<ShooterCubeState>(swarm, callbacks.getCenterPos));

	// 敵にはカメラのズームがないので、エイムのオンオフは何もしない
	steps.emplace(SHOOTER_STATE::Split, std::make_unique<ShooterSplitState>(
		ownerTrans, swarm, callbacks.getCenterPos, [](bool) {}));

	steps.emplace(SHOOTER_STATE::Fire, std::make_unique<ShooterFireState>(ownerTrans, swarm, callbacks.getAimDir));
}

void EnemyShootState::OwnStateConditionUpdate(void)
{
	if (callbacks.canStart && callbacks.canStart()) { OwnChangeState(); }
}

void EnemyShootState::Enter(void)
{
	ChangeStep(SHOOTER_STATE::Cube);
}

void EnemyShootState::Update(void)
{
	timer += TimeScale::Get();
	steps.at(step)->Update();

	const bool fired = step == SHOOTER_STATE::Fire;

	// 撃った直後の硬直は、目標がいなくなっても最後まで行う
	if (fired && timer < params.recoveryFrames) { return; }

	// 目標が見えない・遠い場合は、射撃をやめる
	if (callbacks.canContinue && !callbacks.canContinue())
	{
		if (callbacks.onFinished) { callbacks.onFinished(); }
		return;
	}

	FaceTarget();

	const float duration =
		step == SHOOTER_STATE::Cube ? params.cubeFrames :
		step == SHOOTER_STATE::Split ? params.splitFrames :
		params.intervalFrames;

	// プレイヤーがボタンを押すのと同じ順番で、時間が来たら次の段階へ
	if (timer >= duration) { ChangeStep(steps.at(step)->NextState()); }
}

void EnemyShootState::Exit(void)
{
	// 撃つ前にやめる場合は、手元の弾を消す。
	// 撃った後は、飛んでいる弾をそのまま残す(次に撃つ時に、手元へ戻る)
	if (step == SHOOTER_STATE::Cube || step == SHOOTER_STATE::Split) { ChangeStep(SHOOTER_STATE::Idle); }
}

void EnemyShootState::ChangeStep(SHOOTER_STATE next)
{
	steps.at(step)->Exit();

	step = next;
	timer = 0.0f;

	steps.at(step)->Enter();

	if (step != SHOOTER_STATE::Idle && callbacks.playAnime) { callbacks.playAnime(steps.at(step)->GetIdleAnimeID()); }
}

void EnemyShootState::FaceTarget(void)
{
	if (!callbacks.getTargetDirection) { return; }

	Vector3 dir = callbacks.getTargetDirection();
	dir.y = 0.0f;
	if (dir.LengthSq() > 1.0e-6f) { motion.FaceDirection(dir.Normalized()); }
}
