#include "Enemy.h"

#include <chrono>
#include <algorithm>
#include <cmath>
#include <iterator>

#include "../../pch.h"

#include "../../Utility/Utility.h"

#include "../../Manager/TimeScale/TimeScale.h"

#include "../Common/Collider/CapsuleCollider.h"
#include "../Common/CharacterBase/Trion.h"
#include "../Common/DataLoad/BattleParameter.h"
#include "../Common/PhysicsBody/PhysicsBody.h"
#include "../Common/MotionController/GroundMotionController.h"
#include "../Common/AnimationController/AnimationController.h"

#include "Navigation/NavGrid.h"
#include "Navigation/NavManager.h"
#include "State/EnemyIdleState.h"
#include "State/EnemyChaseState.h"
#include "State/EnemyAirState.h"
#include "State/EnemyLungeState.h"
#include "State/EnemyAttackState.h"
#include "State/EnemyShootState.h"

#include "../Weapon/Asteroid/Asteroid.h"
#include "../Weapon/Manager/ShooterManager.h"

#include "../Weapon/Kogetsu/Kogetsu.h"
#include "../Weapon/Grasshopper/Grasshopper.h"
#include "../Weapon/Shield/AutoShield.h"
#include "../Weapon/Senku/Senku.h"
#include "../../Manager/Collision/CurrentCollisionManager.h"
#include "../Common/Effect/PolyDecompose/PolyDecompose.h"
#include "../Common/Effect/BailOut/BailOut.h"
#include "../../Manager/Camera/CurrentCamera.h"

namespace
{
	// 地上での追跡の速さ
	constexpr float CHASE_SPEED = 12.0f;

	// ジャンプの速さ(プレイヤーと同じ)
	constexpr float JUMP_SPEED = 30.0f;

	// グラスホッパーを出しておく時間(フレーム)
	constexpr float GRASSHOPPER_FRAMES = 30.0f;

	// 跳んで追うべきかを調べる間隔(フレーム)
	constexpr float AIR_CHECK_INTERVAL = 10.0f;

	// 床の高さがこれより違えば、地上ではないとみなす
	constexpr float STREET_HEIGHT = 150.0f;

	// 目標がこれより高い所に、この時間(フレーム)いたら、下が地上でも跳んで追う
	constexpr float HIGH_TARGET = 600.0f;
	constexpr float HIGH_TARGET_FRAMES = 60.0f;

	// 目標が足場からこれより離れたら、跳んでいるとみなす
	constexpr float TARGET_AIR_HEIGHT = 60.0f;

	// 目標がこの時間(フレーム)より長く跳んでいたら、飛び続けているとみなして高さを追う
	// (普通のジャンプは約67フレームで着地するので、それには反応しない)
	constexpr float TARGET_FLY_FRAMES = 80.0f;

	// 目標の高さがこれより変わったら、気づくまでに時間がかかる(フレーム。最小と、ばらつきの幅)
	constexpr float REACT_HEIGHT = 100.0f;
	constexpr int REACT_FRAMES_MIN = 25;
	constexpr int REACT_FRAMES_RANGE = 20;

	// 1対1用の敵が弾を撃つ距離(これより近ければ、撃たずに斬りに行く / これより遠ければ、近づく)
	constexpr float DUEL_SHOOT_MIN = 700.0f;
	constexpr float DUEL_SHOOT_MAX = 5000.0f;

	// 目標が隠れてからこの時間(フレーム)が過ぎたら、見えなくてもハウンドを撃つ / その時に届く距離
	constexpr float HOUND_HIDDEN_FRAMES = 60.0f;
	constexpr float HOUND_HIDDEN_MAX = 4000.0f;

	// ずっと追い続ける敵の、視界の距離(上の撃つ距離より長くする)
	constexpr float ALWAYS_TRACK_SIGHT = 6000.0f;

	// 1対1用の敵が、出現してから撃つまで / 撃ってから次に撃つまで(フレーム。最小と、ばらつきの幅)
	// (撃つ時に前の弾は消えるので、弾の寿命(180フレーム)より短くしない)
	constexpr float DUEL_SHOOT_START = 90.0f;
	constexpr int DUEL_SHOOT_COOLDOWN_MIN = 120;
	constexpr int DUEL_SHOOT_COOLDOWN_RANGE = 90;

	// 敵の旋空が飛ぶ時間(フレーム。1フレームに90進むので、約2700届く)
	constexpr float SENKU_LIFE_FRAMES = 30.0f;

	// 1対1用の敵が保つ間合い(弧月は一撃が重いので、引き気味に戦って弾を撃つ)
	// これより近ければ下がり、STOPまで来たら止まり、RESTARTより離れたら追いかける
	constexpr float DUEL_KEEP = 700.0f;
	constexpr float DUEL_STOP = 1100.0f;
	constexpr float DUEL_RESTART = 1400.0f;

	// 屋上などで追う時に止まる距離
	constexpr float DUEL_AIR_STOP = 900.0f;

	// 隙を見て飛び込む距離 / 高さの差の上限 / 次に飛び込むまで(フレーム)
	constexpr float LUNGE_MIN = 400.0f;
	constexpr float LUNGE_MAX = 1400.0f;
	constexpr float LUNGE_HEIGHT = 300.0f;
	constexpr float LUNGE_COOLDOWN = 240.0f;

	// 飛び込む時の、グラスホッパーの速さ・重力(角度の計算に使う) / 目標の手前に着く距離
	constexpr float LUNGE_SPEED = 40.0f;
	constexpr float LUNGE_GRAVITY = 0.9f;
	constexpr float LUNGE_SHORT = 150.0f;

	// 旋空を撃つ距離(届く距離より短くする) / 次に撃つまで(フレーム。最小と、ばらつきの幅)
	constexpr float SENKU_MIN = 300.0f;
	constexpr float SENKU_MAX = 2500.0f;

	// 開けた場所にいる目標には、この距離まで近づいてから撃つ
	constexpr float SENKU_OPEN_MAX = 1200.0f;

	// 目標がビルの陰に隠れてから、旋空を撃つまで(フレーム。ハウンドより先に撃つ)
	constexpr float SENKU_HIDDEN_FRAMES = 20.0f;

	// 両側のこの距離以内にビルがあれば、ビルの間にいるとみなす
	constexpr float BETWEEN_DISTANCE = 800.0f;
	constexpr int SENKU_COOLDOWN_MIN = 300;
	constexpr int SENKU_COOLDOWN_RANGE = 180;

	// 旋空を飛ばすタイミング(振りのアニメーションの割合。ここまでが、避けるための予告になる)
	constexpr float SENKU_FIRE_RATIO = 0.45f;

