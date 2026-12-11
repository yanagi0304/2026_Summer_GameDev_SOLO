#include "ShooterManager.h"

#include <algorithm>

#include "../../../Manager/Input/InputManager.h"

#include "../../../Manager/Camera/CurrentCamera.h"
#include "../../../Manager/Camera/ShoulderCamera/ShoulderCamera.h"

#include "../Asteroid/Asteroid.h"

#include "State/ShooterIdleState.h"
#include "State/ShooterCubeState.h"
#include "State/ShooterSplitState.h"

#include "../../Common/DataLoad/ParameterLoad.h"
#include "State/ShooterFireState.h"

#include "../../Common/Effect/SmokeBurst/SmokeBurst.h"

ShooterManager::ShooterManager(
	const Transform& ownerTrans,
	const ShooterConfig& config,
	const std::function<void(void)>& playAnime,
	const DecreaseTrionFunc& decreaseTrion
) :
	WeaponBase(ownerTrans, decreaseTrion),

	config_(config),
	playAnime(playAnime),

	control_(),
	swarm_(),
	bullets_(),
	crosshair_(),

	states_(),
	currentState_(SHOOTER_STATE::Idle),

	smokes(),
	nextSmoke(0)
{
	// 何も指定しなければ、プレイヤー用の操作で動く
	control_ = MakePlayerControl();
}

void ShooterManager::Load(void)
{
	// 撃つ1回ごとのトリオン消費量
	{
		const ParameterLoad parameter(config_.parameterPath);
		fireTrionCost = parameter.IsParameterExist("Init", config_.trionCostKey)
			? parameter.GetParameter("Init", config_.trionCostKey)
			: DEFAULT_FIRE_TRION_COST;
	}
	if (useSource_)
	{
		// 借りた弾を群れにまとめる(弾の生成・当たり判定の登録・煙は、貸した側で済んでいる)
		for (Asteroid* bullet : source_.bullets)
		{
			swarm_.Add(bullet);
			bullets_.push_back(bullet);
		}
	}
	else
	{
		// 弾を27発作って、群れにまとめる
		for (int i = 0; i < AsteroidSwarm::BULLET_NUM; i++)
		{
			Asteroid* bullet = new Asteroid(ownerTrans, config_, decreaseTrion);

			AddChildActor(bullet);

			bullet->Disappear();

			bullet->SetHitCallback([this](const Vector3& pos, const Vector3& normal) { EmitSmoke(pos, normal); });

			swarm_.Add(bullet);
			bullets_.push_back(bullet);
		}

		// 煙を作る
		for (int i = 0; i < SMOKE_BURST_NUM; i++)
		{
			SmokeBurst* smoke = new SmokeBurst();
			AddChildActor(smoke);
			smokes.push_back(smoke);
		}
	}

	// 各状態を作る
	states_.emplace(
		SHOOTER_STATE::Idle,
		new ShooterIdleState(swarm_)
	);

	states_.emplace(
		SHOOTER_STATE::Cube,
		new ShooterCubeState(
			swarm_,
			[this]() { return GetCenterPos(); }
		)
	);

	states_.emplace(
		SHOOTER_STATE::Split,
		new ShooterSplitState(
			ownerTrans,
			swarm_,
			[this]() { return GetCenterPos(); },
			[this](bool aim) { if (control_.setAiming) { control_.setAiming(aim); } },
			[this]() { return control_.isAimInput && control_.isAimInput(); }
		)
	);

	states_.emplace(
		SHOOTER_STATE::Fire,
		new ShooterFireState(ownerTrans, swarm_,
			[this]() { return control_.getAimDir ? control_.getAimDir() : std::nullopt; })
	);

	currentState_ = SHOOTER_STATE::Idle;
}

std::optional<Vector3> ShooterManager::CalcAimDir(void) const
{
	// ズームキーを押している間だけ
	if (!Input::GetIns().GetInfo(KEY_TYPE::CameraZoomIn).now) { return std::nullopt; }

	//ショルダーカメラの時だけ
	const ShoulderCamera* cam = dynamic_cast<ShoulderCamera*>(&CurrentCamera::Get());
	if (cam == nullptr) { return std::nullopt; }

	//カメラが向いている方向
	const Vector3 camForward = cam->GetRotation().Rotate(Vector3(0.0f, 0.0f, 1.0f));

	//画面中央を狙う
	const Vector3 aimPoint = cam->GetPos() + camForward * AIM_TARGET_DISTANCE;
	const Vector3 dir = aimPoint - GetCenterPos();

	if (dir.LengthSq() < 1.0e-6f) { return std::nullopt; }

	return dir.Normalized();
}

