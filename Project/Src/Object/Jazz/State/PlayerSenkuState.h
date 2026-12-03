#pragma once
#include "../../Common/CharacterBase/CharacterStateBase.h"
#include "../../../Common/Vector3.h"

class WeaponBase;

class PlayerSenkuState :
    public CharacterStateBase
{
public:

	PlayerSenkuState(
		WeaponBase& senku,

		std::function<bool(void)> isTrigger,

		std::function<void(void)> playAnimeSheathed,
		std::function<void(void)> playAnimeDraw,
		std::function<void(void)> changeStateIdle,

		std::function<float(void)> getAnimeRatio,

		// 旋空を飛ばす向きを取得する関数
		std::function<Vector3(void)> getAimDir
	);

	~PlayerSenkuState()override = default;

	// 自分の状態に遷移する条件関数
	void OwnStateConditionUpdate(void)override;

	// 状態遷移後1度行う初期化処理
	void Enter(void)override;
	// 更新処理
	void Update(void)override;
	// 状態遷移前1度行う終了処理
	void Exit(void)override;

private:

	// 攻撃ステップ
	enum class STEP
	{
		// 納刀
		Sheathed,

		// 狙い中（ボタンを離したら発射）
		Aim,

		// 攻撃判定発生中
		Draw,

		// 後隙
		Recovery
	};

#pragma region 受け取る参照変数・関数

	// 武器の参照
	WeaponBase& senku;

	// 現在の所持トリガー
	std::function<bool(void)> isTrigger;

	// 納刀アニメーションの再生関数のポインタ
	const std::function<void(void)> playAnimeSheathed;
	// 抜刀アニメーションの再生関数のポインタ
	const std::function<void(void)> playAnimeDraw;
	// 待機状態に戻る関数のポインタ
	std::function<void(void)> changeStateIdle;

	// アニメーションの再生比率を取得する関数のポインタ
	std::function<float(void)> getAnimeRatio;

	// 飛ばす向きを取得する関数
	std::function<Vector3(void)> getAimDir;

#pragma endregion

	// 攻撃ステップ
	STEP step;

};