	// シールドの板が消えてから、次に使えるまで(フレーム)。この間は弾が通る
	constexpr float SHIELD_COOLDOWN = 180.0f;

	// トリオンの割合がこれより少なければ、シールドを使わない(シールドで力尽きないように)
	constexpr float SHIELD_TRION_MIN = 0.1f;

	// トリオンの割合がこれより少なければ、武器を使ってもトリオンを払わない(自分の武器で倒れないように)
	constexpr float COST_TRION_MIN = 0.1f;

	// 攻撃を受けて赤く光る時間(フレーム)
	constexpr float HIT_FLASH_FRAMES = 6.0f;
}

Enemy::Enemy(const NavContext& nav, const Vector3* targetPos, const Vector3& spawnPos, const std::vector<Enemy*>* peers, int baseModel, const Combat& combat) :
	CharacterBase(PARAMETER_PATH),

	nav(nav),
	targetPos(targetPos),
	spawnPos(spawnPos),
	peers(peers),
	baseModel(baseModel),
	combat(combat),
	defeated(false),

	chaseState(nullptr),

	canSeeTarget(false),
	hasLastKnownPos(false),
	lastKnownPos(),
	lostFrames(0.0f),

	kogetsu(nullptr),
	shooter(nullptr),
	attackCooldown(0.0f),
	shootCooldown(DUEL_SHOOT_START),

	spawnEffect(nullptr),
	spawnFrame(0.0f)
{
}

void Enemy::Load(void)
{
#pragma region オブジェクト設定

	// 動的オブジェクトとしての処理を有効にする
	SetColliderMobility(COLLIDER_MOBILITY::Movable);

	// 物理挙動の有効化
	EnablePhysics();
	GetPhysicsBody()->SetGravityEnabled(true);
	GetPhysicsBody()->SetRestitution(0.0f);
	GetPhysicsBody()->SetMode(PhysicsBody::MotionMode::Character);

	// 当たり判定による押し出しを有効にする
	SetContactResponseEnabled(true);
	GetPhysicsBody()->SetMass(1.0f);

	// 移動操作(プレイヤーと同じ設定。最高速度は追跡状態が設定する)
	GroundMotionController* motion = new GroundMotionController();
	AddMotionController(motion);
	motion->SetTransform(&trans);
	motion->SetGroundedSource(GroundedFlag());
	motion->SetGroundAcceleration(3.0f);
	motion->SetAirAcceleration(3.0f);
	motion->SetMomentumSteering(0.2f);
	motion->SetMomentumThreshold(40.0f);
	motion->SetJumpSpeed(JUMP_SPEED);

#pragma endregion

#pragma region モデル設定

	// 仮のモデル(プレイヤーと同じ)。複製元があれば複製する(ファイルからの読み込みは重い)
	const auto modelStart = std::chrono::high_resolution_clock::now();
	if (baseModel >= 0) { ModelDuplicate(baseModel); }
	else { trans.LoadModel("Character/Rasenoniumu/Rasenoniumu"); }
	lastModelLoadMs = std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - modelStart).count();
	trans.SetLocalRotation(Quaternion::FromRotationY(Deg2Rad(180.0f)));

	// 射撃型は、見分けが付くように青みを掛ける
	if (combat.type == TYPE::Shooter) { MV1SetDifColorScale(trans.model, GetColorF(0.45f, 0.65f, 1.0f, 1.0f)); }

#pragma endregion

#pragma region アニメーション設定

	CreateAnimationController();
	AddInFbxAnimation(CHARACTER_ANIME::MAX, ANIME_SPEED_TABLE, ANIME_LOOP_TABLE);
	anime->SetPositionCorrectionFrame("mixamorig:Hips");
	anime->SetPositionCorrection(true);

#pragma endregion

#pragma region コライダー生成

	AddCollider(
		new CapsuleCollider(
			COLLIDER_TAG::Enemy,
			GetParameterToVector3("Collider", "ColliderStartPos"),
			GetParameterToVector3("Collider", "ColliderEndPos"),
			GetParameter("Collider", "Radius")
		)
	);

	// 攻撃判定(キャラの前方に出す球)。弧月のコライダーはメッシュカット専用なので、判定には使わない
	if (combat.type != TYPE::Shooter)
	{
		CreateAttackCollider(COLLIDER_TAG::EnemyAttack, COLLIDER_TAG::Player, ATTACK_RADIUS, ATTACK_OFFSET, BattleParameter::Get("KogetsuDamage"));
	}

#pragma endregion

