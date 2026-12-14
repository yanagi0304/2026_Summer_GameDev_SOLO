#include "CharacterBase.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "../../../Application/Application.h"

#include "CharacterStateBase.h"

#include "Trion.h"

#include "../DataLoad/BattleParameter.h"

#include "../Collider/SphereCollider.h"
#include "../Collider/CapsuleCollider.h"

#include "../MotionController/MotionControllerBase.h"

#include "../../Stage/StageBoundary/StageBoundary.h"
#include "../../../Manager/TimeScale/TimeScale.h"
#include "../../../Manager/Collision/CurrentCollisionManager.h"

#include "../AnimationController/AnimationController.h"
#include "../../../Manager/Camera/CurrentCamera.h"

CharacterBase::CharacterBase() :
	ActorBase(),

	state(-1),
	stateMap(),

	motionController(nullptr),

	stepClimb(),
	stepClimbEnabled(true),
	stepClimbState(),
	stepLastPos(0.0f),
	stepLastPosValid(false),
	groundedLoose(false),

	anime(nullptr),
	trion(new Trion())
{
	// トリオンの最大は、攻撃力・トリオン消費の表で決める
	trion->SetMax(BattleParameter::Get("TrionMax"));
	trion->SetTrionCurrent(trion->GetTrionMax());
}

CharacterBase::CharacterBase(const std::string& parameterPath):
	ActorBase(parameterPath),

	state(0),
	stateMap(),

	motionController(nullptr),

	stepClimb(),
	stepClimbEnabled(true),
	stepClimbState(),
	stepLastPos(0.0f),
	stepLastPosValid(false),
	groundedLoose(false),

	anime(nullptr),
	trion(new Trion())
{
	// トリオンの最大は、攻撃力・トリオン消費の表で決める
	trion->SetMax(BattleParameter::Get("TrionMax"));
	trion->SetTrionCurrent(trion->GetTrionMax());
}

void CharacterBase::BaseUpdate(void)
{
	// ジャンプや移動の加速に使う接地判定を、状態の更新より前に更新する
	UpdateGroundedLoose();

	// ステートの更新
	if (!stateMap.empty()) {
		stateMap.at(state)->OtherStateConditionsUpdate();
		stateMap.at(state)->Update();
		for (std::pair<const int, CharacterStateBase*>& s : stateMap) { s.second->AlwaysUpdate(); }
	}

	// ステートによる入力反映後、PhysicsBody::Stepの前に共通減速を適用する。
	if (motionController != nullptr) {
		motionController->Update(TimeScale::Get());
	}

	// 段差を登る(速度が決まった後、PhysicsBodyのStepで移動する前に行う)
	UpdateStepClimb();

	// 速い移動で壁を通り抜けないようにする(速度を使う処理の一番最後に行う)
	PreventTunneling();

	// アニメーション更新
	if (anime) {
		anime->Update();
		trans.animationOffset = anime->GetPositionCorrection();
	}
}

void CharacterBase::SendUpdate(void)
{
	// ステージの端の見えない壁から出ないようにする
	PhysicsBody* body = GetPhysicsBody();
	Vector3 velocity = (body != nullptr) ? body->GetVelocity() : Vector3();

	if (StageBoundary::Clamp(trans.pos, velocity) && body != nullptr) { body->SetVelocity(velocity); }
}

void CharacterBase::BaseRelease(void)
{
	// ActorBaseがPhysicsBodyを解放する前にControllerを破棄する。
	delete motionController;
	motionController = nullptr;

	// ステート管理用マップの解放
	for (auto& s : stateMap) {
		if (s.second) { delete s.second; s.second = nullptr; }
	}
	stateMap.clear();

	// アニメーションコントローラーの解放（使われていたら）
	if (anime) {
		anime->Release();
		delete anime;
		anime = nullptr;
	}

	delete trion;
	trion = nullptr;
}

#pragma region ステート管理関数

void CharacterBase::AddState(int stateNum, CharacterStateBase* stateIns)
{
	// 自分の状態に遷移させる関数のポインタをセットする（共通初期設定）
	stateIns->SetOwnChangeStatePtr([this, stateNum]() { ChangeState(stateNum); });

	// 現在自分の状態かどうかを返す関数のポインタをセットする（共通初期設定）
	stateIns->SetIsOwnStatePtr([this, stateNum]() { return state == stateNum; });

	// 格納
	stateMap.emplace(stateNum, stateIns);
}