int ShooterManager::GetIdleAnimeID(void) const
{
	// 状態を作る前は、待機のアニメーションを返す
	const auto it = states_.find(currentState_);
	if (it == states_.end()) { return CHARACTER_ANIME::ASTEROID_IDLE_R; }

	return it->second->GetIdleAnimeID();
}

void ShooterManager::OnEquip(void)
{
	equipped_ = true;

	// 照準などを描くようにする(SetIsActive は描画を切り替えなくなった)
	SetIsDraw(true);

	// 待機状態から始める(前に撃った弾がまだ飛んでいるなら、発射中のまま続ける)
	if (!states_.empty() && !IsBulletFlying()) { ChangeState(SHOOTER_STATE::Idle); }
}

void ShooterManager::OnUnequip(void)
{
	equipped_ = false;

	// 照準を描かない
	SetIsDraw(false);

	// 手元の弾を消して、待機状態に戻す(飛んでいる弾は、そのまま飛ばし続ける)
	if (!states_.empty() && !IsBulletFlying()) { ChangeState(SHOOTER_STATE::Idle); }
}

void ShooterManager::SubUpdate(void)
{
	// 外れている間は、飛んでいる弾を動かすだけ
	if (!equipped_) { return; }

	// 現在の状態を更新する
	states_.at(currentState_)->Update();

	// 入力で次の状態へ進める(入力が空なら、外から Advance() で進める)
	// 弾が飛んでいる間は、次の弾を出せない
	if (control_.advance && control_.advance() && !IsBulletFlying()) { Advance(); }
}

bool ShooterManager::IsBulletFlying(void) const
{
	return std::any_of(bullets_.begin(), bullets_.end(),
		[](const Asteroid* bullet) { return bullet->GetState() == Asteroid::STATE::Flying; });
}

void ShooterManager::Advance(void)
{
	ChangeState(states_.at(currentState_)->NextState());

	// 新しい状態に合ったアニメーションを再生する
	if (playAnime) { playAnime(); }
}

void ShooterManager::Reset(void)
{
	ChangeState(SHOOTER_STATE::Idle);
}

void ShooterManager::SubDraw(void)
{
	if (control_.showCrosshair) { crosshair_.Draw(); }
}

ShooterManager::Control ShooterManager::MakePlayerControl(void)
{
	Control control;

	// 攻撃ボタンで次の段階へ
	control.advance = [this]() { return Input::GetIns().GetInfo(config_.advanceKey).down; };

	// エイム中はカメラの向きへ撃つ
	control.getAimDir = [this]() { return CalcAimDir(); };

	// ズームキーを押している間だけ、ショルダーカメラをズームさせる
	control.setAiming = [this](bool aim) { SetAiming(aim); };
	control.isAimInput = []() { return Input::GetIns().GetInfo(KEY_TYPE::CameraZoomIn).now; };

	control.showCrosshair = true;

	return control;
}

void ShooterManager::SubRelease(void)
{
	// 借りた弾は、ここでは解放せず、返すことだけ伝える
	if (useSource_)
	{
		if (source_.onRelease) { source_.onRelease(); }
		bullets_.clear();
	}

	// 状態を解放する
	for (auto& state : states_)
	{
		delete state.second;
		state.second = nullptr;
	}

	states_.clear();
}

void ShooterManager::ChangeState(SHOOTER_STATE next)
{
	// 今の状態の終了処理
	const auto current = states_.find(currentState_);
	if (current != states_.end()) { current->second->Exit(); }

	currentState_ = next;

	// 撃った瞬間に、1回分のトリオンを消費する
	if (currentState_ == SHOOTER_STATE::Fire) { UseTrion(fireTrionCost); }

	// 次の状態の初期化処理
	states_.at(currentState_)->Enter();
}

// アステロイド群の中心位置を取得する
Vector3 ShooterManager::GetCenterPos(void) const
{
	const Vector3 right = ownerTrans.VTrans(Vector3(1.0f, 0.0f, 0.0f));

	return GetMuzzlePos() + right * (CENTER_OFFSET_RIGHT * HandSide()) + Vector3(0.0f, CENTER_OFFSET_UP, 0.0f);
}

void ShooterManager::SetAiming(bool aim) const
{
	// ショルダーカメラのときだけ、ズームイン・ズームアウトさせる
	ShoulderCamera* cam = dynamic_cast<ShoulderCamera*>(&CurrentCamera::Get());
	if (cam != nullptr) { cam->SetAiming(aim); }
}

void ShooterManager::EmitSmoke(const Vector3& pos, const Vector3& normal)
{
	smokes[nextSmoke]->Emit(pos, normal);
	nextSmoke = (nextSmoke + 1) % smokes.size();
}