#pragma region 状態設定

	// 待機状態
	AddState(
		STATE::Idle,
		new EnemyIdleState(
			[this]() { return ShouldChase(); },
			[this]() { AnimePlay(CHARACTER_ANIME::IDLE); }
		)
	);

	// 追跡状態
	EnemyChaseState::Params chaseParams;
	chaseParams.moveSpeed = CHASE_SPEED;
	if (combat.type == TYPE::Duel)
	{
		chaseParams.keepDistance = DUEL_KEEP;
		chaseParams.stopDistance = DUEL_STOP;
		chaseParams.restartDistance = DUEL_RESTART;
	}
	chaseState = new EnemyChaseState(
		chaseParams,
		*motion,
		*nav.manager,
		[this]() { return trans.pos; },
		[this]() { return GetChaseGoal(); },
		[this]() { return ShouldChase(); },
		[this]() { return ComputeSeparation(); },
		[this]() { AnimePlay(CHARACTER_ANIME::RUN); },
		[this]() { AnimePlay(CHARACTER_ANIME::IDLE); }
	);
	AddState(STATE::Chase, chaseState);

	// ボスだけが、グラスホッパーで跳んで屋上や空中まで追う(雑魚敵は地上だけを追う)
	if (combat.type == TYPE::Duel)
	{
		// グラスホッパー(入力では動かさず、跳ぶ時にこちらで出す)
		grasshopper = new Grasshopper(trans, nullptr, [this](float cost) { PayTrion(cost); });
		grasshopper->SetUserControl(false);
		AddChildActor(grasshopper);
		grasshopper->SetIsActive(true);

		// 跳びながら追跡する状態
		EnemyAirState::Callbacks air;
		air.getPos = [this]() { return trans.pos; };
		air.getVelocity = [this]() { return GetPhysicsBody()->GetVelocity(); };
		air.getGoal = [this]()
		{
			Vector3 goal = GetChaseGoal();
			if (goalHeightValid) { goal.y = goalHeight; }
			return goal;
		};
		air.isNeeded = [this]() { return needAirChase && ShouldChase(); };
		air.isBlocked = [this](const Vector3& origin, const Vector3& direction, float distance)
		{
			RaycastHit hit;
			return CurrentCollisionManager::Exists()
				&& CurrentCollisionManager::Get().RaycastObstacle(origin, direction, distance, hit, this);
		};
		air.hop = [this](const Vector3& tilt) { Hop(tilt); };
		air.onFinished = [this]() { ChangeState(ShouldChase() ? STATE::Chase : STATE::Idle); };
		air.playAnimeRun = [this]() { AnimePlay(CHARACTER_ANIME::RUN); };
		air.playAnimeIdle = [this]() { AnimePlay(CHARACTER_ANIME::IDLE); };
		air.playAnimeAir = [this]() { AnimePlay(CHARACTER_ANIME::JUMPING); };
		EnemyAirState::Params airParams;
		airParams.stopDistance = DUEL_AIR_STOP;
		AddState(STATE::Air, new EnemyAirState(airParams, *motion, air));
	}

	// 攻撃の準備(射撃型は弾を撃ち、近接型は弧月で斬る。どちらもSTATE::Attackを使う)
	if (combat.type == TYPE::Shooter)
	{
		SetupShootAttack(*motion);
	}
	else
	{
		// 弧月を持たせる(右手のボーンに追従する)。
		// 弧月に付いているコライダーはメッシュカット専用なので、攻撃の判定には使わない(On/Offも呼ばない)
		kogetsu = new Kogetsu(trans, combat.swordModel, [this](float cost) { PayTrion(cost); });
		AddChildActor(kogetsu);
		// 生成演出が終わるまでは出さない(演出なしならすぐ出す)
		kogetsu->SetIsActive(spawnParams.frames <= 0.0f);

		// 攻撃状態
		EnemyAttackState::Callbacks attack;
		attack.canStart = [this]() { return CanStartAttack(); };
		attack.getTargetDirection = [this]() { return targetPos != nullptr ? (*targetPos - trans.pos) : Vector3(0.0f, 0.0f, 0.0f); };
		attack.playAnimeAttack = [this]() { AnimePlay(CHARACTER_ANIME::SLASH_A1); };
		attack.getAnimeRatio = [this]() { return GetAnimeRatio(); };
		attack.isAnimeEnd = [this]() { return IsAnimeEnd(); };
		attack.hitboxOn = [this]() { AttackOn(); };
		attack.hitboxOff = [this]() { AttackOff(); };
		attack.onFinished = [this]()
		{
			attackCooldown = ATTACK_COOLDOWN_FRAMES;
			ChangeState(ShouldChase() ? STATE::Chase : STATE::Idle);
		};
		AddState(STATE::Attack, new EnemyAttackState(EnemyAttackState::Params(), *motion, attack));

		// 1対1用の敵は、弾も撃つ
		if (combat.type == TYPE::Duel) {
			SetupShootAttack(*motion);
			SetupHound(*motion);
			SetupSenku(*motion);
			SetupLunge(*motion);

			// 弾を防ぐシールド(板を出すたびに、自分のトリオンを使う)
			autoShield = new AutoShield(trans, [this](float cost) { PayTrion(cost); }, true);
			AddChildActor(autoShield);
		}
	}

	// 「待機」->「追跡」(追跡する理由ができたら)
	RegisterStateTransition(STATE::Idle, STATE::Chase);
	// 「追跡」->「待機」(追跡する理由がなくなったら)
	RegisterStateTransition(STATE::Chase, STATE::Idle);
	// 攻撃できる状況になったら攻撃へ(攻撃が終わったら、状態の中から次の状態へ移る)
	RegisterStateTransition(STATE::Idle, STATE::Attack);
	RegisterStateTransition(STATE::Chase, STATE::Attack);
	if (combat.type == TYPE::Duel)
	{
		// 目標が屋上や空中にいたら、跳んで追う(地上に戻ったら、状態の中から追跡へ移る)
		RegisterStateTransition(STATE::Chase, STATE::Air);
		RegisterStateTransition(STATE::Air, STATE::Attack);
		// 離れていたら弾を撃つ(撃ち終わったら、状態の中から追跡へ移る)
		RegisterStateTransition(STATE::Chase, STATE::Shoot);
		RegisterStateTransition(STATE::Air, STATE::Shoot);
		RegisterStateTransition(STATE::Chase, STATE::Hound);
		RegisterStateTransition(STATE::Air, STATE::Hound);
		RegisterStateTransition(STATE::Chase, STATE::SenkuSlash);
		RegisterStateTransition(STATE::Air, STATE::SenkuSlash);
		// 隙があれば飛び込み、近づいたら斬る
		RegisterStateTransition(STATE::Chase, STATE::Lunge);
		RegisterStateTransition(STATE::Air, STATE::Lunge);
		RegisterStateTransition(STATE::Lunge, STATE::Attack);
	}

#pragma endregion
}

void Enemy::SubInit(void)
{
	// 雑魚敵は、ボスより早く倒れる
	if (combat.type != TYPE::Duel)
	{
		trion->SetMax(BattleParameter::Get("MinionTrion"));
		trion->SetTrionCurrent(trion->GetTrionMax());
	}

	trans.pos = spawnPos;
	trans.scale = Vector3(SCALE);

	// 生成演出の準備(モデルの姿勢を反映してから取り込む)
	if (spawnParams.frames > 0.0f)
	{
		trans.Attach();
		spawnEffect = new PolyDecompose();

		// 出現演出の間は立っているだけなので、頂点を取り込み直さない(敵が多いと重いため)
		spawnEffect->SetFollowAnimation(false);
		if (!spawnEffect->Init(trans.model))
		{
			// 準備できなければ演出なしで出す
			spawnEffect->Release();
			delete spawnEffect;
			spawnEffect = nullptr;
			if (kogetsu != nullptr) { kogetsu->SetIsActive(true); }
		}
	}

	// 最初は待機状態から始める
	ChangeState(STATE::Idle);
}

void Enemy::SubUpdate(void)
{
	// 状態の更新(BaseUpdate)より先に、目標が見えているかを更新しておく
	UpdatePerception();
	UpdateAirChase();

	if (senkuCooldown > 0.0f) { senkuCooldown -= TimeScale::Get(); }
	if (lungeCooldown > 0.0f) { lungeCooldown -= TimeScale::Get(); }
	if (GetState() != static_cast<int>(STATE::SenkuSlash)) { senkuCharging = false; }

	UpdateTint();

	// 踏み終わったグラスホッパーを消す
	if (grasshopperFrames > 0.0f)
	{
		grasshopperFrames -= TimeScale::Get();
		if (grasshopperFrames <= 0.0f) { grasshopper->Hide(); }
	}

	if (attackCooldown > 0.0f) { attackCooldown -= TimeScale::Get(); }
	if (shootCooldown > 0.0f) { shootCooldown -= TimeScale::Get(); }

	// 弾を撃っている間は、弧月を腰に付ける
	if (kogetsu != nullptr) { kogetsu->SetSheathed(IsShooting() || airWeapon != nullptr); }

	UpdateAirShoot();
	UpdateShield();

	// 生成演出を進める。終わったら通常の描画に切り替えて、武器を出す
	if (spawnEffect != nullptr)
	{
		spawnFrame += TimeScale::Get();
		if (spawnFrame >= spawnParams.frames)
		{
			spawnEffect->Release();
			delete spawnEffect;
			spawnEffect = nullptr;
			if (kogetsu != nullptr) { kogetsu->SetIsActive(true); }
		}
	}
}

