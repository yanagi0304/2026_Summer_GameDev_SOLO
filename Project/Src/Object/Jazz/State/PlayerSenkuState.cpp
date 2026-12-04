#include "PlayerSenkuState.h"

#include "../../../Manager/Input/InputManager.h"

#include "../../Weapon/Senku/Senku.h"

#include <cmath>
#include <DxLib.h>
#include "../../../Application/Application.h"

PlayerSenkuState::PlayerSenkuState(
	WeaponBase& senku,

	std::function<bool(void)> isTrigger,

	std::function<void(void)> playAnimeSheathed,
	std::function<void(void)> playAnimeDraw,
	std::function<void(void)> changeStateIdle,

	std::function<float(void)> getAnimeRatio,

	std::function<Quaternion(void)> getCameraRotation,

	std::function<void(bool)> setCameraLock
):
	senku(senku),

	isTrigger(isTrigger),

	playAnimeSheathed(playAnimeSheathed),
	playAnimeDraw(playAnimeDraw),
	changeStateIdle(changeStateIdle),

	getAnimeRatio(getAnimeRatio),
	getCameraRotation(getCameraRotation),
	setCameraLock(setCameraLock),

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
			BeginAim();
			step = STEP::Aim;
		}
		break;
	case PlayerSenkuState::STEP::Aim:
		// スティック／マウスで、刃の角度を決める
		UpdateAimAngle();

		// ボタンを離したら、カメラの正面へ、いま選んでいる角度で飛ばす
		if (!Input::GetIns().GetInfo(KEY_TYPE::PlayerSub).now)
		{
			const float angle = aimAngle;
			EndAim();
			static_cast<Senku&>(senku).Fire(getCameraRotation(), angle);
			playAnimeDraw();
			step = STEP::Draw;
		}
		break;
	case PlayerSenkuState::STEP::Draw:
		if (animeRatio >= 1.0f)
		{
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
	// 途中で状態が切り替わっても、カメラとマウスを元に戻す
	EndAim();
}

void PlayerSenkuState::BeginAim(void)
{
	isAiming = true;
	aimAngle = 0.0f;
	aimTarget = 0.0f;
	aimFrames = 0;

	// 構えている間は、カメラを動かさない
	setCameraLock(true);

	// マウスは中心への固定をやめて、中心からの位置を角度入力に使う(カーソルは隠す)
	Input::GetIns().SetMouseFixed(false);
	SetMouseDispFlag(FALSE);
}

void PlayerSenkuState::EndAim(void)
{
	if (!isAiming) { return; }
	isAiming = false;

	setCameraLock(false);

	// マウスを、中心への固定に戻す
	Input::GetIns().SetMouseFixed(true);
}

void PlayerSenkuState::UpdateAimAngle(void)
{
	aimFrames++;

	// 画面中心
	const float cx = static_cast<float>(Application::SCREEN_SIZE_X_HALF);
	const float cy = static_cast<float>(Application::SCREEN_SIZE_Y_HALF);

	// 右スティックの倒した向き（上が正になるよう、yの向きを反転する）
	const Vector2 stick = Input::GetIns().GetRightStickVec(false);

	if (stick.Length() > 0.3f)
	{
		aimTarget = std::atan2(-stick.y, stick.x);
	}
	else
	{
		// マウスの、画面中心からの位置
		const float dx = static_cast<float>(Input::GetIns().GetMouseInfo().now.x) - cx;
		const float dy = static_cast<float>(Input::GetIns().GetMouseInfo().now.y) - cy;
		const float len = std::sqrt(dx * dx + dy * dy);

		// 中心付近は、ぶれないように無視する
		const float deadZone = 30.0f;
		// 中心から離れすぎたら、カーソルを戻す(画面外に出ないように)
		const float maxRadius = 260.0f;

		if (len > deadZone)
		{
			aimTarget = std::atan2(-dy, dx);

			if (len > maxRadius)
			{
				SetMousePoint(static_cast<int>(cx + dx / len * maxRadius), static_cast<int>(cy + dy / len * maxRadius));
			}
		}
	}

	// 線は向きを持たないので、π(180度)違いは同じ角度。いちばん近い回り方で、なめらかに近づける
	const float pi = 3.14159265f;
	float diff = std::fmod(aimTarget - aimAngle, pi);
	if (diff > pi * 0.5f) { diff -= pi; }
	if (diff < -pi * 0.5f) { diff += pi; }
	aimAngle += diff * 0.4f;
}

void PlayerSenkuState::DrawAimLine(void) const
{
	if (!isAiming) { return; }

	const float cx = static_cast<float>(Application::SCREEN_SIZE_X_HALF);
	const float cy = static_cast<float>(Application::SCREEN_SIZE_Y_HALF);

	// 画面上の向き(上が正なので、yは反転する)
	const float dirX = std::cos(aimAngle);
	const float dirY = -std::sin(aimAngle);

	const float half = 280.0f;
	const float x1 = cx - dirX * half;
	const float y1 = cy - dirY * half;
	const float x2 = cx + dirX * half;
	const float y2 = cy + dirY * half;

	// 加算合成で、外側の光 → 本体 → 芯の順に重ねる
	int blendMode = DX_BLENDMODE_NOBLEND;
	int blendParam = 0;
	GetDrawBlendMode(&blendMode, &blendParam);
	SetDrawBlendMode(DX_BLENDMODE_ADD, 255);

	DrawLineAA(x1, y1, x2, y2, GetColor(120, 50, 10), 14.0f);
	DrawLineAA(x1, y1, x2, y2, GetColor(255, 150, 30), 6.0f);
	DrawLineAA(x1, y1, x2, y2, GetColor(255, 235, 150), 2.5f);

	// 中心の目印
	DrawCircleAA(cx, cy, 6.0f, 24, GetColor(255, 220, 120), FALSE, 2.0f);

	SetDrawBlendMode(blendMode, blendParam);
}
