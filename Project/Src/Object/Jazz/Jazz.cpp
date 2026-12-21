#include "Jazz.h"

#include "../Common/CharacterBase/Trion.h"

#include "../../pch.h"

#include <algorithm>
#include <iostream>

#include "../../Utility/Utility.h"

#include "../../Application/Application.h"

#include "../../Manager/Input/InputManager.h"

#include "../../Manager/Camera/CurrentCamera.h"

#include "../Common/Collider/SphereCollider.h"
#include "../Common/Collider/CapsuleCollider.h"

#include "../Common/PhysicsBody/PhysicsBody.h"

#include "../Common/MotionController/GroundMotionController.h"

#include "../Common/AnimationController/AnimationController.h"

#include "../TriggerUI/TriggerUI.h"
#include "../TriggerUI/TrionGauge.h"

#include "../Weapon/WeaponBase.h"
#include "../Weapon/Kogetsu/Kogetsu.h"
#include "../../Scene/SceneManager.h"
#include "../Weapon/Asteroid/Asteroid.h"
#include "../Weapon/Manager/ShooterManager.h"
#include "../Weapon/Shield/Shield.h"
#include "../Weapon/Grasshopper/Grasshopper.h"
#include "../Weapon/Senku/Senku.h"
#include "../Common/DataLoad/BattleParameter.h"
#include "../Weapon/Shield/AutoShield.h"

#include "../Common/Effect/PolyDecompose/PolyDecompose.h"
#include "../Common/Effect/BailOut/BailOut.h"

#include "../../Manager/TimeScale/TimeScale.h"

#include "State/PlayerIdleState.h"
#include "State/PlayerJumpState.h"
#include "State/PlayerGrasshopperJumpState.h"
#include "State/PlayerMoveState.h"
#include "State/PlayerKogetsuState.h"
#include "State/PlayerSenkuState.h"

#include "../../Manager/Camera/ShoulderCamera/ShoulderCamera.h"

Jazz::Jazz() :
	CharacterBase("Data/Parameter/Character/Player/Wo-Chamolenium/"),

	weaponTrans(),
	prevPos(),

	trigger(nullptr),


	isAim(false),

	spawnEffect(nullptr),
	spawnFrame(0.0f)
{
}

