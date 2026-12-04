#pragma once
#include "../../Common/CharacterBase/CharacterStateBase.h"
#include "../../../Common/Vector3.h"
#include "../../../Common/Quaternion.h"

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

		// カメラの回転を取得する関数（飛ばす向きと、刃の角度の基準になる）
		std::function<Quaternion(void)> getCameraRotation,

		// カメラの回転を止める／戻す関数
		std::function<void(bool)> setCameraLock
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

	// 狙い中の刃の線を、画面に描く（狙い中でなければ何もしない）
	void DrawAimLine(void) const;

	// 狙っている間の画面の演出(周りを暗くする)
	void DrawAimScreenEffect(void) const;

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

	// カメラの回転を取得する関数
	std::function<Quaternion(void)> getCameraRotation;

	// カメラの回転を止める／戻す関数
	std::function<void(bool)> setCameraLock;

#pragma endregion

	// 現在のステップ
	STEP step;

	// 狙いに入る（カメラを固定し、マウスを角度入力用に開放する）
	void BeginAim(void);

	// 狙いを終える（カメラとマウスを元に戻す）
	void EndAim(void);

	// スティック／マウスから、刃の角度を更新する
	void UpdateAimAngle(void);

	// 狙い中か
	bool isAiming = false;

	// 画面上の刃の角度（ラジアン。0=水平、π/2=垂直。上が正）
	float aimAngle = 0.0f;

	// 入力が示している刃の角度（aimAngleは、これへなめらかに近づく）
	float aimTarget = 0.0f;

	// 構え始めてからのフレーム数(画面の演出の濃さに使う)
	int aimFrames = 0;

};