void Enemy::Update(void)
{
	if (!defeated)
	{
		CharacterBase::Update();
		return;
	}

	// 倒された後は、その姿勢のまま止まって白く光る
	if (grasshopper != nullptr) { grasshopper->Hide(); }
	if (senku != nullptr) { senku->Off(); }
	if (autoShield != nullptr && shieldOn) { shieldOn = false; autoShield->SetIsActive(false); }
	bailFrame += TimeScale::Get();
	BailOut::SetBodyGlow(trans.model, bailFrame / BailOut::CHARGE_FRAMES);
}

bool Enemy::IsBodyGone(void)const
{
	return bailFrame >= BailOut::CHARGE_FRAMES;
}

bool Enemy::IsChasing(void)const
{
	return GetState() == static_cast<int>(STATE::Chase) || GetState() == static_cast<int>(STATE::Air);
}

void Enemy::UpdatePerception(void)
{
	canSeeTarget = false;

	if (targetPos != nullptr)
	{
		const Vector3 eye = trans.pos + Vector3(0.0f, EYE_HEIGHT, 0.0f);
		const Vector3 aim = *targetPos + Vector3(0.0f, TARGET_AIM_HEIGHT, 0.0f);
		const Vector3 toTarget = aim - eye;

		// 1) 距離(追跡中は少し遠くまで見える)
		const bool chasing = IsChasing() || GetState() == static_cast<int>(STATE::Attack) || IsShooting();
		const float range = AlwaysTrack() ? ALWAYS_TRACK_SIGHT : SIGHT_RANGE * (chasing ? CHASE_SIGHT_RANGE_RATE : 1.0f);
		bool inSight = toTarget.LengthSq() <= range * range;

		// 2) 視野角(追跡中は全方位)
		if (inSight && !chasing)
		{
			Vector3 forward = trans.rotation.Rotate(Vector3(0.0f, 0.0f, 1.0f));
			forward.y = 0.0f;
			Vector3 toXZ(toTarget.x, 0.0f, toTarget.z);

			if (forward.LengthSq() > 1.0e-6f && toXZ.LengthSq() > 1.0e-6f)
			{
				const float cosAngle = forward.Normalized().Dot(toXZ.Normalized());
				inSight = cosAngle >= std::cos(SIGHT_HALF_ANGLE_DEG * (DX_PI_F / 180.0f));
			}
		}

		// 3) 遮蔽(ビルなどの陰に入っていないか)
		// (屋上や空中の目標もあるので、グリッドではなく、実際の形にレイを飛ばして調べる)
		if (inSight)
		{
			const float length = toTarget.Length();
			RaycastHit hit;
			canSeeTarget = length < 1.0f || !CurrentCollisionManager::Exists()
				|| !CurrentCollisionManager::Get().RaycastObstacle(eye, toTarget / length, length, hit, this);
		}
	}

	if (canSeeTarget)
	{
		lastKnownPos = *targetPos;
		hasLastKnownPos = true;
		lostFrames = 0.0f;
	}
	else
	{
		lostFrames += TimeScale::Get();
	}
}

bool Enemy::ShouldChase(void)const
{
	// 生成演出中は動かない
	if (IsSpawning()) { return false; }

	if (AlwaysTrack()) { return targetPos != nullptr; }

	if (canSeeTarget) { return true; }

	// 見失っても、最後に見た位置を一定時間は探す
	return hasLastKnownPos && lostFrames < LOSE_SIGHT_FRAMES;
}

bool Enemy::CanStartAttack(void)const
{
	if (IsSpawning() || defeated || attackCooldown > 0.0f || !canSeeTarget || targetPos == nullptr) { return false; }

	const float dx = targetPos->x - trans.pos.x;
	const float dz = targetPos->z - trans.pos.z;
	if (dx * dx + dz * dz > ATTACK_RANGE * ATTACK_RANGE) { return false; }

	return std::abs(targetPos->y - trans.pos.y) <= ATTACK_HEIGHT_TOLERANCE;
}

void Enemy::SetupShootAttack(GroundMotionController& motion)
{
	// 撃つ武器はプレイヤーと同じ ShooterManager(弾・分割・煙もプレイヤーと共通)。
	// 弾はこの敵が持つので、プレイヤーの弾とは混ざらない
	shooter = new ShooterManager(
		trans,
		ShooterConfig::MakeEnemyAsteroid(BULLET_SPEED, BattleParameter::Get("AsteroidDamage")),
		[this]() { if (shooter != nullptr && airWeapon == nullptr) { AnimePlay(shooter->GetIdleAnimeID()); } },
		[this](float cost) { PayTrion(cost); });
	// 弾は敵ごとに作ると出現が重くなるので、あらかじめ作った弾を借りる(渡されていなければ自分で作る)
	if (!combat.bullets.empty())
	{
		ShooterManager::BulletSource source;
		source.bullets = combat.bullets;
		source.onRelease = combat.releaseBullets;
		shooter->SetBulletSource(source);
	}

	AddChildActor(shooter);

	// ボタンとカメラの代わりに、目標へ向けて撃つ(進める操作は、下の射撃状態が行う)
	ShooterManager::Control control;
	control.getAimDir = [this]() { return GetShootDirection(); };
	shooter->SetControl(control);
	shooter->SetIsActive(true);

	EnemyShootState::Params params;
	params.cubeFrames = SHOOT_CUBE_FRAMES;
	params.splitFrames = SHOOT_SPLIT_FRAMES;
	params.recoveryFrames = SHOOT_RECOVERY_FRAMES;
	params.intervalFrames = SHOOT_INTERVAL_FRAMES;

	EnemyShootState::Callbacks shoot;
	shoot.canStart = [this]() { return attackCooldown <= 0.0f && IsTargetShootable(SHOOT_RANGE); };
	shoot.canContinue = [this]() { return IsTargetShootable(SHOOT_KEEP_RANGE); };
	shoot.getTargetDirection = [this]() { return targetPos != nullptr ? (*targetPos - trans.pos) : Vector3(0.0f, 0.0f, 0.0f); };
	shoot.advance = [this]() { shooter->Advance(); };
	shoot.reset = [this]() { shooter->Reset(); };
	shoot.getStep = [this]() { return shooter->GetShooterState(); };
	shoot.onFinished = [this]()
	{
		// すぐに撃ち直さないように、少し間を空ける
		attackCooldown = SHOOT_RECOVERY_FRAMES;
		ChangeState(ShouldChase() ? STATE::Chase : STATE::Idle);
	};

	if (combat.type != TYPE::Duel)
	{
		AddState(STATE::Attack, new EnemyShootState(params, motion, shoot));
		return;
	}

	// 1対1用の敵は、1回撃つごとに追跡へ戻る
	shoot.canStart = [this]() { return CanStandAndShoot() && CanStartShoot(); };
	shoot.canContinue = [this]() { return canSeeTarget && shooter->GetShooterState() != SHOOTER_STATE::Fire; };
	shoot.onFinished = [this]() { FinishShoot(); };
	AddState(STATE::Shoot, new EnemyShootState(params, motion, shoot));
}

