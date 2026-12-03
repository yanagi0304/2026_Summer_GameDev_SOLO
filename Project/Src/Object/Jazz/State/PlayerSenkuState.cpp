#include "PlayerSenkuState.h"

#include "../../../Manager/Input/InputManager.h"

#include "../../Weapon/Senku/Senku.h"

PlayerSenkuState::PlayerSenkuState(
	WeaponBase& senku,

	std::function<bool(void)> isTrigger,

	std::function<void(void)> playAnimeSheathed,
	std::function<void(void)> playAnimeDraw,
	std::function<void(void)> changeStateIdle,

	std::function<float(void)> getAnimeRatio
):
	senku(senku),

	isTrigger(isTrigger),

	playAnimeSheathed(playAnimeSheathed),
	playAnimeDraw(playAnimeDraw),
	changeStateIdle(changeStateIdle),

	getAnimeRatio(getAnimeRatio),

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
			playAnimeDraw();
			step = STEP::Draw;
		}
		break;
	case PlayerSenkuState::STEP::Draw:
		if (animeRatio >= 1.0f)
		{
			changeStateIdle();
			senku.On();
		}
		break;
	case PlayerSenkuState::STEP::Recovery:
		break;
	default:
		break;
	}

}

void PlayerSenkuState::Exit(void)
{
}