void Jazz::Load(void)
{

#pragma region オブジェクト設定

	// 動的オブジェクトとしての処理を有効にする
	SetColliderMobility(COLLIDER_MOBILITY::Movable);

	// 物理挙動の有効化
	EnablePhysics();

	// 重力を有効にする
	GetPhysicsBody()->SetGravityEnabled(true);
	// 弾性力の設定
	GetPhysicsBody()->SetRestitution(0.0f);


	// キャラクター用の物理挙動に設定する
	GetPhysicsBody()->SetMode(PhysicsBody::MotionMode::Character);

	// 当たり判定による押し出しを有効にする
	SetContactResponseEnabled(true);
	// 物理衝突時の重さを設定
	GetPhysicsBody()->SetMass(1.0f);

	// 移動・ジャンプ・回避で共有するControllerを生成
	GroundMotionController* groundMotionController = new GroundMotionController();

	// アクターにMotionControllerを登録
	AddMotionController(groundMotionController);

	// モデル制御情報を設定
	groundMotionController->SetTransform(&trans);
	// 接地判定の参照先を設定
	groundMotionController->SetGroundedSource(GroundedFlag());
	// 接地時の加速度を設定
	groundMotionController->SetGroundAcceleration(3.0f);
	// 空中時の加速度を設定
	groundMotionController->SetAirAcceleration(3.0f);
	// 慣性操作の強さを設定
	groundMotionController->SetMomentumSteering(0.2f);
	// 慣性操作が効く速度の閾値を設定
	groundMotionController->SetMomentumThreshold(40.0f);
	// ジャンプ力を設定
	groundMotionController->SetJumpSpeed(30.0f);

#pragma endregion

#pragma region モデル設定
	// モデルの読み込み
	trans.LoadModel("Character/WoChamolenium/WoChamolenium");

	trans.SetLocalRotation(Quaternion::FromRotationY(Deg2Rad(180.0f)));

#pragma endregion

#pragma region アニメーション読み込み

	// アニメーションコントローラー生成
	CreateAnimationController();
	// アニメーション登録
	AddInFbxAnimation(CHARACTER_ANIME::MAX, ANIME_SPEED_TABLE, ANIME_LOOP_TABLE);

	anime->SetPositionCorrectionFrame("mixamorig:Hips");

	anime->SetPositionCorrection(true);
	
#pragma endregion

#pragma region コライダー生成

	// モデルのコライダー生成
	AddCollider(
		new CapsuleCollider(
			COLLIDER_TAG::Player,
			CAPSULE_START,
			CAPSULE_END,
			CAPSULE_RADIUS
		)
	);

	// プレイヤーのアタックコライダーの生成
	CreateAttackCollider(
		COLLIDER_TAG::PlayerAttack,
		COLLIDER_TAG::Enemy,
		CAPSULE_RADIUS,
		Vector3(0.0f, 30.0f, 80.0f),
		BattleParameter::Get("KogetsuDamage")
	);

#pragma endregion

#pragma region 下位アクター生成

	// トリガーUIの生成
	trigger = new TriggerUI(mainSlot.currentIndex, subSlot.currentIndex);

	// トリガーUI管理クラスをJazzクラスの下位クラスとして登録
	AddChildActor(trigger);

	// トリオンの残りのゲージ
	AddChildActor(new TrionGauge([this]() { return GetTrionRatio(); }));

#pragma region 武器の生成

	// 構成どおりに作り、UIにも同じ順番で並べる
	for (const TriggerType type : loadout.GetList(TriggerLoadout::SIDE::Main))
	{
		AddTrigger(mainSlot, type, TriggerLoadout::SIDE::Main);
		trigger->AddMain(type);
	}
	for (const TriggerType type : loadout.GetList(TriggerLoadout::SIDE::Sub))
	{
		AddTrigger(subSlot, type, TriggerLoadout::SIDE::Sub);
		trigger->AddSub(type);
	}

	// 弧月と旋空は、攻撃の状態が参照するので、構成に入っていなくても作っておく
	// (選べないので、見えないし使えない)
	AddTrigger(mainSlot, TriggerType::KOGETSU, TriggerLoadout::SIDE::Main);
	AddTrigger(subSlot, TriggerType::SENKU, TriggerLoadout::SIDE::Sub);

	// ベイルアウト演出(撃破されるまでは何も描かない)
	bailOut = new BailOut();
	AddChildActor(bailOut);

#pragma endregion

#pragma endregion

#pragma region 状態設定

	// 待機状態
	AddState(
		STATE::Idle,
		new PlayerIdleState([this]() { PlayIdleAnime(); })
	);

	// 移動状態
	AddState(
		STATE::Move,
		new PlayerMoveState(
			10.0f, 2.0f,
			*groundMotionController,
			[&]() { AnimePlay(CHARACTER_ANIME::WALK); },
			[&]() { AnimePlay(CHARACTER_ANIME::NinjaRun);}
		)
	);

	// ジャンプ状態
	AddState(
		STATE::Jump,
		new PlayerJumpState(
			*groundMotionController,
			[&]() { AnimePlay(CHARACTER_ANIME::JUMP_START); },
			[&]() { AnimePlay(CHARACTER_ANIME::JUMPING); },
			[&]() { AnimePlay(CHARACTER_ANIME::JUMP_END); },
			std::bind(&Jazz::IsAnimeEnd, this),
			[&]() { ChangeState(STATE::Idle); },

			[&]() {return GetAnimeRatio(); }
		)
	);

	// グラスホッパーで打ち上げられた状態
	AddState(
		STATE::GrasshopperJump,
		new PlayerGrasshopperJumpState(
			*groundMotionController,
			[&]() { AnimePlay(CHARACTER_ANIME::JUMP_START); },
			[&]() { AnimePlay(CHARACTER_ANIME::JUMPING); },
			[&]() { AnimePlay(CHARACTER_ANIME::JUMP_END); },
			std::bind(&Jazz::IsAnimeEnd, this),
			[&]() { PhysicsBody* body = GetPhysicsBody(); return (body != nullptr) ? body->GetVelocity().y : 0.0f; },
			[&]() { ChangeState(STATE::Idle); },
			[&]() { ChangeState(STATE::Jump); }
		)
	);
	//弧月
	AddState(
		STATE::Kogetsu,
		new PlayerKogetsuState(
			{
				0.1f,
				0.3f,
				0.5f
			},
			{
				0.7f,
				0.7f,
				0.9f
			},
			*mainSlot.set.at(TriggerType::KOGETSU),
			lockOn,
			trans,
			[this](const Vector3& v) { Launch(v); },
			[this]() { return IsMain(TriggerType::KOGETSU); },
			[&]() { AnimePlay(CHARACTER_ANIME::DashReady); },
			[&]() { AnimePlay(CHARACTER_ANIME::DashLoop); },
			[&]() { AnimePlay(CHARACTER_ANIME::DashSlashA1); },
			[&]() { AnimePlay(CHARACTER_ANIME::SLASH_A2); },
			[&]() { AnimePlay(CHARACTER_ANIME::SLASH_A3); },
			[&]() {return GetAnimeRatio(); },
			[&]() {ChangeState(STATE::Idle); },
			[&]() {AttackOn(); },
			[&]() {AttackOff(); }
		)
	);

	// 旋空
	AddState(
		STATE::Senku,
		new PlayerSenkuState(
			*subSlot.set.at(TriggerType::SENKU),
			[this]() { return IsBoth(TriggerType::KOGETSU, TriggerType::SENKU); },
			[&]() { AnimePlay(CHARACTER_ANIME::SHEATHED); },
			[&]() { AnimePlay(CHARACTER_ANIME::DRAW); },
			[&]() {ChangeState(STATE::Idle); },
			[&]() {return GetAnimeRatio(); },
			// 旋空は、カメラの正面へ飛ばす
			[]() { return CurrentCamera::Get().GetRotation(); },
			// 狙っている間は、カメラの回転を止める
			[](bool lock) {
				ShoulderCamera* cam = dynamic_cast<ShoulderCamera*>(&CurrentCamera::Get());
				if (cam != nullptr) { cam->SetRotationLocked(lock); }
			}
		)
	);

	// 「待機状態」->「移動状態」の自動遷移登録
	RegisterStateTransition(STATE::Idle, STATE::Move);
	// 「移動状態」->「待機状態」の自動遷移登録
	RegisterStateTransition(STATE::Move, STATE::Idle);

	// 「待機状態」->「ジャンプ状態」の自動遷移登録
	RegisterStateTransition(STATE::Idle, STATE::Jump);
	// 「移動状態」->「ジャンプ」の自動遷移登録
	RegisterStateTransition(STATE::Move, STATE::Jump);

	//「待機状態」->「弧月」の自動遷移登録
	RegisterStateTransition(STATE::Idle, STATE::Kogetsu);
	// 「移動状態」->「弧月」の自動遷移登録
	RegisterStateTransition(STATE::Move, STATE::Kogetsu);
	// 「ジャンプ」->「弧月」の自動遷移登録
	RegisterStateTransition(STATE::Jump, STATE::Kogetsu);
	// 「グラスホッパー」」->「弧月」の自動遷移登録
	RegisterStateTransition(STATE::GrasshopperJump, STATE::Kogetsu);

	//「待機状態」->「グラスホッパー」の自動遷移登録
	RegisterStateTransition(STATE::Idle, STATE::GrasshopperJump);
	// 「移動状態」->「グラスホッパー」の自動遷移登録
	RegisterStateTransition(STATE::Move, STATE::GrasshopperJump);

	// 「待機状態」->「旋空」の自動遷移登録
	RegisterStateTransition(STATE::Idle, STATE::Senku);
	// 「移動状態」->「旋空」の自動遷移登録
	RegisterStateTransition(STATE::Move, STATE::Senku);
	// 「ジャンプ」->「旋空」の自動遷移登録
	RegisterStateTransition(STATE::Jump, STATE::Senku);
	// 「グラスホッパー」」->「旋空」の自動遷移登録
	RegisterStateTransition(STATE::GrasshopperJump, STATE::Senku);

#pragma endregion
}