void Enemy::SetupHound(GroundMotionController& motion)
{
	// 弾の設定は、借りた弾が持っている(武器側では使わない)
	hound = new ShooterManager(
		trans,
		ShooterConfig::MakeEnemyHound([]() -> std::optional<Vector3> { return std::nullopt; }),
		[this]() { if (hound != nullptr && airWeapon == nullptr) { AnimePlay(hound->GetIdleAnimeID()); } },
		[this](float cost) { PayTrion(cost); });

	ShooterManager::BulletSource source;
	source.bullets = combat.houndBullets;
	source.onRelease = combat.releaseHound;
	hound->SetBulletSource(source);

	// プレイヤーと同じく、左手に出す
	hound->SetHand(WeaponBase::HAND::Left);
	AddChildActor(hound);

	// 撃つ向きは、弾が目標を見て決める
	hound->SetControl(ShooterManager::Control());
	hound->SetIsActive(true);

	EnemyShootState::Params params;
	params.cubeFrames = SHOOT_CUBE_FRAMES;
	params.splitFrames = SHOOT_SPLIT_FRAMES;
	params.recoveryFrames = SHOOT_RECOVERY_FRAMES;
	params.intervalFrames = SHOOT_INTERVAL_FRAMES;

	EnemyShootState::Callbacks shoot;
	shoot.canStart = [this]() { return CanStandAndShoot() && CanStartHound(); };
	shoot.canContinue = [this]() { return hound->GetShooterState() != SHOOTER_STATE::Fire; };
	shoot.getTargetDirection = [this]() { return targetPos != nullptr ? (*targetPos - trans.pos) : Vector3(0.0f, 0.0f, 0.0f); };
	shoot.advance = [this]() { hound->Advance(); };
	shoot.reset = [this]() { hound->Reset(); };
	shoot.getStep = [this]() { return hound->GetShooterState(); };
	shoot.onFinished = [this]() { FinishShoot(); };
	AddState(STATE::Hound, new EnemyShootState(params, motion, shoot));
}

void Enemy::SetupLunge(GroundMotionController& motion)
{
	EnemyLungeState::Callbacks lunge;
	lunge.canStart = [this]() { return CanStartLunge(); };
	lunge.launch = [this]() { LaunchLunge(); };
	lunge.getTargetDirection = [this]() { return targetPos != nullptr ? (*targetPos - trans.pos) : Vector3(0.0f, 0.0f, 0.0f); };
	lunge.onFinished = [this]() { ChangeState(ShouldChase() ? STATE::Chase : STATE::Idle); };
	lunge.playAnimeAir = [this]() { AnimePlay(CHARACTER_ANIME::JUMPING); };
	AddState(STATE::Lunge, new EnemyLungeState(motion, lunge));
}

bool Enemy::CanStartLunge(void)const
{
	if (!combat.isTargetVulnerable || lungeCooldown > 0.0f || attackCooldown > 0.0f || IsSpawning() || defeated) { return false; }
	if (targetPos == nullptr || !canSeeTarget || !CanStandAndShoot()) { return false; }
	if (std::abs(targetPos->y - trans.pos.y) > LUNGE_HEIGHT) { return false; }

	const float dx = targetPos->x - trans.pos.x;
	const float dz = targetPos->z - trans.pos.z;
	const float distanceSq = dx * dx + dz * dz;
	if (distanceSq < LUNGE_MIN * LUNGE_MIN || distanceSq > LUNGE_MAX * LUNGE_MAX) { return false; }

	// 斬っている・構えている・弾を出している隙を狙う
	return combat.isTargetVulnerable();
}

void Enemy::LaunchLunge(void)
{
	lungeCooldown = LUNGE_COOLDOWN;
	if (targetPos == nullptr) { return; }

	Vector3 flat(targetPos->x - trans.pos.x, 0.0f, targetPos->z - trans.pos.z);
	const float distance = flat.Length();
	if (distance < 1.0f) { return; }

	// 目標の手前に着く角度で、低く速く跳ぶ(放物線の飛ぶ距離 = 速さ^2 * sin(2θ) / 重力)
	const float reach = (std::max)(0.0f, distance - LUNGE_SHORT);
	const float sin2 = (std::min)(1.0f, reach * LUNGE_GRAVITY / (LUNGE_SPEED * LUNGE_SPEED));
	const float elevation = 0.5f * std::asin(sin2);
	const float tiltDeg = 90.0f - elevation * 180.0f / DX_PI_F;

	grasshopper->PlaceToward(flat / distance, tiltDeg);
	grasshopperFrames = GRASSHOPPER_FRAMES;
	Launch(grasshopper->GetLaunchVelocity());
}

void Enemy::SetupSenku(GroundMotionController& motion)
{
	senku = new Senku(trans, [this](float cost) { PayTrion(cost); }, COLLIDER_TAG::EnemySenku);
	AddChildActor(senku);

	// 手元に付いて回らせておく(当たり判定は、飛ばすまで出ない)
	senku->SetIsActive(true);
	senku->SetLifeFrames(SENKU_LIFE_FRAMES);

	// 弧月を大きく振って、途中で飛ばす
	EnemyAttackState::Params params;
	params.activeStartRatio = SENKU_FIRE_RATIO;
	params.activeEndRatio = SENKU_FIRE_RATIO;

	EnemyAttackState::Callbacks attack;
	attack.canStart = [this]() { return CanStartSenku(); };
	attack.getTargetDirection = [this]() { return targetPos != nullptr ? (*targetPos - trans.pos) : Vector3(0.0f, 0.0f, 0.0f); };
	attack.playAnimeAttack = [this]() { senkuCharging = true; AnimePlay(CHARACTER_ANIME::SLASH_A3); };
	attack.getAnimeRatio = [this]() { return GetAnimeRatio(); };
	attack.isAnimeEnd = [this]() { return IsAnimeEnd(); };
	attack.hitboxOn = [this]() { FireSenku(); };
	attack.onFinished = [this]()
	{
		senkuCooldown = static_cast<float>(SENKU_COOLDOWN_MIN + GetRand(SENKU_COOLDOWN_RANGE));
		ChangeState(ShouldChase() ? STATE::Chase : STATE::Idle);
	};
	AddState(STATE::SenkuSlash, new EnemyAttackState(params, motion, attack));
}