void CharacterBase::RegisterStateTransition(int beforeState, int afterState)
{
	GetStateIns(beforeState).AddOtherStateCondition([this, afterState]() { GetStateIns(afterState).OwnStateConditionUpdate(); });
}

void CharacterBase::ChangeState(int nextState)
{
	// 遷移前のステートの終了処理を呼び出す
	if (stateMap.contains(state)) { stateMap.at(state)->Exit(); }

	// 遷移
	state = nextState;

	// 遷移後のステートの初期化処理を呼び出す
	if (stateMap.contains(state)) { stateMap.at(state)->Enter(); }
}

CharacterStateBase& CharacterBase::GetStateIns(int state)
{
	auto it = stateMap.find(state);
	if (it != stateMap.end()) { return *(it->second); }
	else { throw std::runtime_error("指定のステートインスタンスが見つかりません"); }
}

#pragma endregion

#pragma region 段差の自動登り

void CharacterBase::UpdateGroundedLoose(void)
{
	groundedLoose = isGround;
	if (groundedLoose) { return; }

	// 接地フラグが立っていなくても、直下の地面がすぐ近くなら、地面にいるとみなす
	// (縁石の角に斜めに押し上げられた時など、地面の近くでフラグが外れてもジャンプできるようにする)
	PhysicsBody* body = GetPhysicsBody();
	if (body == nullptr || body->IsFrozen() || body->GetMode() != PhysicsBody::MotionMode::Character) { return; }
	if (!CurrentCollisionManager::Exists()) { return; }

	// ジャンプの出だしなど、上へ向かっている間は、地面にいるとみなさない(二重にジャンプしないように)
	if (body->GetVelocity().y > 10.0f) { return; }

	RaycastHit hit;
	const float maxDistance = 20.0f + stepClimb.maxGroundClearance + 30.0f;
	if (CurrentCollisionManager::Get().RaycastStage(Vector3(trans.pos.x, trans.pos.y + 20.0f, trans.pos.z), Vector3(0.0f, -1.0f, 0.0f), maxDistance, hit)
		&& (trans.pos.y - hit.point.y) <= stepClimb.maxGroundClearance)
	{
		groundedLoose = true;
	}
}
void CharacterBase::SetStepClimb(bool enabled, float maxHeight, float radius)
{
	stepClimbEnabled = enabled;
	stepClimb.maxHeight = maxHeight;
	stepClimb.radius = radius;
	stepClimbState.Reset();
}

void CharacterBase::UpdateStepClimb(void)
{
	// 前のフレームの位置を取り出して、今の位置を覚える(早期returnする場合も、毎フレーム更新する)
	const Vector3 lastPos = stepLastPos;
	const bool hadLastPos = stepLastPosValid;
	stepLastPos = trans.pos;
	stepLastPosValid = true;

	// 物理が有効なキャラクターだけが対象。地面にいるかは、判定の中で直下のレイで調べる
	// (接地フラグは、縁石に押しつけて歩くと、角に押し上げられて外れるので使わない)
	if (!stepClimbEnabled) { stepClimbDebug.result = StepClimbResult::Disabled; return; }

	PhysicsBody* body = GetPhysicsBody();
	if (body == nullptr || body->IsFrozen() || body->GetMode() != PhysicsBody::MotionMode::Character) { return; }
	if (!CurrentCollisionManager::Exists()) { return; }

	// 入力の向き(移動制御が、直近のApplyInputで受け取ったもの)。入力がなければ、押しつけていないので登らない
	Vector3 input(0.0f);
	if (motionController == nullptr || !motionController->TakeLastInput(input))
	{
		stepClimbState.Reset();
		stepClimbDebug.result = StepClimbResult::NotPressing;
		return;
	}
	input.y = 0.0f;

	// 目標の移動速度と、入力した向きに実際に進めた距離
	const float intendedSpeed = (input.LengthSq() > 0.01f) ? motionController->GetCruiseSpeed() : 0.0f;
	float progress = 0.0f;
	if (hadLastPos && input.LengthSq() > 1.0e-6f)
	{
		const Vector3 moved = trans.pos - lastPos;
		progress = (std::max)(0.0f, moved.x * input.Normalized().x + moved.z * input.Normalized().z);
	}
	else
	{
		// 前のフレームの位置がない(出現直後など)時は、進めているものとして扱う
		progress = intendedSpeed;
	}

	// ジャンプの出だしなど、上へ向かっている間は登らない
	const Vector3 velocity = body->GetVelocity();
	if (velocity.y > 10.0f) { stepClimbDebug.result = StepClimbResult::NotGrounded; return; }

	// ステージだけを対象にしたレイで、前方の障害物と、背の高い壁かを調べる
	CollisionManager& collision = CurrentCollisionManager::Get();
	const float lift = ComputeForcedLift(trans.pos, input, intendedSpeed, progress, stepClimb,
		[&collision](const Vector3& origin, const Vector3& direction, float maxDistance)
		{
			StepRayHit result;
			RaycastHit hit;
			if (collision.RaycastStage(origin, direction, maxDistance, hit))
			{
				result.hit = true;
				result.distance = hit.distance;
				result.point = hit.point;
				result.normal = hit.normal;
			}
			return result;
		}, stepClimbState, &stepClimbDebug);
	if (lift <= 0.0f) { return; }

	// 少し持ち上げる。落下速度は0にして、持ち上げた分がすぐ戻らないようにする
	trans.pos.y += lift;

	// 壁に押しつけている間は、物理が壁へ向かう速度を毎フレーム打ち消している。
	// 持ち上げが終わって進めるようになった時に、止まらず進めるよう、入力の向きへ通常の移動速度を与えておく
	const Vector3 forward = input.Normalized() * (std::max)(intendedSpeed, std::sqrt(velocity.x * velocity.x + velocity.z * velocity.z));
	body->SetVelocity(Vector3(forward.x, (std::max)(velocity.y, 0.0f), forward.z));
}
#pragma endregion