WeaponBase* Jazz::CreateTrigger(TriggerType type, TriggerLoadout::SIDE side)
{
	// 武器がトリオンを消費するときに呼ぶ関数
	const auto decreaseTrion = [this](float value) { DecreaseTrion(value); };

	// 弾の段階が変わった時に、待機アニメーションを合わせる関数
	const auto playAnime = [this]() { if (static_cast<STATE>(GetState()) == STATE::Idle) { PlayIdleAnime(); } };

	// 使うボタン
	const KEY_TYPE key = side == TriggerLoadout::SIDE::Main ? KEY_TYPE::PlayerMain : KEY_TYPE::PlayerSub;

	switch (type)
	{
	case TriggerType::KOGETSU:
		return new Kogetsu(trans, -1, decreaseTrion);

	case TriggerType::ASTEROID:
	{
		ShooterConfig config = ShooterConfig::MakeAsteroid();
		config.advanceKey = key;
		return new ShooterManager(trans, config, playAnime, decreaseTrion);
	}

	case TriggerType::HOUND:
	{
		ShooterConfig config = ShooterConfig::MakeHound(
			[this]() { return lockOn.GetTargetId(); },
			[this](int id) { return lockOn.GetPos(id); });
		config.advanceKey = key;
		return new ShooterManager(trans, config, playAnime, decreaseTrion);
	}

	case TriggerType::SHIELD:
		return new AutoShield(trans, decreaseTrion);

	case TriggerType::GRASS_HOPPER:
		return new Grasshopper(trans, [this](bool isStraightUp) { OnGrasshopperLaunch(isStraightUp); }, decreaseTrion);

	case TriggerType::SENKU:
		return new Senku(trans, decreaseTrion);

	default:
		return nullptr;
	}
}