bool Enemy::CanStartSenku(void)const
{
	if (senkuCooldown > 0.0f || IsSpawning() || defeated || targetPos == nullptr || !CanStandAndShoot()) { return false; }

	const float distanceSq = (*targetPos - trans.pos).LengthSq();
	if (distanceSq < SENKU_MIN * SENKU_MIN || distanceSq > SENKU_MAX * SENKU_MAX) { return false; }

	// ビルの陰に隠れたら、ビルごと斬る
	if (!canSeeTarget) { return lostFrames >= SENKU_HIDDEN_FRAMES; }

	// 見えていれば、近い時か、ビルの間に入った時に撃つ
	return distanceSq <= SENKU_OPEN_MAX * SENKU_OPEN_MAX || IsTargetBetweenBuildings();
}

bool Enemy::IsTargetBetweenBuildings(void)const
{
	if (!CurrentCollisionManager::Exists()) { return false; }

	const Vector3 origin = *targetPos + Vector3(0.0f, TARGET_AIM_HEIGHT, 0.0f);

	// その向きの近くにビルがあるか
	const auto hitsBuilding = [&](const Vector3& dir)
	{
		RaycastHit hit;
		return CurrentCollisionManager::Get().RaycastObstacle(origin, dir, BETWEEN_DISTANCE, hit, this)
			&& hit.collider->GetTag() == COLLIDER_TAG::Mannequin;
	};

	// 向かい合う2方向の、両方にビルがあれば挟まれている(45度ずつ、4組を調べる)
	for (int i = 0; i < 4; ++i)
	{
		const float angle = DX_PI_F * 0.25f * i;
		const Vector3 dir(std::cos(angle), 0.0f, std::sin(angle));
		if (hitsBuilding(dir) && hitsBuilding(dir * -1.0f)) { return true; }
	}

	return false;
}


void Enemy::FireSenku(void)
{
	senkuCharging = false;
	if (targetPos == nullptr) { return; }

	Vector3 dir = *targetPos + Vector3(0.0f, TARGET_AIM_HEIGHT, 0.0f) - senku->GetTrans().pos;
	if (dir.LengthSq() < 1.0e-6f) { return; }
	dir = dir.Normalized();

	// 目標の方を向く回転
	const float yaw = std::atan2(dir.x, dir.z);
	const float pitch = -std::asin((std::max)(-1.0f, (std::min)(1.0f, dir.y)));

	// 刃の角度は、横・斜め・縦からランダムに選ぶ
	static constexpr float ANGLES[] = { 0.0f, 45.0f, -45.0f, 90.0f };
	const float angle = Deg2Rad(ANGLES[GetRand(static_cast<int>(std::size(ANGLES)) - 1)]);

	senku->Fire(Quaternion::FromRotationY(yaw) * Quaternion::FromRotationX(pitch), angle);
}

void Enemy::UpdateTint(void)
{
	if (hitFlashFrames > 0.0f) { hitFlashFrames -= TimeScale::Get(); }

	// 攻撃を受けたら赤く、旋空を構えている間は黄色く光る
	const TINT next = hitFlashFrames > 0.0f ? TINT::Hit : (senkuCharging ? TINT::Charge : TINT::Normal);
	if (next == tint) { return; }

	tint = next;
	COLOR_F color = GetColorF(1.0f, 1.0f, 1.0f, 1.0f);
	if (tint == TINT::Hit) { color = GetColorF(1.0f, 0.25f, 0.2f, 1.0f); }
	else if (tint == TINT::Charge) { color = GetColorF(1.0f, 0.85f, 0.2f, 1.0f); }
	else if (combat.type == TYPE::Shooter) { color = GetColorF(0.45f, 0.65f, 1.0f, 1.0f); }
	MV1SetDifColorScale(trans.model, color);
}

void Enemy::FinishShoot(void)
{
	DecideNextShoot();
	ChangeState(ShouldChase() ? STATE::Chase : STATE::Idle);
}

void Enemy::DecideNextShoot(void)
{
	// すぐには次を撃たない。次にどちらを撃つかは、その都度ランダムに決める
	shootCooldown = static_cast<float>(DUEL_SHOOT_COOLDOWN_MIN + GetRand(DUEL_SHOOT_COOLDOWN_RANGE));
	nextIsHound = GetRand(1) == 0;
}

bool Enemy::CanStandAndShoot(void)const
{
	return airWeapon == nullptr && !shielding && (IsGroundedLoose() || GetGroundFlag());
}

void Enemy::UpdateShield(void)
{
	if (autoShield == nullptr) { return; }

	if (shieldCooldown > 0.0f) { shieldCooldown -= TimeScale::Get(); }

	// 板が消えたら、しばらく使えない
	const bool wasShielding = shielding;
	shielding = shieldOn && autoShield->IsShielding();
	if (wasShielding && !shielding) { shieldCooldown = SHIELD_COOLDOWN; }

	// 斬っている間や撃っている間は、両手がふさがっているので防げない
	const bool busy = IsSpawning() || IsShooting() || airWeapon != nullptr || GetState() == static_cast<int>(STATE::Attack)
		|| GetState() == static_cast<int>(STATE::SenkuSlash) || GetState() == static_cast<int>(STATE::Lunge);
	const bool use = !busy && shieldCooldown <= 0.0f && GetTrionRatio() > SHIELD_TRION_MIN;
	if (use == shieldOn) { return; }

	shieldOn = use;
	autoShield->SetIsActive(use);

	// 途中でやめた時も、しばらく使えない
	if (!use && shielding)
	{
		shielding = false;
		shieldCooldown = SHIELD_COOLDOWN;
	}
}

void Enemy::PayTrion(float cost)
{
	if (GetTrionRatio() > COST_TRION_MIN) { DecreaseTrion(cost); }
}