void CharacterBase::PreventTunneling(void)
{
	// これより遅ければ、通常の押し出しで足りる(1フレームの移動量。cm)
	constexpr float FAST_MOVE = 20.0f;

	PhysicsBody* body = GetPhysicsBody();
	const float timeScale = TimeScale::Get();
	if (body == nullptr || body->IsFrozen() || timeScale <= 0.0f || !CurrentCollisionManager::Exists()) { return; }

	Vector3 move = body->GetVelocity() * timeScale;
	if (move.LengthSq() <= FAST_MOVE * FAST_MOVE) { return; }

	// 体のカプセルを使う(自分のコライダーは、武器などの子より先に並んでいる)
	const CapsuleCollider* capsule = nullptr;
	for (ColliderBase* collider : GetColliders())
	{
		if (collider->GetShape() == COLLIDER_SHAPE::Capsule) { capsule = static_cast<CapsuleCollider*>(collider); break; }
	}
	if (capsule == nullptr) { return; }

	const float radius = capsule->GetRadius();
	const Vector3 start = capsule->GetStartPos();
	const Vector3 end = capsule->GetEndPos();
	const Vector3 points[3] = { start, (start + end) * 0.5f, end };

	bool blocked = false;
	CollisionManager& collision = CurrentCollisionManager::Get();

	// 角に当たった時のために2回調べる
	for (int pass = 0; pass < 2; ++pass)
	{
		for (const Vector3& point : points)
		{
			const float length = move.Length();
			if (length <= 1.0e-3f) { break; }
			const Vector3 dir = move / length;

			RaycastHit hit;
			if (!collision.RaycastObstacle(point, dir, length + radius * 5.0f, hit)) { continue; }

			// 面に向かっている度合い(1=正面)。浅い角度は下限を設ける
			const float approach = -dir.Dot(hit.normal);
			if (approach <= 0.0f) { continue; }

			// 体が面に触れるまでに進める距離
			const float allowed = (std::max)(0.0f, hit.distance - radius / (std::max)(approach, 0.2f));
			if (allowed >= length) { continue; }

			// はみ出す分のうち、面に向かう成分だけを打ち消す(面に沿っては滑る)
			move += hit.normal * ((length - allowed) * approach);
			blocked = true;
		}
	}

	if (blocked) { body->SetVelocity(move / timeScale); }
}

void CharacterBase::AddMotionController(MotionControllerBase* controller)
{
	// 同一ポインタの再登録では何もしない。
	if (controller == motionController) return;

	// Controllerの所有権をCharacterBaseに移す。
	delete motionController;
	motionController = controller;
	if (motionController) motionController->Init(GetPhysicsBody());
}

