#pragma once

#include <functional>
#include <optional>
#include <vector>

#include "../Common/CharacterBase/CharacterBase.h"
#include "../Common/Effect/PolyDecompose/PolyDecompose.h"

#include "../Common/AnimationController/CharacterAnimeTypeDefine.h"

#include "Navigation/AStar.h"

class NavGrid;
class NavManager;
class EnemyChaseState;
class Kogetsu;
class GroundMotionController;
class Asteroid;
class ShooterManager;
class Grasshopper;
class AutoShield;
class Senku;

// 敵
// 目標(プレイヤー)を視界に入れたら、経路探索しながら追いかける
//   Idle  : 待機。視界に目標が入ったらChaseへ
//   Chase : 追跡。見失っても最後に見た位置へ向かい、一定時間見つからなければIdleへ
class Enemy : public CharacterBase
{
public:

	// 経路探索の共有情報(グリッドと探索の窓口は全員で1つを使い回す)
	// 敵の種類
	enum class TYPE
	{
		Melee,		// 近接型(弧月で斬る)
		Shooter,	// 射撃型(離れた所から弾を撃つ)
		Duel,		// 1対1用(離れたら弾を撃ち、近づいたら弧月で斬る)
	};

	// 敵のパラメーターのフォルダ
	static constexpr const char* PARAMETER_PATH = "Data/Parameter/Character/Rasenoniumu/";

	struct NavContext
	{
		const NavGrid* grid;
		NavManager* manager;
	};

	// 戦闘まわりの設定(弧月と、攻撃がプレイヤーに当たった時の通知)
	struct Combat
	{
		// 敵の種類
		TYPE type = TYPE::Melee;

		// 複製元の弧月モデル(-1ならファイルから読み込む)
		int swordModel = -1;

		// 射撃型が撃つ弾(あらかじめ作った弾を借りる。空なら、自分で作る)
		std::vector<Asteroid*> bullets;

		// 弾を返す時に呼ぶ関数(借りた弾があるときだけ)
		std::function<void(void)> releaseBullets;

		// ハウンドの弾と、返す時に呼ぶ関数(1対1用の敵だけ)
		std::vector<Asteroid*> houndBullets;
		std::function<void(void)> releaseHound;

		// 目標に隙があるか(1対1用の敵が、飛び込むのに使う。空なら飛び込まない)
		std::function<bool(void)> isTargetVulnerable;

	};

	/// <param name="nav">経路探索の共有情報</param>
	/// <param name="targetPos">追う目標の座標(参照先は敵より長く生きていること)</param>
	/// <param name="spawnPos">出現位置</param>
	/// <param name="baseModel">複製元のモデルハンドル(-1ならファイルから読み込む。毎回の読み込みは重いので、複製を使う)</param>
	/// <param name="peers">同じ場にいる敵の一覧(互いに離れるために使う。自分も含んでよい)</param>
	/// <param name="combat">弧月の複製元と、攻撃が当たった時の通知</param>
	Enemy(const NavContext& nav, const Vector3* targetPos, const Vector3& spawnPos, const std::vector<Enemy*>* peers, int baseModel = -1, const Combat& combat = Combat());

	~Enemy()override = default;

	void Load(void)override;

	// 描画(生成演出中は、ポリゴン分解で描く)
	void Draw(void)override;

	// 出現演出の間は、影を落とさない
	void DrawShadow(void)override { if (!IsSpawning()) { CharacterBase::DrawShadow(); } }

	// 生成演出の最中か
	bool IsSpawning(void)const { return spawnEffect != nullptr; }

	// 生成演出の設定(長さ・破片の動き)を変える。シーンに追加する前に呼ぶ
	void SetSpawnParams(const PolyDecompose::Params& params) { spawnParams = params; }

	// 目標が見えているか
	bool CanSeeTarget(void)const { return canSeeTarget; }

	// 追跡中か
	bool IsChasing(void)const;

	// 倒された状態にする(実際の撤去はEnemyManagerが行う。攻撃のダメージ処理から呼ぶ想定)
	void Defeat(void) { defeated = true; AttackOff(); }
	bool IsDefeated(void)const { return defeated; }

	// 倒されたら、動きを止めて白く光る(ベイルアウト演出の溜め)
	void Update(void)override;

	// ベイルアウト演出を始めたか / 始めた印を付ける
	bool IsBailingOut(void)const { return bailingOut; }
	void StartBailOut(void) { bailingOut = true; }