void Jazz::AddTrigger(WeaponSlot& slot, TriggerType type, TriggerLoadout::SIDE side)
{
	if (slot.set.contains(type)) { return; }

	WeaponBase* weapon = CreateTrigger(type, side);
	if (weapon == nullptr) { return; }

	// 武器を持つ手: メインは右手、サブは左手
	weapon->SetHand(side == TriggerLoadout::SIDE::Main ? WeaponBase::HAND::Right : WeaponBase::HAND::Left);

	// Jazzクラスの下位クラスとして登録する
	slot.set.emplace(type, weapon);
	AddChildActor(weapon);
}

void Jazz::PlayIdleAnime(void)
{
	const auto it = mainSlot.set.find(mainSlot.currentID);
	if (it == mainSlot.set.end()) { AnimePlay(CHARACTER_ANIME::IDLE); }
	else { AnimePlay(it->second->GetIdleAnimeID()); }
}

bool Jazz::IsVulnerable(void) const
{
	const STATE s = static_cast<STATE>(GetState());
	if (s == STATE::Kogetsu || s == STATE::Senku) { return true; }

	// アステロイド・ハウンドを手元に出している間は、足が止まりやすい
	for (const WeaponSlot* slot : { &mainSlot, &subSlot })
	{
		const auto it = slot->set.find(slot->currentID);
		if (it == slot->set.end()) { continue; }

		const ShooterManager* shooter = dynamic_cast<const ShooterManager*>(it->second);
		if (shooter == nullptr) { continue; }

		const SHOOTER_STATE step = shooter->GetShooterState();
		if (step == SHOOTER_STATE::Cube || step == SHOOTER_STATE::Split) { return true; }
	}

	return false;
}

void Jazz::RecoverTrionIfLow(float ratio)
{
	if (trion->IsDead() || trion->GetRatio() >= ratio) { return; }

	trion->SetTrionCurrent(trion->GetTrionMax());
}

void Jazz::OnDeath(void)
{
	// 旋空の構えなどを解いてから、ベイルアウトを始める
	ChangeState(STATE::Idle);
	AttackOff();

	bailingOut = true;
	bailFrame = 0.0f;
	bailOut->Play(trans.pos);
}