#pragma region アニメーションコントローラー

void CharacterBase::CreateAnimationController(void) { if (anime == nullptr) anime = new AnimationController(trans.model); }

void CharacterBase::AddInFbxAnimation(int inFbxMaxIndex, float speed, const bool* const loop)
{
	for (int index = 0; index < inFbxMaxIndex; index++) {
		anime->AddInFbx(index, speed, (loop != nullptr) ? loop[index] : true, index);
	}
}

void CharacterBase::AddInFbxAnimation(int inFbxMaxIndex, const float* const speed, const bool* const loop)
{
	for (int index = 0; index < inFbxMaxIndex; index++) {
		anime->AddInFbx(index, speed[index], (loop != nullptr) ? loop[index] : true, index);
	}
}

void CharacterBase::AddAnimation(int index, float speed, bool loop, const char* filePath)
{
	anime->Add(index, speed, loop, filePath);
}

void CharacterBase::AnimePlay(int type, signed char loop)
{
	anime->Play(type, loop);
}

bool CharacterBase::IsAnimeEnd(void) const { return anime->IsAnimEnd(); }

float CharacterBase::GetAnimeRatio(void) const { return anime->GetAnimeRatio(); }

float CharacterBase::GetAnimeTotalTime(void) const { return anime->GetAnimeTotalTime(); }

int CharacterBase::GetAnimePlayType(void)const { return anime->GetAnimePlayType(); }

float CharacterBase::GetAnimeStep(void)const { return anime->GetAnimeStep(); }

void CharacterBase::SetAnimeStep(float step) { anime->SetAnimeStep(step); }

bool CharacterBase::SetPositionCorrectionFrame(const std::string& frameName) { return anime->SetPositionCorrectionFrame(frameName); }

void CharacterBase::SetPositionCorrection(bool enabled) { anime->SetPositionCorrection(enabled); }

#pragma endregion

void CharacterBase::SetTrionMax(float max) { trion->SetMax(max); }
void CharacterBase::DecreaseTrion(const float decrease)
{
	// Decrease は、すでに死んでいれば false を返す。減らした結果死んだときだけ OnDeath を呼ぶ
	if (trion->Decrease(decrease) && trion->IsDead()) { OnDeath(); }
}

void CharacterBase::Kill(void) { DecreaseTrion(trion->GetTrionCurrent()); }
float CharacterBase::GetTrionRatio(void) const{ return trion->GetRatio(); }
bool CharacterBase::IsDeadCharacter(void) const{ return trion->IsDead(); }

#pragma region 攻撃判定

namespace
{
	// 攻撃を受けた時の吹き飛び(1フレームあたりの速度)
	constexpr float KNOCKBACK_SPEED = 14.0f;
	constexpr float KNOCKBACK_UP = 5.0f;
}

void CharacterBase::CreateAttackCollider(COLLIDER_TAG tag, COLLIDER_TAG targetTag, float radius, const Vector3& localPos, float damage)
{
	attackTag = tag;
	attackTargetTag = targetTag;
	attackDamage = damage;

	attackCollider = new SphereCollider(tag, radius, localPos);
	attackCollider->SetJudgeFlg(false);
	AddCollider(attackCollider);
}

void CharacterBase::AttackOn(void)
{
	attackActive = true;
	attackHit = false;
	if (attackCollider != nullptr) { attackCollider->SetJudgeFlg(true); }
}

void CharacterBase::AttackOff(void)
{
	attackActive = false;
	if (attackCollider != nullptr) { attackCollider->SetJudgeFlg(false); }
}

bool CharacterBase::ConsumeAttackHit(float& outDamage)
{
	// 判定が出ていない、またはこの攻撃ですでに当てた
	if (!attackActive || attackHit) { return false; }

	attackHit = true;
	outDamage = attackDamage;
	return true;
}

void CharacterBase::ReceiveAttack(float damage, const Vector3& attackerPos)
{
	DecreaseTrion(damage);

	// 攻撃者から離れる向きへ、少し吹き飛ぶ
	Vector3 away = trans.pos - attackerPos;
	away.y = 0.0f;
	away = away.LengthSq() > 1.0e-6f ? away.Normalized() : Vector3(0.0f, 0.0f, 1.0f);
	Launch(away * KNOCKBACK_SPEED + Vector3(0.0f, KNOCKBACK_UP, 0.0f));
}

#pragma endregion