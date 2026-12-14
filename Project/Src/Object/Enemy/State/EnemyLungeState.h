#pragma once

#include <functional>

#include "../../Common/CharacterBase/CharacterStateBase.h"

#include "../../../Common/Vector3.h"

class GroundMotionController;

// 敵が、グラスホッパーで目標へ一気に飛び込む状態
// 飛んでいる間に斬れる距離まで近づいたら、攻撃の状態へ移る(移る判定はEnemy側で登録する)
class EnemyLungeState : public CharacterStateBase
{
public:

	struct Callbacks
	{
		// 飛び込んでよいか
		std::function<bool(void)> canStart;

		// 飛び込む(グラスホッパーで跳ぶ)
		std::function<void(void)> launch;

		// 目標への向き
		std::function<Vector3(void)> getTargetDirection;

		// 着地した・時間が切れた時(次の状態への遷移は、Enemy側で決める)
		std::function<void(void)> onFinished;

		std::function<void(void)> playAnimeAir;
	};

	EnemyLungeState(GroundMotionController& motion, const Callbacks& callbacks);

	void OwnStateConditionUpdate(void)override;

	void Enter(void)override;
	void Update(void)override;

private:

	GroundMotionController& motion;
	const Callbacks callbacks;

	// 飛び込んでからのフレーム数
	float frames;
};