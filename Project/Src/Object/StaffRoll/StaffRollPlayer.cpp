#include "StaffRollPlayer.h"

#include <algorithm>
#include <cmath>

#include "../../pch.h"

#include "../../Utility/Utility.h"

#include "../../Manager/Input/InputManager.h"

#include "../Common/AnimationController/AnimationController.h"
#include "../Common/AnimationController/CharacterAnimeTypeDefine.h"

#include "StaffRollParams.h"

namespace
{
	// 右向き・左向きの時の回転(度)。モデルは正面が +Z なので、+90度で右(+X)を向く
	constexpr float YAW_RIGHT = 90.0f;
	constexpr float YAW_LEFT = -90.0f;

	// アニメーションの速さ
	constexpr float ANIME_SPEED = 0.5f;

	// これより遅ければ止まっているとみなす
	constexpr float MOVE_EPSILON = 0.1f;
}

StaffRollPlayer::StaffRollPlayer(void) :
	x(0.0f),
	y(0.0f),
	vx(0.0f),
	vy(0.0f),
	grounded(false),
	trans(),
	anime(nullptr),
	playingAnime(-1),
	yaw(YAW_RIGHT),
	targetYaw(YAW_RIGHT)
{
}

void StaffRollPlayer::Load(void)
{
	trans.LoadModel("Character/WoChamolenium/WoChamolenium");

	// 本編と同じく、モデルの向きを180度直す
	trans.SetLocalRotation(Quaternion::FromRotationY(Deg2Rad(180.0f)));
}

void StaffRollPlayer::Init(const StaffRollParams& param, float x, float footY)
{
	this->x = x;
	y = footY;
	vx = 0.0f;
	vy = 0.0f;
	grounded = true;

	// モデルを、当たり判定の高さに合わせて縮める
	trans.scale = Vector3(param.playerHeight / param.playerModelHeight);

	// 使うアニメーションだけ登録する
	anime = new AnimationController(trans.model);
	anime->AddInFbx(CHARACTER_ANIME::IDLE, ANIME_SPEED, true, CHARACTER_ANIME::IDLE);
	anime->AddInFbx(CHARACTER_ANIME::RUN, ANIME_SPEED, true, CHARACTER_ANIME::RUN);
	anime->AddInFbx(CHARACTER_ANIME::JUMPING, ANIME_SPEED, true, CHARACTER_ANIME::JUMPING);

	// アニメーションで腰が前に進んでいくのを打ち消す(位置は自分で動かすため)
	anime->SetPositionCorrectionFrame("mixamorig:Hips");
	anime->SetPositionCorrection(true);

	PlayAnime(CHARACTER_ANIME::IDLE);
}

void StaffRollPlayer::Control(const StaffRollParams& param)
{
	Input& input = Input::GetIns();

	// 横移動(奥行きは使わない)
	float move = 0.0f;
	if (input.GetInfo(KEY_TYPE::PlayerMoveRight).now) { move += 1.0f; }
	if (input.GetInfo(KEY_TYPE::PlayerMoveLeft).now) { move -= 1.0f; }

	// コントローラーの左スティックも使う
	const float stickX = input.GetLeftStickVec(false).x;
	if (std::fabs(stickX) > std::fabs(move)) { move = stickX; }

	vx = UtilityClamp(move, -1.0f, 1.0f) * param.moveSpeed;

	// ジャンプ(地面にいる時だけ)
	if (grounded && input.GetInfo(KEY_TYPE::PlayerJump).down) {
		vy = param.jumpSpeed;
		grounded = false;
	}

	// 上がっている途中でボタンを離した瞬間に、上向きの速さを減らして低いジャンプにする
	if (vy > 0.0f && !grounded && input.GetInfo(KEY_TYPE::PlayerJump).up) {
		vy *= param.jumpCutRate;
	}

	// 重力
	vy = (std::max)(vy - param.gravity, -param.maxFallSpeed);
}

void StaffRollPlayer::UpdateLook(const StaffRollParams& param)
{
	// 進んでいる向きを向く(止まっている時は、最後の向きのまま)
	if (vx > MOVE_EPSILON) { targetYaw = YAW_RIGHT; }
	else if (vx < -MOVE_EPSILON) { targetYaw = YAW_LEFT; }

	// 少しずつ向きを変える
	const float diff = targetYaw - yaw;
	const float step = UtilityClamp(diff, -param.turnSpeed, param.turnSpeed);
	yaw += step;

	// アニメーションを選ぶ
	if (!grounded) { PlayAnime(CHARACTER_ANIME::JUMPING); }
	else if (std::fabs(vx) > MOVE_EPSILON) { PlayAnime(CHARACTER_ANIME::RUN); }
	else { PlayAnime(CHARACTER_ANIME::IDLE); }

	if (anime != nullptr) {
		anime->Update();
		trans.animationOffset = anime->GetPositionCorrection();
	}
}

void StaffRollPlayer::Draw(void)
{
	trans.pos = Vector3(x, y, 0.0f);
	trans.SetAngleYDeg(yaw);
	trans.Draw();
}

void StaffRollPlayer::Release(void)
{
	// アニメーションはモデルより先に消す
	if (anime != nullptr) {
		anime->Release();
		delete anime;
		anime = nullptr;
	}
	trans.Release();
	trans.model = -1;
}

float StaffRollPlayer::GetFacing(void) const
{
	// 振り向いている途中でも、向こうとしている側へ撃つ
	return targetYaw >= 0.0f ? 1.0f : -1.0f;
}

void StaffRollPlayer::PlayAnime(int type)
{
	if (anime == nullptr || playingAnime == type) { return; }

	anime->Play(type);
	playingAnime = type;
}