void Enemy::UpdateAirShoot(void)
{
	if (combat.type != TYPE::Duel) { return; }

	const bool inAirState = GetState() == static_cast<int>(STATE::Air);

	// まだ撃っていなければ、空中にいる時に撃ち始める
	if (airWeapon == nullptr)
	{
		if (!inAirState || shielding || IsGroundedLoose() || GetGroundFlag()) { return; }

		ShooterManager* weapon = CanStartHound() ? hound : (CanStartShoot() ? shooter : nullptr);
		if (weapon == nullptr) { return; }

		// 先に覚えておく(弾を出す時の、地上用のアニメーションを再生しないように)
		airWeapon = weapon;
		airWeapon->Reset();
		airWeapon->Advance();
		airShootTimer = 0.0f;
		return;
	}

	// 斬り始めたら中断する(着地しても、走りながら撃ち終える)
	if (!inAirState && GetState() != static_cast<int>(STATE::Chase))
	{
		airWeapon->Reset();
		airWeapon = nullptr;
		return;
	}

	airShootTimer += TimeScale::Get();

	const SHOOTER_STATE step = airWeapon->GetShooterState();
	if (airShootTimer < (step == SHOOTER_STATE::Cube ? SHOOT_CUBE_FRAMES : SHOOT_SPLIT_FRAMES)) { return; }

	airWeapon->Advance();
	airShootTimer = 0.0f;

	// 撃ったら終わり
	if (airWeapon->GetShooterState() == SHOOTER_STATE::Fire)
	{
		airWeapon = nullptr;
		DecideNextShoot();
	}
}

bool Enemy::IsShooting(void)const
{
	return GetState() == static_cast<int>(STATE::Shoot) || GetState() == static_cast<int>(STATE::Hound);
}

bool Enemy::CanStartHound(void)const
{
	if (shootCooldown > 0.0f || IsSpawning() || defeated || targetPos == nullptr) { return false; }

	// 隠れている目標には、追尾で回り込ませる
	const bool hidden = !canSeeTarget && lostFrames >= HOUND_HIDDEN_FRAMES;
	if (!hidden && !(canSeeTarget && nextIsHound)) { return false; }

	const float distanceSq = (*targetPos - trans.pos).LengthSq();
	const float maxDistance = hidden ? HOUND_HIDDEN_MAX : DUEL_SHOOT_MAX;
	return distanceSq >= DUEL_SHOOT_MIN * DUEL_SHOOT_MIN && distanceSq <= maxDistance * maxDistance;
}

bool Enemy::CanStartShoot(void)const
{
	if (shootCooldown > 0.0f || nextIsHound || !IsTargetShootable(DUEL_SHOOT_MAX)) { return false; }

	// 近ければ斬りに行く
	return !IsTargetShootable(DUEL_SHOOT_MIN);
}

bool Enemy::IsTargetShootable(float range)const
{
	if (IsSpawning() || defeated || !canSeeTarget || targetPos == nullptr) { return false; }

	return (*targetPos - trans.pos).LengthSq() <= range * range;
}

std::optional<Vector3> Enemy::GetShootDirection(void)const
{
	if (targetPos == nullptr || shooter == nullptr) { return std::nullopt; }

	// 撃った瞬間の目標の位置へ、まっすぐ飛ばす(避けられるように)
	const Vector3 toTarget = *targetPos + Vector3(0.0f, TARGET_AIM_HEIGHT, 0.0f) - shooter->GetBulletCenterPos();
	if (toTarget.LengthSq() < 1.0e-6f) { return std::nullopt; }

	return toTarget.Normalized();
}

void Enemy::CollectBullets(std::vector<Asteroid*>& out)const
{
	for (const ShooterManager* weapon : { shooter, hound })
	{
		if (weapon == nullptr) { continue; }

		const std::vector<Asteroid*>& bullets = weapon->GetBullets();
		out.insert(out.end(), bullets.begin(), bullets.end());
	}
}

Vector3 Enemy::GetChaseGoal(void)const
{
	if ((AlwaysTrack() || canSeeTarget) && targetPos != nullptr) { return *targetPos; }
	return lastKnownPos;
}

void Enemy::UpdateAirChase(void)
{
	// 跳んで追うのはボスだけ
	if (targetPos == nullptr || combat.type != TYPE::Duel) { needAirChase = false; return; }

	const float timeScale = TimeScale::Get();

	UpdateGoalHeight();

	// 目標がずっと高い所にいるか(グラスホッパーで飛び続けているなど)
	highFrames = (targetPos->y - trans.pos.y > HIGH_TARGET) ? highFrames + timeScale : 0.0f;

	airCheckTimer -= timeScale;
	if (airCheckTimer > 0.0f) { return; }
	airCheckTimer = AIR_CHECK_INTERVAL;

	needAirChase = highFrames >= HIGH_TARGET_FRAMES || !IsOverStreet(trans.pos) || !targetOnStreet;
}

void Enemy::UpdateGoalHeight(void)
{
	const float timeScale = TimeScale::Get();
	if (timeScale <= 0.0f || !CurrentCollisionManager::Exists()) { return; }

	if (!goalHeightValid)
	{
		goalHeight = targetPos->y;
		goalHeightValid = true;
	}

	// 目標が足場の上にいるか
	RaycastHit hit;
	const bool standing = CurrentCollisionManager::Get().RaycastObstacle(
		*targetPos + Vector3(0.0f, 50.0f, 0.0f), Vector3(0.0f, -1.0f, 0.0f), 50.0f + TARGET_AIR_HEIGHT, hit, this);
	targetAirFrames = standing ? 0.0f : targetAirFrames + timeScale;

	// 跳んでいる間は、最後に立っていた足場の高さのまま考える
	const bool flying = targetAirFrames >= TARGET_FLY_FRAMES;
	if (!standing && !flying) { return; }

	const float height = standing ? hit.point.y : targetPos->y;

	// 大きく変わった時は、少し遅れて気づく
	if (std::abs(height - goalHeight) > REACT_HEIGHT)
	{
		if (reactFrames <= 0.0f) { reactFrames = static_cast<float>(REACT_FRAMES_MIN + GetRand(REACT_FRAMES_RANGE)); }

		reactFrames -= timeScale;
		if (reactFrames > 0.0f) { return; }
	}

	reactFrames = 0.0f;
	goalHeight = height;
	targetOnStreet = IsOverStreet(*targetPos);
}

bool Enemy::IsOverStreet(const Vector3& pos)const
{
	if (nav.grid == nullptr || !CurrentCollisionManager::Exists()) { return true; }

	const Vector2I cell = nav.grid->WorldToCell(pos);
	if (!nav.grid->InBounds(cell)) { return true; }

	// 真下の床の高さが、グリッドの床と同じなら地上
	RaycastHit hit;
	if (!CurrentCollisionManager::Get().RaycastObstacle(pos + Vector3(0.0f, 50.0f, 0.0f), Vector3(0.0f, -1.0f, 0.0f), 50000.0f, hit, this)) { return true; }

	return std::abs(hit.point.y - nav.grid->GetFloorY(cell)) < STREET_HEIGHT;
}

