#include "Senku.h"
#include "../../Common/DataLoad/BattleParameter.h"
#include <DxLib.h>
#include <cmath>

#include "../../Common/Collider/BoxCollider.h"
#include "../../Common/PhysicsBody/PhysicsBody.h"
#include "../../../Manager/TimeScale/TimeScale.h"
#include "../../../Manager/Camera/CurrentCamera.h"
#include "../../Common/Effect/SenkuSlash/SenkuSlash.h"
#include "../../Mannequin/Mannequin.h"
#include "../../Common/MeshSlicer/CutRequestQueue.h"

#include "../../../Utility/Utility.h"

#include "../../../Application/Application.h"

Senku::Senku(const Transform& ownerTrans, const DecreaseTrionFunc& decreaseTrion, COLLIDER_TAG tag)
	:WeaponBase(ownerTrans, "Data/Parameter/Weapon/Grasshopper/", decreaseTrion),
	tag(tag),
	cutId(-1)
{
}

void Senku::Load(void)
{
#pragma region コライダーの設定

	AddCollider(new BoxCollider(tag, Vector3(700.0f, 5.0f, 5.0f)));

	// 物理ボディで飛ばす（重力はEnablePhysicsの時点で切れている）
	EnablePhysics();
	SetContactResponseEnabled(false);

	// 斬撃の見た目（子アクターとして持つ）
	slashEffect = new SenkuSlash();
	AddChildActor(slashEffect);

	SetIsActive(false);

	SubUpdate();

#pragma endregion
}

void Senku::OnEquip(void)
{
	SetIsDraw(false);
	SetJudgeFlg(false);
}

void Senku::OnUnequip(void)
{
	SetIsDraw(false);
	SetJudgeFlg(false);
}

void Senku::On(void)
{
	// OnEquip で描画・判定が切られるので、その後で入れ直す
	SetIsActive(true);
	SetIsDraw(true);
	SetJudgeFlg(true);

	// 飛んでいる最中に呼ばれても、切断の状態は作り直さない(Fireで作り直している)
	if (state != STATE::Flying)
	{
		slash.Reset();
		cutId = CutRequestQueue::IssueCutId();
	}
}

void Senku::Off(void)
{
	SetIsDraw(false);
	SetJudgeFlg(false);
}

void Senku::SubInit(void)
{
}

void Senku::Fire(const Quaternion& camRot, float screenAngle)
{
	// カメラの座標系
	const Vector3 camRight = camRot.Rotate(Vector3(1.0f, 0.0f, 0.0f));
	const Vector3 camUp = camRot.Rotate(Vector3(0.0f, 1.0f, 0.0f));

	// 飛ぶ向きは、カメラの正面
	moveDir = camRot.Rotate(Vector3(0.0f, 0.0f, 1.0f)).Normalized();

	// 刃の向きは、画面上の角度を、カメラの右・上方向で表したもの
	bladeAxis = (camRight * std::cos(screenAngle) + camUp * std::sin(screenAngle)).Normalized();

	// 当たり判定の箱の向き
	Quaternion boxRot = camRot * Quaternion::FromRotationZ(screenAngle);
	// 座標系の違いで回る向きが逆になる場合は、反対向きに回す
	if (std::abs(boxRot.Rotate(Vector3(1.0f, 0.0f, 0.0f)).Dot(bladeAxis)) < 0.99f)
	{
		boxRot = camRot * Quaternion::FromRotationZ(-screenAngle);
	}
	trans.SetRotation(boxRot);

	state = STATE::Flying;
	lifeLeft = lifeFrames;

	hitEffectDone = false;

	// トリオン消費
	UseTrion(BattleParameter::Get("SenkuCost"));

	// 一振りごとに切断の状態を作り直す
	slash.Reset();
	cutId = CutRequestQueue::IssueCutId();
	UpdateBlade();

	// 飛んでいる間だけ見せて、当たり判定を有効にする
	SetIsDraw(true);
	SetJudgeFlg(true);

	// 撃った瞬間に速度を与える
	PhysicsBody* body = GetPhysicsBody();
	if (body != nullptr) { body->SetVelocity(moveDir * SPEED); }

	// 斬撃の見た目を出す
	if (slashEffect != nullptr) { slashEffect->Emit(trans.pos, moveDir, bladeAxis, lifeFrames / 60.0f); }
}

