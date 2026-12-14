#include "EnemyLungeState.h"

#include "../../../Manager/TimeScale/TimeScale.h"

#include "../../Common/MotionController/GroundMotionController.h"

namespace
{
	// 跳んだ直後は、まだ地面にいる扱いになるので、着地を見始めるまでのフレーム数
	constexpr float LAND_CHECK_FRAMES = 8.0f;

	// 着地しなくても、これだけたったら終わる
	constexpr float MAX_FRAMES = 90.0f;
}

EnemyLungeState::EnemyLungeState(GroundMotionController& motion, const Callbacks& callbacks) :
	motion(motion),
	callbacks(callbacks),
	frames(0.0f)
{
}

void EnemyLungeState::OwnStateConditionUpdate(void)
{
	if (callbacks.canStart()) { OwnChangeState(); }
}

void EnemyLungeState::Enter(void)
{
	frames = 0.0f;
	callbacks.playAnimeAir();
	callbacks.launch();
}

void EnemyLungeState::Update(void)
{
	frames += TimeScale::Get();

	// 勢いを落とさないよう、移動の入力はせず、向きだけ合わせる
	motion.FaceDirection(callbacks.getTargetDirection());

	if ((frames >= LAND_CHECK_FRAMES && motion.IsGrounded()) || frames >= MAX_FRAMES) { callbacks.onFinished(); }
}