	// 弾ける時間になったか(なったら撤去してよい)
	bool IsBodyGone(void)const;

	// トリオンが0になったら、倒れた状態にする(ゲームオーバーにはならない)
	void OnDeath(void) override;

	// 射撃型が持っている弾をすべて out に足す(射撃型でなければ何もしない)
	void CollectBullets(std::vector<Asteroid*>& out)const;

	// 現在位置
	Vector3 GetPos(void)const { return trans.pos; }

	// 残りのトリオンの割合(レーダーの表示に使う)
	float GetTrionRate(void)const { return GetTrionRatio(); }

	// 敵ごとの通し番号(ロックオン先を覚えるのに使う)
	int GetId(void)const { return id; }

	// 直近のモデル準備(読み込み or 複製)にかかった時間(ミリ秒。計測用)
	static double GetLastModelLoadMs(void) { return lastModelLoadMs; }


	// デバッグ描画(視線の向き、状態、経路)
	void DrawDebug(void)const;

	void OnCollision(COLLIDER_TAG ownTag, const ColliderBase& other, const CollisionResult& result)override;

private:

	// 状態定義
	enum class STATE
	{
		None = -1,

		Idle,
		Chase,

		// 跳びながら追跡(屋上や空中の目標を追う)
		Air,

		Attack,

		// 射撃(1対1用の敵だけが使う)
		Shoot,

		// ハウンド(1対1用の敵だけが使う)
		Hound,

		// グラスホッパーで飛び込む(1対1用の敵だけが使う)
		Lunge,

		// 旋空(1対1用の敵だけが使う)
		SenkuSlash,

		Max
	};

#pragma region アニメーション関係定義

	// アニメーション再生速度テーブル(プレイヤーと同じモデルを使うため同じ並び)
	static constexpr float ANIME_SPEED_TABLE[CHARACTER_ANIME::MAX] =
	{
		0.5f,	// Idle
		0.5f,	// Walk
		0.5f,	// SwordIdle.R
		0.5f,	// ShildIdle.L
		0.7f,	// SlashA1
		0.7f,	// SlashA2
		0.6f,	// SlashA3
		0.5f,	// AsteroidIdle.R
		0.5f,	// AsteroidCreate.R
		1.5f,	// AsteroidIdleShot.R
		0.5f,	// JumpStart
		0.5f,	// Jumping
		0.5f,	// JumpEnd
		0.5f,	// Run
	};

	// アニメーションループ再生フラグテーブル
	static constexpr bool ANIME_LOOP_TABLE[CHARACTER_ANIME::MAX] =
	{
		true,	// Idle
		true,	// Walk
		true,	// SwordIdle.R
		true,	// ShildIdle.L
		false,	// SlashA1
		false,	// SlashA2
		false,	// SlashA3
		true,	// AsteroidIdle.R
		true,	// AsteroidCreate.R
		true,	// AsteroidIdleShot.R
		false,	// JumpStart
		true,	// Jumping
		false,	// JumpEnd
		true,	// Run
	};

#pragma endregion

	void SubInit(void)override;
	void SubUpdate(void)override;
	void SubRelease(void)override;

	// 目標が見えているかを更新する
	void UpdatePerception(void);

	// 見失わずに、目標をずっと追い続けるか(1対1のボスだけ。町のどこにいても追ってくる)
	bool AlwaysTrack(void)const { return combat.type == TYPE::Duel; }

	// 追跡を続けるべきか(見えている、または見失ってからまだ間もない)
	bool ShouldChase(void)const;

	// 跳んで追うべきか(自分か目標が、屋上や空中にいる)を更新する
	void UpdateAirChase(void);

	// 目標の足場を調べて、敵が思っている目標の高さを更新する
	void UpdateGoalHeight(void);

	// 地上(経路探索のグリッドの床の上)にいるか。空中なら、真下が地上か
	bool IsOverStreet(const Vector3& pos)const;

	// グラスホッパーで跳ぶ(tilt: 傾ける方向)
	void Hop(const Vector3& tilt);

	// 追う目標の座標(見えていれば現在位置、見えなければ最後に見た位置)
	Vector3 GetChaseGoal(void)const;

	// 攻撃を始めてよいか(クールダウン明けで、目標が見えていて、射程内)
	bool CanStartAttack(void)const;

	// 目標が見えていて、指定の距離以内か(射撃型が使う)
	bool IsTargetShootable(float range)const;

	// 弾を撃ち始めてよいか(地面にいるかは見ない。1対1用の敵が使う)
	bool CanStartShoot(void)const;

