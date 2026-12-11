#pragma once

#include <functional>
#include <map>
#include <optional>
#include <vector>

#include "../WeaponBase.h"

#include "AsteroidSwarm.h"
#include "Crosshair.h"
#include "ShooterConfig.h"
#include "State/ShooterStateBase.h"

#include "../../Common/AnimationController/CharacterAnimeTypeDefine.h"

class Asteroid;
class SmokeBurst;

class ShooterManager
	: public WeaponBase
{
public:

	// 操作の入れ口(プレイヤーは入力とカメラで、敵はAIで動かす)
	// 何も設定しないときは、プレイヤー用(ボタン・ズーム・カメラ・照準)になる
	struct Control
	{
		// 次の段階へ進める入力。空なら、外から Advance() を呼んで進める
		std::function<bool(void)> advance;

		// 撃つ向き。nulloptを返す(または空)なら、持ち主の正面へ撃つ
		std::function<std::optional<Vector3>(void)> getAimDir;

		// エイム(ズーム)のオンオフ
		std::function<void(bool)> setAiming;

		// エイム(ズーム)の入力
		std::function<bool(void)> isAimInput;

		// 画面中央の照準を描くか
		bool showCrosshair = false;
	};

	// コンストラクタ
	// ownerTrans: 持ち主のTransform / config: 武器の設定 / playAnime: 状態が変わったときに呼ぶアニメ再生関数
	ShooterManager(
		const Transform& ownerTrans,
		const ShooterConfig& config,
		const std::function<void(void)>& playAnime,
		const DecreaseTrionFunc& decreaseTrion = nullptr
	);

	~ShooterManager() override = default;

	// 読み込み
	void Load(void) override;

	// 更新(飛んでいる弾を動かし続けるため、武器が外れている間も呼ぶ)
	void Update(void) override { ActorBase::Update(); }

	// エイム中の発射方向を計算する
	std::optional<Vector3> CalcAimDir(void) const;

	// 現在の状態に合った待機アニメーションのIDを取得する
	int GetIdleAnimeID(void) const override;

	// 攻撃アニメーションのIDを取得する
	int GetAttackAnimeID(void) const override { return CHARACTER_ANIME::SLASH_A1; }

	// 武器が選ばれたとき
	void OnEquip(void) override;

	// 武器が外れたとき
	void OnUnequip(void) override;

	// 外で用意した弾を借りて使うための情報
	// 弾は作るのが重いので、敵はあらかじめ作っておいた弾を貸してもらう
	struct BulletSource
	{
		// 使う弾(所有は貸した側にあり、この武器は解放しない)
		std::vector<Asteroid*> bullets;

		// この武器が解放される時に呼ぶ関数(弾を返すため)
		// 貸した側が先に解放されていても安全なように、中では弾に触らず、印を付けるだけにすること
		std::function<void(void)> onRelease;
	};

	// 弾を外から借りる(Load の前に呼ぶ。呼ばなければ、自分で作る)
	void SetBulletSource(const BulletSource& source) { source_ = source; useSource_ = true; }

	// 操作の入れ口を差し替える(敵が使う時など。撃つ前に呼ぶ)
	void SetControl(const Control& control) { control_ = control; }

	// 次の段階へ進める(Idle→Cube→Split→Fire→Cube…。状態に合ったアニメも再生する)
	void Advance(void);

	// 何も出していない状態に戻す(手元の弾は消える)
	void Reset(void);

	// 今の段階
	SHOOTER_STATE GetShooterState(void) const { return currentState_; }

	// 弾を出して並べる中心の位置(撃つ向きを決める時の始点に使う)
	Vector3 GetBulletCenterPos(void) const { return GetCenterPos(); }

	// 持っている弾すべて(飛んでいない弾も含むので、Asteroid::GetState で調べる)
	const std::vector<Asteroid*>& GetBullets(void) const { return bullets_; }

private:

	void SubUpdate(void) override;
	void SubDraw(void) override;
	void SubRelease(void) override;

	// 描画タイプは常にUI
	ACTOR_DRAW_TYPE DefaultDrawType(void) const override { return ACTOR_DRAW_TYPE::Ui; }

	// 飛んでいる弾があるか
	bool IsBulletFlying(void) const;

	// 状態を切り替える
	void ChangeState(SHOOTER_STATE next);

	// 撃つ1回ごとのトリオン消費量(Load でパラメーターから読む)
	float fireTrionCost = 0.0f;

	// パラメーターに消費量が無いときの値
	static constexpr float DEFAULT_FIRE_TRION_COST = 1.5f;


	// アステロイド群の中心位置を取得する
	Vector3 GetCenterPos(void) const;

	// エイム(ズーム)のオンオフを設定する(プレイヤー用。ショルダーカメラをズームさせる)
	void SetAiming(bool aim) const;

	// プレイヤー用の操作(ボタン・ズーム・カメラ・照準)を作る
	Control MakePlayerControl(void);

	// 煙の生成
	void EmitSmoke(const Vector3& pos, const Vector3& normal);

private:

	// 中心位置の、手からのずらし量
	static constexpr float CENTER_OFFSET_RIGHT = 80.0f;

	// 中心位置の、手からのずらし量
	static constexpr float CENTER_OFFSET_UP = 60.0f;

	// エイム中に狙う点の、カメラからの距離
	static constexpr float AIM_TARGET_DISTANCE = 3000.0f;

	//スモークの生成量
	static constexpr int SMOKE_BURST_NUM = 6;

	// 武器の設定
	ShooterConfig config_;

	// 状態が変わったときに呼ぶアニメ再生関数
	std::function<void(void)> playAnime;

	// 操作の入れ口
	Control control_;

	// 借りた弾の情報(useSource_ がtrueの時だけ使う)
	BulletSource source_;
	bool useSource_ = false;

	// 弾の群れ
	AsteroidSwarm swarm_;

	// 持っている弾すべて(自分で作った弾は、この武器の子アクターが所有する。借りた弾は貸した側が所有する)
	std::vector<Asteroid*> bullets_;

	// 画面中央の照準
	Crosshair crosshair_;

	// 状態の一覧
	std::map<SHOOTER_STATE, ShooterStateBase*> states_;

	// 現在の状態
	SHOOTER_STATE currentState_;

	// 武器が選ばれているか
	bool equipped_ = false;

	// 煙
	std::vector<SmokeBurst*> smokes;
	//煙の発生回数
	int nextSmoke;
};
