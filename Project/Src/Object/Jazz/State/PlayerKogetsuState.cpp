#include "PlayerKogetsuState.h"

#include "../../../Manager/Input/InputManager.h"

#include "../../Common/Transform/Transform.h"

#include "../../Weapon/Kogetsu/Kogetsu.h"
#include "../../Weapon/LockOn/LockOnSystem.h"

PlayerKogetsuState::PlayerKogetsuState(
	const std::array<float, (size_t)COMBO_STEP::Max>& COLL_START_TIME,
	const std::array<float, (size_t)COMBO_STEP::Max>& COLL_END_TIME,

	WeaponBase& kogetsu,

	const LockOnSystem& lockOn,
	Transform& trans,
	std::function<void(const Vector3&)> launch,

	std::function<bool(void)> isTrigger,

	std::function<void(void)> playAnimeDashReady,
	std::function<void(void)> playAnimeDashLoop,
	std::function<void(void)> playAnimeSlashA1,
	std::function<void(void)> playAnimeSlashA2,
	std::function<void(void)> playAnimeSlashA3,

	std::function<float(void)> getAnimeRatio,

	std::function<void(void)> changeStateIdle,

	std::function<void(void)> attackOn,
	std::function<void(void)> attackOff
) :
	COLL_START_TIME(COLL_START_TIME),
	COLL_END_TIME(COLL_END_TIME),

	isTrigger(isTrigger),

	kogetsu(kogetsu),

	lockOn(lockOn),

	playerTrans(trans),

	launch(launch),

	playAnimeDashReady(playAnimeDashReady),
	playAnimeDashLoop(playAnimeDashLoop),
	playAnimeSlashA1(playAnimeSlashA1),
	playAnimeSlashA2(playAnimeSlashA2),
	playAnimeSlashA3(playAnimeSlashA3),

	getAnimeRatio(getAnimeRatio),

	changeStateIdle(changeStateIdle),

	attackOn(attackOn),
	attackOff(attackOff),

	step(),

	isInputBuffered(false)
{
}


void PlayerKogetsuState::OwnStateConditionUpdate(void)
{

	//所持トリガーが弧月じゃなければ戻す
	if (!isTrigger()) { return; }

	if (Input::GetIns().GetInfo(KEY_TYPE::PlayerMain).down) {
		OwnChangeState();
	}
}

void PlayerKogetsuState::Enter(void)
{

	// 当たり判定を消去
	kogetsu.Off();

	targetId = lockOn.GetTargetId();

	// 前回の先行入力を残さない
	isInputBuffered = false;

	// ターゲットがいるなら追尾する
	if(targetId.has_value())
	{
		// ステップを「ダッシュ」へ
		step = STEP::Dash;
		// ダッシュ準備アニメーション再生
		playAnimeDashReady();
	}
	else
	{
		// ステップを「前隙」へ
		step = STEP::Startup;
		// 攻撃アニメーション再生
		playAnimeSlashA1();
	}

	//コンボを一段階へ
	combo = COMBO_STEP::A1;
}

void PlayerKogetsuState::Update(void)
{
	// アニメーションの再生割合を取得
	const float animeRatio = getAnimeRatio();

	// ステップ別更新
	switch (step) {

	case PlayerKogetsuState::STEP::Dash: {

		if (1.0f <= animeRatio) {
			// 踏み込み
			Luncher();
			SelectAttackAnime();
			
			step = STEP::Startup;
		}
		
		break;
	}

	case PlayerKogetsuState::STEP::Startup: {
		// 前隙
		// 攻撃判定発生開始
		if (COLL_START_TIME[(size_t)combo] <= animeRatio) {

			// ステップを「攻撃判定発生中」へ
			step = STEP::Active;

			// 当たり判定を発生
			kogetsu.On();
			attackOn();
		}

		break;
	}

	case PlayerKogetsuState::STEP::Active: {
		// 攻撃判定発生中
		// 当たり判定を追従

			//次コンボ猶予受付
		if (Input::GetIns().GetInfo(KEY_TYPE::PlayerMain).down) { isInputBuffered = true; }

		// 攻撃判定発生終了
		if (COLL_END_TIME[(size_t)combo] <= animeRatio) {

			// 入力がなかったらステップを「後隙」へ
			if (!isInputBuffered) { step = STEP::Recovery; }
			else { NextCombo();}

			// 当たり判定を消去
			kogetsu.Off();
			attackOff();
		}

		break;
	}

	case PlayerKogetsuState::STEP::Recovery: {
		// 後隙

		// アニメーション再生終了で強制的に待機状態へ
		if (1.0f <= animeRatio) {

			// 待機状態へ遷移
			changeStateIdle();
		}

		break;
	}

	}
}