	// ハウンドを撃ち始めてよいか(見えていない目標にも撃てる)
	bool CanStartHound(void)const;

	// 立ち止まって撃てるか(地面にいて、跳びながら撃っている最中でもない)
	bool CanStandAndShoot(void)const;

	// 武器を使った分のトリオンを払う(自分の武器で倒れないよう、少なくなったら払わない)
	void PayTrion(float cost);

	// 跳びながら撃つ処理
	void UpdateAirShoot(void);

	// 飛び込む状態を作る
	void SetupLunge(GroundMotionController& motion);

	// 飛び込んでよいか(目標に隙がある時だけ)
	bool CanStartLunge(void)const;

	// グラスホッパーで、目標の手前に着くように飛び込む
	void LaunchLunge(void);

	// 旋空の状態を作る
	void SetupSenku(GroundMotionController& motion);

	// 目標がビルに挟まれた所にいるか
	bool IsTargetBetweenBuildings(void)const;

	// 旋空を撃ち始めてよいか(ビルごと斬れるので、見えていない目標にも撃てる)
	bool CanStartSenku(void)const;

	// 旋空を飛ばす
	void FireSenku(void);

	// 体の色を、状態に合わせて変える
	void UpdateTint(void);

	// シールドを使うかどうかを切り替える
	void UpdateShield(void);

	// 次の射撃までの間を空けて、次に撃つ武器を決める
	void DecideNextShoot(void);

	// 弾を撃っている最中か
	bool IsShooting(void)const;

	// 1回撃ち終わった後の処理
	void FinishShoot(void);

	// 弾を撃つ向き(目標がいなければ nullopt)
	std::optional<Vector3> GetShootDirection(void)const;

	// ハウンドの状態を作る
	void SetupHound(GroundMotionController& motion);

	// 射撃の状態を作る
	void SetupShootAttack(GroundMotionController& motion);

	// 近くにいる他の敵から離れる向き(長さ0?1)
	Vector3 ComputeSeparation(void)const;

	// 経路探索の共有情報
	const NavContext nav;

	// 目標の座標(参照のみ)
	const Vector3* targetPos;

	// 出現位置
	const Vector3 spawnPos;

	// 同じ場にいる敵の一覧(参照のみ)
	const std::vector<Enemy*>* peers;

	// 複製元のモデル(-1なら読み込む)
	const int baseModel;

	// 戦闘まわりの設定
	const Combat combat;

	static inline double lastModelLoadMs = 0.0;

	// 次に作る敵の番号 / この敵の番号
	static inline int nextId = 0;
	const int id = nextId++;

	// 倒されたか
	bool defeated;

	// ベイルアウト演出を始めたか / 倒されてからの経過フレーム
	bool bailingOut = false;
	float bailFrame = 0.0f;

	// 追跡状態(CharacterBaseが所有する。デバッグ表示用に保持)
	EnemyChaseState* chaseState;

	// 目標が見えているか
	bool canSeeTarget;

	// 最後に目標を見た位置があるか / その位置
	bool hasLastKnownPos;
	Vector3 lastKnownPos;

	// 目標を見失ってからの経過フレーム
	float lostFrames;

	// 弧月(Actorの所有は、この敵の子アクター)
	Kogetsu* kogetsu;

	// グラスホッパー(Actorの所有は、この敵の子アクター) / 消えるまでの残りフレーム
	Grasshopper* grasshopper = nullptr;
	float grasshopperFrames = 0.0f;

	// 跳んで追うべきか / 次に調べるまでの残りフレーム / 目標がずっと高い所にいるフレーム数
	bool needAirChase = false;
	float airCheckTimer = 0.0f;
	float highFrames = 0.0f;

	// 敵が思っている目標の高さ(跳んだだけでは変えず、変わる時も少し遅れて気づく)
	float goalHeight = 0.0f;
	bool goalHeightValid = false;

	// 目標が足場を離れてからのフレーム数 / 高さが変わったことに気づくまでの残りフレーム
	float targetAirFrames = 0.0f;
	float reactFrames = 0.0f;

	// 目標が最後に地上にいたか
	bool targetOnStreet = true;
	// 射撃武器(射撃型のみ。プレイヤーと同じ ShooterManager。この敵の子アクターで、弾もこの敵が持つ)
	ShooterManager* shooter;

	// ハウンド(1対1用の敵だけ) / 次に撃つのはハウンドか
	ShooterManager* hound = nullptr;
	bool nextIsHound = false;