void Senku::OnCollision(COLLIDER_TAG ownTag, const ColliderBase& other, const CollisionResult& result)
{
	// 斬れるのは、切断対象と、一度切り離された断片
	if (other.GetTag() != COLLIDER_TAG::Mannequin && other.GetTag() != COLLIDER_TAG::Fragment) { return; }
	CuttableActor* target = dynamic_cast<CuttableActor*>(other.GetActor());
	if (target == nullptr) { return; }
	// この一振りで切った相手は除く
	if (target->GetLastCutId() == cutId) { return; }

	CutPlane plane;
	// 突き・停止中は見送る
	if (!slash.GetPlane(plane)) { return; }
	// 法線側が残り、反対側が飛ぶ。刃の向きで法線が反転して
	// 残る側が入れ替わらないよう、上側が飛ぶ向きに揃える
	const Vector3 ref = Vector3(0.0f, 1.0f, 0.0f) + moveDir.Cross(bladeAxis) * 0.25f;
	if (plane.normal.Dot(ref) > 0.0f) { plane.normal = plane.normal * -1.0f; }
	// リクエストをキューに追加する
	CutRequestQueue::Push(target, plane, cutId, moveDir);

	// ヒット演出
	if (!hitEffectDone)
	{
		hitEffectDone = true;
		TimeScale::GetIns().HitStop(4);
		CurrentCamera::Get().Shake(18.0f, 10);
		if (slashEffect != nullptr) { slashEffect->Hit(); }
	}
}

void Senku::UpdateBlade(void)
{
	// 刃は bladeAxis の向きに伸びる線
	slash.Update(trans.pos - bladeAxis * BLADE_HALF, trans.pos + bladeAxis * BLADE_HALF);
}

void Senku::Finish(void)
{
	state = STATE::Hold;

	// 斬撃の見た目を消す
	if (slashEffect != nullptr) { slashEffect->Stop(); }

	// 飛行中の速度が残らないようにする
	PhysicsBody* body = GetPhysicsBody();
	if (body != nullptr) { body->SetVelocity(Vector3(0.0f)); }

	SetIsDraw(false);
	SetJudgeFlg(false);
}

void Senku::SubUpdate(void)
{
	// 飛んでいる間は、持ち主には付いて回らず直進する
	if (state == STATE::Flying) {

		// 寿命が切れたら消す
		lifeLeft -= TimeScale::Get();
		if (lifeLeft <= 0.0f) { Finish(); return; }

		// 斬撃の見た目を、いまの位置に合わせる
		if (slashEffect != nullptr) { slashEffect->Follow(trans.pos); }

		// 切断面の元になる刃の位置を更新する
		UpdateBlade();

		// 発射した向きのまま、速度を保って進む
		PhysicsBody* body = GetPhysicsBody();
		if (body != nullptr) { body->SetVelocity(moveDir * SPEED); }
		return;
	}
	// 骨の位置は、持ち主の最新の行列を反映してから取る
	MV1SetMatrix(ownerTrans.model, ownerTrans.GetWorldMatrix());

	const int frameIndex = MV1SearchFrame(ownerTrans.model, "mixamorig:Spine2");

	// 骨が見つからないときは、持ち主の座標から胴のあたりを代用する
	const Vector3 framePos = frameIndex < 0
		? ownerTrans.pos + Vector3(0.0f, 120.0f, 0.0f)
		: Vector3(MV1GetFramePosition(ownerTrans.model, frameIndex));

	// オーナーの前方向
	const Vector3 forward = ownerTrans.VTrans(Vector3(0.0f, 0.0f, 1.0f));

	// 座標
	trans.pos = framePos + ownerTrans.VTrans(Offset) + forward * 80.0f;

	// 向きも持ち主に合わせる
	trans.rotation = ownerTrans.rotation;
}

void Senku::SubDraw(void)
{
}

void Senku::SubRelease(void)
{
}