void Jazz::Update(void)
{
	if (!bailingOut)
	{
		CharacterBase::Update();
		return;
	}

	// ゲームオーバーへ移るまでの時間(フレーム)。光の柱が見えてから切り替える
	constexpr float GAME_OVER_FRAME = BailOut::CHARGE_FRAMES + 90.0f;

	const float before = bailFrame;
	bailFrame += TimeScale::Get();
	bailOut->Update();

	if (bailFrame < BailOut::CHARGE_FRAMES)
	{
		BailOut::SetBodyGlow(trans.model, bailFrame / BailOut::CHARGE_FRAMES);
	}
	else if (before < BailOut::CHARGE_FRAMES)
	{
		// 体が弾けたら、持っている武器も消す
		for (WeaponSlot* slot : { &mainSlot, &subSlot })
		{
			if (auto it = slot->set.find(slot->currentID); it != slot->set.end()) { it->second->SetIsActive(false); }
		}
	}

	if (before < GAME_OVER_FRAME && bailFrame >= GAME_OVER_FRAME)
	{
		if (onBailOutEnd) { onBailOutEnd(); }
		else { SceneManager::GetIns().ChangeSceneFade(SCENE_ID::GameOver); }
	}
}

void Jazz::OnCollision(COLLIDER_TAG ownTag, const ColliderBase& other, const CollisionResult& result)
{
	// 自分(本体)が受ける攻撃だけを見る
	if (ownTag != COLLIDER_TAG::Player) { return; }

	// ベイルアウト中は、もう攻撃を受けない
	if (bailingOut) { return; }

	// 敵の近接攻撃
	if (other.GetTag() == COLLIDER_TAG::EnemyAttack)
	{
		CharacterBase* attacker = dynamic_cast<CharacterBase*>(other.GetActor());
		float damage = 0.0f;
		if (attacker != nullptr && attacker->ConsumeAttackHit(damage))
		{
			ReceiveAttack(damage, attacker->GetTrans().pos);
			TimeScale::GetIns().HitStop(4);
			CurrentCamera::Get().Shake(20.0f, 10);
		}
	}

	// 敵の旋空(1振りで当たるのは1回だけ)
	if (other.GetTag() == COLLIDER_TAG::EnemySenku)
	{
		const Senku* senku = dynamic_cast<const Senku*>(other.GetActor());
		if (senku != nullptr && senku->IsFlying() && senku->GetCutId() != lastEnemySenkuId)
		{
			lastEnemySenkuId = senku->GetCutId();
			ReceiveAttack(BattleParameter::Get("SenkuDamage"), trans.pos - senku->GetMoveDir() * 100.0f);
			TimeScale::GetIns().HitStop(4);
			CurrentCamera::Get().Shake(30.0f, 10);
		}
	}

	// 敵の弾(進む向きへ吹き飛ぶように、攻撃者の位置は弾の後ろにする)
	if (other.GetTag() == COLLIDER_TAG::EnemyAsteroid)
	{
		Asteroid* bullet = dynamic_cast<Asteroid*>(other.GetActor());
		float damage = 0.0f;
		Vector3 dir;
		if (bullet != nullptr && bullet->ConsumeHit(damage, dir))
		{
			ReceiveAttack(damage, bullet->GetTrans().pos - dir * 100.0f);
			TimeScale::GetIns().HitStop(2);
			CurrentCamera::Get().Shake(15.0f, 10);
		}
	}

}

void Jazz::SubInit(void)
{
	trans.pos = Vector3(0.0f, 0.0f, 0.0f);
	trans.scale = GetParameterToVector3("Init", "Scale");
	// メインもサブも、一番上のトリガーを装備して始める
	// (待機アニメはメイン武器に合わせるので、サブはアニメ再生より先に行う)
	const std::vector<TriggerType> mains = trigger->GetMainTrigger();
	const std::vector<TriggerType> subs = trigger->GetSubTrigger();
	if (!subs.empty()) { SwitchWeapon(subSlot, subs, subs.front()); }

	AnimePlay(CHARACTER_ANIME::IDLE);
//	for (auto& w : mainSlot.set) { w.second->SetIsActive(false); }
	if (!mains.empty()) { SwitchWeapon(mainSlot, mains, mains.front()); }

	// 生成演出の準備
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
		}
	}
}

