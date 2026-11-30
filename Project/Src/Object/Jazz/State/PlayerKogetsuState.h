#pragma once

#include "../../Common/CharacterBase/CharacterStateBase.h"

#include <array>
#include <optional>

#include "../../../Common/Vector3.h"

#include "../../Weapon/TriggerTypeDefine.h"

struct Transform;

class WeaponBase;
class LockOnSystem;

class PlayerKogetsuState : public CharacterStateBase
{
public:

	//コンボ
	enum class COMBO_STEP
	{
		//通常
		A1,

		//通常派生
		A2,

		//通常派生締め
		A3,

		Max,
	};

	PlayerKogetsuState(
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
	);

	~PlayerKogetsuState()override = default;

	// 自分の状態に遷移する条件関数
	void OwnStateConditionUpdate(void);

	// 状態遷移後1度行う初期化処理
	void Enter(void)override;
	// 更新処理
	void Update(void)override;
	// 状態遷移前1度行う終了処理
	void Exit(void)override;

private:

	//コンボ用切り替え
	void NextCombo(void);

	// 踏み込み処理
	void Luncher(void);

	// 追尾処理
	void Steer(const Vector3& targetPos);

	// 攻撃アニメーションの選択
	void SelectAttackAnime(void);

#pragma region 定数

	// 攻撃ステップ
	enum class STEP
	{
		// 踏み込み
		Dash,

		// 前隙
		Startup,

		// 攻撃判定発生中
		Active,

		// 後隙
		Recovery
	};

	// 攻撃の判定を発生させ始めるアニメーション再生割合
	const std::array<float,(size_t)COMBO_STEP::Max>COLL_START_TIME;
	// 攻撃の判定を発生させ終わるアニメーション再生割合
	const std::array<float,(size_t)COMBO_STEP::Max>COLL_END_TIME;

	// 攻撃判定を発生させる距離
	const float SLASH_RANGE = 100.0f;

	// 踏み込みの始点の高さ(敵を狙う高さと合わせる)
	static constexpr float AIM_HEIGHT = 120.0f;

	// ダッシュスピード
	float DASH_SPEED;

#pragma endregion

#pragma region 受け取る参照変数・関数

	// 攻撃の当たり判定管理クラスの参照
	WeaponBase& kogetsu;

	const LockOnSystem& lockOn;

	Transform& playerTrans;

	const std::function<void(const Vector3&)> launch;

	//現在の所持トリガー
	const std::function<bool(void)> isTrigger;

	// 攻撃アニメーションの再生関数のポインタ
	std::function<void(void)> playAnimeDashReady;
	std::function<void(void)> playAnimeDashLoop;
	const std::function<void(void)> playAnimeSlashA1;
	const std::function<void(void)> playAnimeSlashA2;
	const std::function<void(void)> playAnimeSlashA3;

	// アニメーションの再生割合を取得する関数のポインタ
	const std::function<float(void)> getAnimeRatio;

	// 待機状態に戻る関数のポインタ
	const std::function<void(void)> changeStateIdle;

	// 攻撃判定のオンオフ関数のポインタ
	const std::function<void(void)> attackOn;
	const std::function<void(void)> attackOff;

#pragma endregion

	// 攻撃ステップ
	STEP step;

	//攻撃コンボ
	COMBO_STEP combo;

	//コンボ用受付フラグ
	bool isInputBuffered;

	// 追尾する目標の番号
	std::optional<int> targetId;

};

