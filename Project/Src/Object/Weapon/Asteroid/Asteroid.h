#pragma once

#include <deque>
#include <optional>

#include "../WeaponBase.h"

#include "../Manager/ShooterConfig.h"

#include "../../Common/AnimationController/CharacterAnimeTypeDefine.h"

class SmokeBurst;

class Asteroid :
	public WeaponBase
{
public:

	// 弾の状態
	enum class STATE
	{
		// 手元で待機している
		Hold,

		// 発射されて飛んでいる
		Flying,

		// 命中して消えた
		Dead,
	};

	// コンストラクタ
	// ownerTrans: 持ち主(Jazz)のTransform / config: 弾の設定
	Asteroid(const Transform& ownerTrans, const ShooterConfig& config, const DecreaseTrionFunc& decreaseTrion = nullptr);

	~Asteroid() override = default;

	// 読み込み
	void Load(void) override;

	// 待機アニメーションのIDを取得する
	int GetIdleAnimeID(void) const override { return CHARACTER_ANIME::SWORD_IDLE_R; }

	// 攻撃アニメーションのIDを取得する
	int GetAttackAnimeID(void) const override { return CHARACTER_ANIME::SLASH_A1; }

	// 元の大きさを取得する
	float GetBaseScale(void) const { return baseScale; }

	// 手元に出す
	void Appear(void);

	// 消す
	void Disappear(void);

	// 座標と大きさを設定する
	void Place(const Vector3& pos, const Vector3& scale);

	// 発射する
	// index, count: 同時に撃つ count 発のうちの何発目か(囲む弾の広がる方向を決める)
	void Fire(const Vector3& dir, int index = 0, int count = 1);

	// 手元の状態に戻す
	void Recall(void);

	// 現在の状態を取得する
	STATE GetState(void) const { return state_; }

	// 進行方向を取得する
	const Vector3& GetDirection(void) const { return moveDir_; }

	// 当たられた側(プレイヤーなど)が、与えるダメージと進む向きを受け取る(1発につき1回だけtrue)
	bool ConsumeHit(float& outDamage, Vector3& outDir);

	// 当たり判定の通知
	void OnCollision(COLLIDER_TAG ownTag, const ColliderBase& other, const CollisionResult& result) override;

	//デフォルト描画タイプの設定
	ACTOR_DRAW_TYPE DefaultDrawType(void)const override { return ACTOR_DRAW_TYPE::Alpha; }

	// 命中時のコールバック関数を設定する
	void SetHitCallback(const std::function<void(const Vector3&, const Vector3&)>& cb) { onHit = cb; }

	void OnEquip(void)override;
	void OnUnequip(void)override;

private:

	void SubInit(void) override;
	void SubUpdate(void) override;
	void SubDraw(void) override;
	void SubRelease(void) override;

	// 動きをリセットする
	void ResetMotion(void);

	// 命中して消える
	void Kill(void);

	// 囲む弾の、広がる方向を決めて向きを変える
	void StartSurround(int index, int count);

	// 囲む弾の向きを更新する
	void UpdateSurround(void);

	// 目標へ向きを寄せる
	void Steer(const Vector3& targetPos);

	// 指定した方向へ向きを寄せる(rate: 1フレームに寄せる割合)
	void TurnTo(const Vector3& dir, float rate);

private:

	// 軌跡として覚えておく最大数
	static constexpr int TRAIL_MAX = 10;

	// 飛行中の加速度
	static constexpr float FIRE_ACCEL = 1.0f;

	// 追尾の旋回の強さ
	static constexpr float HOMING_TURN_RATE = 0.08f;

	// 囲む弾: 広がる強さ(大きいほど横へ飛び出す)
	static constexpr float SURROUND_SPREAD = 1.5f;

	// 囲む弾: 目標がいない時の広がる強さ
	static constexpr float SURROUND_SPREAD_NO_TARGET = 0.6f;

	// 囲む弾: 曲がり始めるまでのフレーム数
	static constexpr float SURROUND_SPREAD_FRAMES = 8.0f;

	// 囲む弾: 目標がこの距離より近いと、広がりを弱める
	static constexpr float SURROUND_FULL_DISTANCE = 1000.0f;

	// 囲む弾: 目標の横を狙う幅(目標までの距離に対する割合と、その最大)
	// 近づくほど0になるので、横へ膨らんでから目標へ集まる
	static constexpr float SURROUND_OFFSET_RATE = 0.6f;
	static constexpr float SURROUND_OFFSET_MAX = 600.0f;

	// 囲む弾: 旋回の強さの初期値・1フレームごとの増加・最大
	// (だんだん強くして、目標の周りを回り続けないようにする)
	static constexpr float SURROUND_TURN_START = 0.06f;
	static constexpr float SURROUND_TURN_ADD = 0.016f;
	static constexpr float SURROUND_TURN_MAX = 0.6f;

	// 現在の状態
	STATE state_;

	// 進行方向
	Vector3 moveDir_;

	// 当たった分のダメージを、すでに渡したか(撃つたびに戻す)
	bool hitConsumed_ = false;

	// 軌跡
	std::deque<Vector3> trail_;

	// 元の大きさ
	float baseScale;

	// 弾の設定
	ShooterConfig config;

	// この弾の速さの倍率(撃つたびに決める)
	float speedRate_ = 1.0f;

	// 囲む弾: 撃った方向 / 広がる方向 / 広がる強さ(0～1) / 撃ってからのフレーム数
	Vector3 fireDir_;
	Vector3 sideDir_;
	float spreadScale_ = 1.0f;
	float flyFrames_ = 0.0f;

	// 追尾する目標の番号(発射した瞬間に決める)
	std::optional<int> targetId_;

	// 消えるまでの残りフレーム(config.lifeFramesが0なら使わない)
	float lifeLeft_ = 0.0f;

	// 撃ってから飛んだ距離と、前のフレームの位置(config.rangeが0なら使わない)
	float flownDistance_ = 0.0f;
	Vector3 lastPos_;

	// 命中時のコールバック関数
	std::function<void(const Vector3&, const Vector3&)> onHit;

};
