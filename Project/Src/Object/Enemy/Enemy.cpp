#include "Enemy.h"

#include <chrono>
#include <cmath>

#include "../../pch.h"

#include "../../Utility/Utility.h"

#include "../../Manager/TimeScale/TimeScale.h"

#include "../Common/Collider/CapsuleCollider.h"
#include "../Common/PhysicsBody/PhysicsBody.h"
#include "../Common/MotionController/GroundMotionController.h"
#include "../Common/AnimationController/AnimationController.h"

#include "Navigation/NavGrid.h"
#include "Navigation/NavManager.h"
#include "State/EnemyIdleState.h"
#include "State/EnemyChaseState.h"
#include "State/EnemyAttackState.h"
#include "State/EnemyShootState.h"

#include "../Weapon/Asteroid/Asteroid.h"
#include "../Weapon/Manager/ShooterManager.h"

#include "../Weapon/Kogetsu/Kogetsu.h"
#include "../Common/Effect/PolyDecompose/PolyDecompose.h"
#include "../Common/Effect/BailOut/BailOut.h"
#include "../../Manager/Camera/CurrentCamera.h"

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
	if (combat.type == TYPE::Melee)
	{
		CreateAttackCollider(COLLIDER_TAG::EnemyAttack, COLLIDER_TAG::Player, ATTACK_RADIUS, ATTACK_OFFSET, ATTACK_DAMAGE);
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
	chaseState = new EnemyChaseState(
		EnemyChaseState::Params(),
		*motion,
		*nav.manager,
		[this]() { return trans.pos; },
		[this]() { return GetChaseGoal(); },
		[this]() { return ShouldChase(); },
		[this]() { return ComputeSeparation(); },
		[this]() { AnimePlay(CHARACTER_ANIME::WALK); }
	);
	AddState(STATE::Chase, chaseState);

	// 攻撃の準備(射撃型は弾を撃ち、近接型は弧月で斬る。どちらもSTATE::Attackを使う)
	if (combat.type == TYPE::Shooter)
	{
		SetupShootAttack(*motion);
	}
	else
	{
		// 弧月を持たせる(右手のボーンに追従する)。
		// 弧月に付いているコライダーはメッシュカット専用なので、攻撃の判定には使わない(On/Offも呼ばない)
		kogetsu = new Kogetsu(trans, combat.swordModel);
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
	}

	// 「待機」->「追跡」(追跡する理由ができたら)
	RegisterStateTransition(STATE::Idle, STATE::Chase);
	// 「追跡」->「待機」(追跡する理由がなくなったら)
	RegisterStateTransition(STATE::Chase, STATE::Idle);
	// 攻撃できる状況になったら攻撃へ(攻撃が終わったら、状態の中から次の状態へ移る)
	RegisterStateTransition(STATE::Idle, STATE::Attack);
	RegisterStateTransition(STATE::Chase, STATE::Attack);

#pragma endregion
}

void Enemy::SubInit(void)
{
	trans.pos = spawnPos;
	trans.scale = Vector3(SCALE);

	// 生成演出の準備(モデルの姿勢を反映してから取り込む)
	if (spawnParams.frames > 0.0f)
	{
		trans.Attach();
		spawnEffect = new PolyDecompose();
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

	if (attackCooldown > 0.0f) { attackCooldown -= TimeScale::Get(); }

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
	bailFrame += TimeScale::Get();
	BailOut::SetBodyGlow(trans.model, bailFrame / BailOut::CHARGE_FRAMES);
}

bool Enemy::IsBodyGone(void)const
{
	return bailFrame >= BailOut::CHARGE_FRAMES;
}

bool Enemy::IsChasing(void)const
{
	return GetState() == static_cast<int>(STATE::Chase);
}

void Enemy::UpdatePerception(void)
{
	canSeeTarget = false;

	if (targetPos != nullptr && nav.grid != nullptr)
	{
		const Vector3 eye = trans.pos + Vector3(0.0f, EYE_HEIGHT, 0.0f);
		const Vector3 aim = *targetPos + Vector3(0.0f, TARGET_AIM_HEIGHT, 0.0f);
		const Vector3 toTarget = aim - eye;

		// 1) 距離(追跡中は少し遠くまで見える)
		const bool chasing = IsChasing() || GetState() == static_cast<int>(STATE::Attack);
		const float range = SIGHT_RANGE * (chasing ? CHASE_SIGHT_RANGE_RATE : 1.0f);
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
		canSeeTarget = inSight && nav.grid->HasLineOfSight(eye, aim);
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
		ShooterConfig::MakeEnemyAsteroid(BULLET_SPEED, BULLET_DAMAGE),
		[this]() { if (shooter != nullptr) { AnimePlay(shooter->GetIdleAnimeID()); } });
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

	AddState(STATE::Attack, new EnemyShootState(params, motion, shoot));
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
	if (shooter == nullptr) { return; }

	const std::vector<Asteroid*>& bullets = shooter->GetBullets();
	out.insert(out.end(), bullets.begin(), bullets.end());
}

Vector3 Enemy::GetChaseGoal(void)const
{
	if (canSeeTarget && targetPos != nullptr) { return *targetPos; }
	return lastKnownPos;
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

	if (other.GetTag() != COLLIDER_TAG::Asteroid && other.GetTag() != COLLIDER_TAG::PlayerAttack 
		&& other.GetTag() != COLLIDER_TAG::Senku) { return; }

	// 倒れたあとも当たり判定は毎フレーム呼ばれるので、演出は最初の1回だけにする
	// (繰り返すとヒットストップが積み重なって、止まったまま戻らなくなる)
	if (defeated) { return; }

	TimeScale::GetIns().HitStop(8);
	CurrentCamera::Get().Shake(80.0f, 10);
	Kill();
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