void Jazz::SubUpdate(void)
{
	// 生成演出を進める。終わったら通常の描画に切り替える
	if (spawnEffect != nullptr)
	{
		spawnFrame += TimeScale::Get();
		if (spawnFrame >= spawnParams.frames)
		{
			spawnEffect->Release();
			delete spawnEffect;
			spawnEffect = nullptr;
		}
	}

	//エイム中か
	ShoulderCamera* cam = dynamic_cast<ShoulderCamera*>(&CurrentCamera::Get());
	if (cam != nullptr) { isAim = cam->IsAiming(); }

	if (Input::GetIns().GetInfo(KEY_TYPE::PlayerMainSwitch).down && CanWeaponChange()) { SwitchWeapon(mainSlot, trigger->GetMainTrigger()); }
	if (Input::GetIns().GetInfo(KEY_TYPE::PlayerSubSwitch).down && CanWeaponChange()) { SwitchWeapon(subSlot, trigger->GetSubTrigger()); }

	// 弧月を手に持つか腰に付けるかを更新
	UpdateKogetsuSheath();

	if (isAim) { AimRotate(); }

	// ハウンドか弧月を装備している間だけロックオンする
	lockOn.Update(IsSub(TriggerType::HOUND) || IsMain(TriggerType::HOUND) || IsMain(TriggerType::KOGETSU));
}

void Jazz::OnGrasshopperLaunch(bool isStraightUp)
{
	// 攻撃中などは割り込まない
	const STATE s = static_cast<STATE>(GetState());
	if (s == STATE::Idle || s == STATE::Move || s == STATE::Jump || s == STATE::GrasshopperJump) {
		// 真上なら最初から移動できる(状態に入る前に設定する)
		static_cast<PlayerGrasshopperJumpState&>(GetStateIns(STATE::GrasshopperJump)).SetControllableFromStart(isStraightUp);
		ChangeState(STATE::GrasshopperJump);
	}
}
bool Jazz::CanWeaponChange(void) const
{
	// 攻撃中などは不可。切り替えてよい状態だけを許可する
	const STATE s = static_cast<STATE>(GetState());
	return s == STATE::Idle || s == STATE::Move || s == STATE::Jump || s == STATE::GrasshopperJump;
}

void Jazz::UpdateKogetsuSheath(void)
{
	Kogetsu* kogetsu = dynamic_cast<Kogetsu*>(mainSlot.set.at(TriggerType::KOGETSU));
	if (kogetsu == nullptr) { return; }

	// Idle と Kogetsu(攻撃)ステートのときだけ手に持つ
	const STATE s = static_cast<STATE>(GetState());
	kogetsu->SetSheathed(!(s == STATE::Kogetsu || s == STATE::Idle));
}

//void Jazz::WeaponChange(TriggerType type)
//{
//	const auto& mains = trigger->GetMainTrigger();
//
//	if (mains.empty()) { return; }
//
//	if (type == TriggerType::NONE) {
//		mainSlot.currentIndex = (mainSlot.currentIndex + 1) % (int)mains.size();
//	}
//	else if (auto it = std::find(mains.begin(), mains.end(), type); it != mains.end()) {
//		mainSlot.currentIndex = (int)(it - mains.begin());
//	}
//	else {
//		return;   // 未登録の武器は無視する
//	}
//
//	// 同じ武器なら何もしない
//	const TriggerType next = mains[mainSlot.currentIndex];
//	if (next == mainSlot.currentID) { return; }
//
//	// 前の武器だけ止める
//	if (auto prev = mainSlot.set.find(mainSlot.currentID); prev != mainSlot.set.end()) {
//		prev->second->SetIsActive(false);
//	}
//
//	// 新しい武器だけ起動する
//	mainSlot.currentID = next;
//	mainSlot.set.at(mainSlot.currentID)->SetIsActive(true);
//
//	// Idle中のみ即座に反映。Move/Jump中は上書きしない（Idle復帰時に現武器のIdleが再生される）
//	if (static_cast<STATE>(GetState()) == STATE::Idle) {
//		AnimePlay(mainSlot.set.at(mainSlot.currentID)->GetIdleAnimeID());
//	}
//}