	// 次に飛び込めるまでの残りフレーム
	float lungeCooldown = 0.0f;

	// 旋空(1対1用の敵だけ) / 次に撃てるまでの残りフレーム / 構えている最中か
	Senku* senku = nullptr;
	float senkuCooldown = 0.0f;
	bool senkuCharging = false;

	// 体の色(変わった時だけ設定する)
	enum class TINT { Normal, Charge, Hit };
	TINT tint = TINT::Normal;

	// オートシールド(1対1用の敵だけ) / 使っているか / 板を出している最中か / 次に使えるまでの残りフレーム
	AutoShield* autoShield = nullptr;
	bool shieldOn = false;
	bool shielding = false;
	float shieldCooldown = 0.0f;

	// 跳びながら撃っている武器(撃っていなければnullptr) / 今の段階に入ってからのフレーム数
	ShooterManager* airWeapon = nullptr;
	float airShootTimer = 0.0f;

	// 攻撃を受けて赤く光っている残りフレーム
	float hitFlashFrames = 0.0f;

	// 最後に当たった旋空の番号(同じ一振りで何度も当たらないように)
	int lastSenkuId = -1;

	// 次に攻撃できるまでの残りフレーム
	float attackCooldown;

	// 次に弾を撃てるまでの残りフレーム(1対1用の敵が使う)
	float shootCooldown;


	// 生成演出
	PolyDecompose* spawnEffect;

	// 生成演出の経過フレーム
	float spawnFrame;

	// 生成演出の設定(初期値はPolyDecompose::Paramsの固定値)
	PolyDecompose::Params spawnParams;


#pragma region 外部パラメータの読み込み

	// 視界の距離
	const float SIGHT_RANGE = GetParameter("Init", "SightRange");

	// 視野角。追跡中は全方位を見られるものとする
	const float SIGHT_HALF_ANGLE_DEG = GetParameter("Init", "SightHalfAngleDeg");

	// 追跡中は、見失いにくいように視界の距離を伸ばす倍率
	const float CHASE_SIGHT_RANGE_RATE = GetParameter("Init", "ChaseSightRangeRate");

	// 見失ってから、最後に見た位置を探し続けるフレーム数
	const float LOSE_SIGHT_FRAMES = GetParameter("Init", "LoseSightFrames");

	// 他の敵から離れ始める距離(コライダーの直径80より少し大きい)
	const float SEPARATION_RADIUS = GetParameter("Init", "SeparationRadius");

	// 目の高さ / 目標を狙う高さ(足元からの高さ)
	const float EYE_HEIGHT = GetParameter("Init", "EyeHeight");
	const float TARGET_AIM_HEIGHT = GetParameter("Init", "TargetAimHeight");

	// 攻撃を始める距離(水平)/ 目標との高さの差の許容 / 攻撃の後の、次の攻撃までの間隔
	const float ATTACK_RANGE = GetParameter("Init", "AttackRange");
	const float ATTACK_HEIGHT_TOLERANCE = GetParameter("Init", "AttackHeightTolerance");
	const float ATTACK_COOLDOWN_FRAMES = GetParameter("Init", "AttackCooldownFrames");

	// 攻撃判定(前方に出す球)の大きさ / キャラから見た中心(ダメージは攻撃力・トリオン消費の表)
	const float ATTACK_RADIUS = GetParameter("Init", "AttackRadius");
	const Vector3 ATTACK_OFFSET = GetParameterToVector3("Init", "AttackOffset");

	// 射撃を始める距離 / 射撃を続ける距離 / 1個→分割・分割→発射・硬直・発射→次の1個までの時間(フレーム)
	const float SHOOT_RANGE = GetParameter("Init", "ShootRange");
	const float SHOOT_KEEP_RANGE = GetParameter("Init", "ShootKeepRange");
	const float SHOOT_CUBE_FRAMES = GetParameter("Init", "ShootCubeFrames");
	const float SHOOT_SPLIT_FRAMES = GetParameter("Init", "ShootSplitFrames");
	const float SHOOT_RECOVERY_FRAMES = GetParameter("Init", "ShootRecoveryFrames");
	const float SHOOT_INTERVAL_FRAMES = GetParameter("Init", "ShootIntervalFrames");

	// 弾の速さ(ダメージは攻撃力・トリオン消費の表)
	const float BULLET_SPEED = GetParameter("Init", "BulletSpeed");

	// モデルサイズ
	const float SCALE = GetParameter("Init", "Scale");

#pragma endregion

};