void PlayerKogetsuState::Exit(void)
{
	// 当たり判定を消去
	kogetsu.Off();
	attackOff();
}

void PlayerKogetsuState::NextCombo(void)
{
	switch (combo)
	{
	case PlayerKogetsuState::COMBO_STEP::A1:
		//次コンボに切り替え
		combo = COMBO_STEP::A2;
		isInputBuffered = false;
		break;
	case PlayerKogetsuState::COMBO_STEP::A2:
		combo = COMBO_STEP::A3;
		isInputBuffered = false;
		break;
	case PlayerKogetsuState::COMBO_STEP::A3:
		step = STEP::Recovery;
		return;
		break;
	default:
	
		break;
	}

	if (targetId.has_value())
	{
		step = STEP::Dash;
		playAnimeDashReady();

	}
	else
	{
		step = STEP::Startup;
		SelectAttackAnime();
	}
}

void PlayerKogetsuState::Luncher(void)
{
	// 追尾者を決める
	targetId = lockOn.GetTargetId() ? lockOn.GetTargetId() : std::nullopt;

	// 目標がいるなら追尾
	if (targetId.has_value())
	{ 
		const std::optional<Vector3> targetPos = lockOn.GetPos(targetId.value());

		// コンボ段階ごとの踏み込み速度
		switch (combo)
		{
		case PlayerKogetsuState::COMBO_STEP::A2:
			DASH_SPEED = 40.0f;
			break;
		case PlayerKogetsuState::COMBO_STEP::A3:
			DASH_SPEED = 30.0f;
			break;
		default:
			DASH_SPEED = 50.0f;
			break;
		}

		if (targetPos.has_value()) { Steer(targetPos.value()); }
	}

}

void PlayerKogetsuState::Steer(const Vector3& targetPos)
{

	// 目標への方向(狙う点と同じ高さを始点にする)
	const Vector3 toTarget = targetPos - (playerTrans.pos + Vector3(0.0f, AIM_HEIGHT, 0.0f));

	// 目標の方向を向く
	if (toTarget.x * toTarget.x + toTarget.z * toTarget.z > 1.0e-6f)
	{
		const float angle = atan2f(toTarget.x, toTarget.z);
		playerTrans.SetRotation(Quaternion::FromRotationY(angle));
	}

	// 斬れる距離なら踏み込まない
	if (toTarget.LengthSq() < SLASH_RANGE * SLASH_RANGE) { return; }

	// ダッシュアニメーション再生
	playAnimeDashLoop();

	Vector3 forward =
		playerTrans.VTrans(
			Vector3(0.0f, 0.0f, 1.0f)
		);

	// 進行方向を、目標の方向へ少しだけ寄せる
	forward = (forward + (toTarget.Normalized() - forward) * 1.0f).Normalized();

	launch(forward * DASH_SPEED);
}

void PlayerKogetsuState::SelectAttackAnime(void)
{
	switch (combo)
	{
	case PlayerKogetsuState::COMBO_STEP::A1:
		playAnimeSlashA1();
		break;
	case PlayerKogetsuState::COMBO_STEP::A2:
		playAnimeSlashA2();
		break;
	case PlayerKogetsuState::COMBO_STEP::A3:
		playAnimeSlashA3();
		break;
	default:
		step = STEP::Recovery;
		return;
		break;
	}
}
