#include "PlayerSenkuState.h"

#include "../../../Manager/Input/InputManager.h"

#include "../../Weapon/Senku/Senku.h"

PlayerSenkuState::PlayerSenkuState(
	WeaponBase& senku,

	std::function<bool(void)> isTrigger,

	std::function<void(void)> playAnimeSheathed,
	std::function<void(void)> playAnimeDraw,
	std::function<void(void)> changeStateIdle,

	std::function<float(void)> getAnimeRatio,

	std::function<Vector3(void)> getAimDir
):
	senku(senku),

	isTrigger(isTrigger),

	playAnimeSheathed(playAnimeSheathed),
	playAnimeDraw(playAnimeDraw),
	changeStateIdle(changeStateIdle),

	getAnimeRatio(getAnimeRatio),
	getAimDir(getAimDir),

	step()
{
}

void PlayerSenkuState::OwnStateConditionUpdate(void)
{
	if (!isTrigger()) { return; }
	
	if (Input::GetIns().GetInfo(KEY_TYPE::PlayerSub).down) { OwnChangeState(); }
		
}

void PlayerSenkuState::Enter(void)
{
	playAnimeSheathed();

	step = STEP::Sheathed;
}

void PlayerSenkuState::Update(void)
{
	// アニメーションの再生比率を取得
	const float animeRatio = getAnimeRatio();

	switch (step)
	{
	case PlayerSenkuState::STEP::Sheathed:
		if(animeRatio >= 1.0f)
		{
			step = STEP::Aim;
		}
		break;
	case PlayerSenkuState::STEP::Aim:
		// ボタンを離したら、プレイヤーの向いている方向へ飛ばす
		// (抜刀中に離していた場合も、ここで発射される)
		if (!Input::GetIns().GetInfo(KEY_TYPE::PlayerSub).now)
		{
			static_cast<Senku&>(senku).Fire(getAimDir());
			playAnimeDraw();
			step = STEP::Draw;
		}
		break;
	case PlayerSenkuState::STEP::Draw:
		if (animeRatio >= 1.0f)
		{
			// 構えに入る（刀を見せて、狙い中にする）
			senku.On();
			step = STEP::Recovery;
		}
		break;
	case PlayerSenkuState::STEP::Recovery:
		// 後隙はまだ作らず、すぐ待機に戻る
		changeStateIdle();
		break;
	default:
		break;
	}

}

void PlayerSenkuState::Exit(void)
{
}