void Enemy::Hop(const Vector3& tilt)
{
	grasshopper->Place(tilt);
	grasshopperFrames = GRASSHOPPER_FRAMES;

	Launch(grasshopper->GetLaunchVelocity());
}

Vector3 Enemy::ComputeSeparation(void)const
{
	Vector3 push(0.0f, 0.0f, 0.0f);
	if (peers == nullptr) { return push; }

	for (const Enemy* other : *peers)
	{
		if (other == this || other->IsDefeated()) { continue; }

		// 水平方向だけで見る
		const float dx = trans.pos.x - other->trans.pos.x;
		const float dz = trans.pos.z - other->trans.pos.z;
		const float dist = std::sqrt(dx * dx + dz * dz);
		if (dist >= SEPARATION_RADIUS) { continue; }

		// 近いほど強く、相手から遠ざかる向きへ
		const float strength = (SEPARATION_RADIUS - dist) / SEPARATION_RADIUS;
		if (dist > 1.0e-3f)
		{
			push.x += dx / dist * strength;
			push.z += dz / dist * strength;
		}
		else
		{
			// 完全に重なっている時は、向きが決まらないので適当な方向へ
			push.x += strength;
		}
	}

	// 長さは最大1にする
	const float length = push.Length();
	if (length > 1.0f) { push = push / length; }
	return push;
}

void Enemy::DrawDebug(void)const
{
	const Vector3 base = trans.pos;

	// 状態(待機=灰色、追跡=赤)を頭上の球で表す
	const unsigned int stateColor = GetState() == static_cast<int>(STATE::Attack) ? 0xffff30 : (IsChasing() ? 0xff3030 : 0x909090);
	DrawSphere3D((base + Vector3(0.0f, 280.0f, 0.0f)).ToVECTOR(), 18.0f, 8, stateColor, stateColor, TRUE);

	// 向いている方向の線(目標が見えていれば緑)
	Vector3 forward = trans.rotation.Rotate(Vector3(0.0f, 0.0f, 1.0f));
	forward.y = 0.0f;
	if (forward.LengthSq() > 1.0e-6f)
	{
		const Vector3 eye = base + Vector3(0.0f, EYE_HEIGHT, 0.0f);
		DrawLine3D(eye.ToVECTOR(), (eye + forward.Normalized() * 300.0f).ToVECTOR(), canSeeTarget ? 0x30ff30 : 0xffffff);
	}

	// 最後に見た位置
	if (hasLastKnownPos && !canSeeTarget && ShouldChase())
	{
		DrawSphere3D((lastKnownPos + Vector3(0.0f, 20.0f, 0.0f)).ToVECTOR(), 25.0f, 8, 0xffa000, 0xffa000, TRUE);
	}

	// 現在の経路(次に向かう点から先をシアンで)
	if (chaseState != nullptr)
	{
		const std::vector<PathPoint>& path = chaseState->GetPath();
		Vector3 prev = base;
		for (size_t i = chaseState->GetPathIndex(); i < path.size(); ++i)
		{
			DrawLine3D((prev + Vector3(0.0f, 25.0f, 0.0f)).ToVECTOR(), (path[i].pos + Vector3(0.0f, 25.0f, 0.0f)).ToVECTOR(), 0x00ffff);
			prev = path[i].pos;
		}
	}
}

void Enemy::OnCollision(COLLIDER_TAG ownTag, const ColliderBase& other, const CollisionResult& result)
{
	// 敵自身の攻撃判定が当たった分は、受けた側(プレイヤー)が Jazz::OnCollision で処理する
	if (ownTag == COLLIDER_TAG::EnemyAttack) { return; }

	// 倒れたあとも当たり判定は毎フレーム呼ばれるので、何もしない
	if (defeated) { return; }

	float damage = 0.0f;

	switch (other.GetTag())
	{
	// 弧月(1振りで当たるのは1回だけ)
	case COLLIDER_TAG::PlayerAttack:
	{
		CharacterBase* attacker = dynamic_cast<CharacterBase*>(other.GetActor());
		if (attacker == nullptr || !attacker->ConsumeAttackHit(damage)) { return; }

		ReceiveAttack(damage, attacker->GetTrans().pos);
		break;
	}

	// 旋空(1振りで当たるのは1回だけ)
	case COLLIDER_TAG::Senku:
	{
		const Senku* senku = dynamic_cast<const Senku*>(other.GetActor());
		if (senku == nullptr || !senku->IsFlying() || senku->GetCutId() == lastSenkuId) { return; }

		lastSenkuId = senku->GetCutId();
		ReceiveAttack(BattleParameter::Get("SenkuDamage"), (targetPos != nullptr) ? *targetPos : senku->GetTrans().pos);
		break;
	}

	// 弾(一度にたくさん当たるので、吹き飛ばない)
	case COLLIDER_TAG::Asteroid:
	{
		Asteroid* bullet = dynamic_cast<Asteroid*>(other.GetActor());
		Vector3 dir;
		if (bullet == nullptr || !bullet->ConsumeHit(damage, dir)) { return; }

		DecreaseTrion(damage);
		break;
	}

	default: return;
	}

	// 倒れた時の演出は、OnDeathで出す
	if (defeated) { return; }

	hitFlashFrames = HIT_FLASH_FRAMES;

	if (other.GetTag() == COLLIDER_TAG::Asteroid) { CurrentCamera::Get().Shake(6.0f, 4); }
	else
	{
		TimeScale::GetIns().HitStop(4);
		CurrentCamera::Get().Shake(25.0f, 10);
	}
}

void Enemy::OnDeath(void)
{
	TimeScale::GetIns().HitStop(8);
	CurrentCamera::Get().Shake(80.0f, 10);

	MV1SetDifColorScale(trans.model, GetColorF(1.0f, 1.0f, 1.0f, 1.0f));
	Defeat();
}

void Enemy::Draw(void)
{
	// 通常は、そのままモデルを描く
	if (spawnEffect == nullptr)
	{
		CharacterBase::Draw();
		return;
	}

	if (!GetIsDraw()) { return; }

	// 生成演出中は、三角形の破片が足元から組み上がる(進行度は1→0)
	trans.Attach();
	spawnEffect->Update();

	spawnEffect->Draw(1.0f - spawnFrame / spawnParams.frames, spawnParams);
}

void Enemy::SubRelease(void)
{
	if (spawnEffect != nullptr)
	{
		spawnEffect->Release();
		delete spawnEffect;
		spawnEffect = nullptr;
	}
}