void Jazz::SwitchWeapon(WeaponSlot& slot, const std::vector<TriggerType>& triggers, TriggerType type)
{

	if (triggers.empty()) { return; }

	if (type == TriggerType::NONE) {
		slot.currentIndex = (slot.currentIndex + 1) % (int)triggers.size();
	}
	else if (auto it = std::find(triggers.begin(), triggers.end(), type); it != triggers.end()) {
		slot.currentIndex = (int)(it - triggers.begin());
	}
	else {
		return;   // 未登録の武器は無視する
	}

	// 同じ武器なら何もしない
	const TriggerType next = triggers[slot.currentIndex];
	if (next == slot.currentID) { return; }

	// 前の武器だけ止める
	if (auto prev = slot.set.find(slot.currentID); prev != slot.set.end()) {
		prev->second->SetIsActive(false);
	}

	// 新しい武器だけ起動する
	slot.currentID = next;
	slot.set.at(slot.currentID)->SetIsActive(true);

	// Idle中のみ即座に反映。Move/Jump中は上書きしない（Idle復帰時に現武器のIdleが再生される）
	if (static_cast<STATE>(GetState()) == STATE::Idle) {
		AnimePlay(slot.set.at(slot.currentID)->GetIdleAnimeID());
	}
}

Vector3 Jazz::InputVec(void) const
{
	// 返却用一時変数
	Vector3 vec = Vector3();

	// コントローラーの入力を取得
	vec = Input::GetIns().GetLeftStickVec(false).ToVector3XZInvertY();

	// 入力がなければ次にキーボードの入力を取得
	if (vec == 0.0f) {
		if (Input::GetIns().GetInfo(KEY_TYPE::PlayerMoveRight).now) { vec.x++; }
		if (Input::GetIns().GetInfo(KEY_TYPE::PlayerMoveLeft).now) { vec.x--; }
		if (Input::GetIns().GetInfo(KEY_TYPE::PlayerMoveFront).now) { vec.z++; }
		if (Input::GetIns().GetInfo(KEY_TYPE::PlayerMoveBack).now) { vec.z--; }
		vec.Normalize();
	}

	return vec;
	
}

void Jazz::SubDraw(void)
{
	// ロックオン中の目標の印
	lockOn.DrawMarker();

	// 旋空の狙い中は、刃の線を画面に出す
	static_cast<PlayerSenkuState&>(GetStateIns(STATE::Senku)).DrawAimLine();

	//DrawFormatString(0, 120, 0x000000, "%f,%f,%f", trans.pos.x, trans.pos.y, trans.pos.z);
}

void Jazz::AimRotate(void)
{
	// カメラの水平方向の向き
	const float camYaw = CurrentCamera::Get().GetRotation().GetYaw();

	// 現在の回転から目標の回転へ補間する
	trans.SetRotation(
		Quaternion::Slerp(
			trans.rotation,
			Quaternion::FromRotationY(camYaw),
			TimeScale::Get()
		)
	);
}

void Jazz::Draw(void)
{
	// 弾けた後は、体を描かずにUIだけ出す
	if (bailingOut && bailFrame >= BailOut::CHARGE_FRAMES)
	{
		SubDraw();
		return;
	}

	// 通常は、そのままモデルを描く
	if (spawnEffect == nullptr)
	{
		CharacterBase::Draw();
		return;
	}

	if (!GetIsDraw()) { return; }

	// トリオンゲージなどは、通常の描画と同じように出す
	SubDraw();

	// 生成演出中は、三角形の破片が足元から組み上がる(進行度は1→0)
	trans.Attach();
	spawnEffect->Update();

	spawnEffect->Draw(1.0f - spawnFrame / spawnParams.frames, spawnParams);
}

void Jazz::SubRelease(void)
{
	if (spawnEffect != nullptr)
	{
		spawnEffect->Release();
		delete spawnEffect;
		spawnEffect = nullptr;
	}
}