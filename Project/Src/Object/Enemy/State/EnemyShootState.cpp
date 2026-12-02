#include "EnemyShootState.h"

#include "../../../Manager/TimeScale/TimeScale.h"

#include "../../Common/MotionController/GroundMotionController.h"

EnemyShootState::EnemyShootState(const Params& params, GroundMotionController& motion, const Callbacks& callbacks) :
	params(params),
	motion(motion),
	callbacks(callbacks),
	timer(0.0f)
{
}

void EnemyShootState::OwnStateConditionUpdate(void)
{
	if (callbacks.canStart && callbacks.canStart()) { OwnChangeState(); }
}

void EnemyShootState::Enter(void)
{
	// 最初から始める(Idle→Cube)。前に撃った弾が残っていれば、手元へ戻る
	callbacks.reset();
	callbacks.advance();
	timer = 0.0f;
}

void EnemyShootState::Update(void)
{
	timer += TimeScale::Get();

	const SHOOTER_STATE step = callbacks.getStep();

	// 撃った直後の硬直は、目標がいなくなっても最後まで行う
	if (step == SHOOTER_STATE::Fire && timer < params.recoveryFrames) { return; }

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
	if (timer >= duration)
	{
		callbacks.advance();
		timer = 0.0f;
	}
}

void EnemyShootState::Exit(void)
{
	// 撃つ前にやめる場合は、手元の弾を消す。
	// 撃った後は、飛んでいる弾をそのまま残す(次に撃つ時に、手元へ戻る)
	const SHOOTER_STATE step = callbacks.getStep();
	if (step == SHOOTER_STATE::Cube || step == SHOOTER_STATE::Split) { callbacks.reset(); }
}

void EnemyShootState::FaceTarget(void)
{
	if (!callbacks.getTargetDirection) { return; }

	Vector3 dir = callbacks.getTargetDirection();
	dir.y = 0.0f;
	if (dir.LengthSq() > 1.0e-6f) { motion.FaceDirection(dir.Normalized()); }
}
