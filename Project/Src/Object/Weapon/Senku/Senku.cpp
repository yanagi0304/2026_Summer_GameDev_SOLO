#include "Senku.h"
#include <DxLib.h>
#include <cmath>
#include "../../Common/Collider/BoxCollider.h"
#include "../../Common/PhysicsBody/PhysicsBody.h"
#include "../../../Manager/TimeScale/TimeScale.h"
#include "../../Common/Effect/SenkuSlash/SenkuSlash.h"
#include "../../Mannequin/Mannequin.h"
#include "../../Common/MeshSlicer/CutRequestQueue.h"

Senku::Senku(const Transform& ownerTrans, const DecreaseTrionFunc& decreaseTrion)
	:WeaponBase(ownerTrans, "Data/Parameter/Weapon/Grasshopper/", decreaseTrion),
	cutId(-1)
{
}

void Senku::Load(void)
{
#pragma region コライダーの設定

	AddCollider(new BoxCollider(COLLIDER_TAG::Senku, Vector3(700.0f, 5.0f, 5.0f)));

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
	// 更新を有効にする(WeaponBase::Update は有効でないと動かない)。
	// OnEquip で描画・判定が切られるので、その後で入れ直す
	SetIsActive(true);
	SetIsDraw(true);
	SetJudgeFlg(true);

	slash.Reset();
	cutId = CutRequestQueue::IssueCutId();   // 一振りごとに新しいID
}

void Senku::Off(void)
{
	SetIsDraw(false);
	SetJudgeFlg(false);
}

void Senku::SubInit(void)
{
}

void Senku::Fire(const Vector3& dir)
{
	// 向きが0に近いときは、いまの向きのまま飛ばす
	if (dir.LengthSq() > 1.0e-6f) { moveDir = dir.Normalized(); }

	state = STATE::Flying;
	lifeLeft = LIFE_FRAMES;

	// 一振りごとに切断の状態を作り直す(最初の位置を記録しておく)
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
	if (slashEffect != nullptr) { slashEffect->Emit(trans.pos, moveDir, LIFE_FRAMES / 60.0f); }
}

void Senku::OnCollision(COLLIDER_TAG ownTag, const ColliderBase& other, const CollisionResult& result)
{
	if (other.GetTag() != COLLIDER_TAG::Mannequin) { return; }
	CuttableActor* target = dynamic_cast<CuttableActor*>(other.GetActor());
	if (target == nullptr) { return; }
	// この一振りで切った相手は除く
	if (target->GetLastCutId() == cutId) { return; }

	CutPlane plane;
	// 突き・停止中は見送る
	if (!slash.GetPlane(plane)) { return; }
	// リクエストをキューに追加する
	CutRequestQueue::Push(target, plane, cutId);
}

void Senku::UpdateBlade(void)
{
	// 刃は、進む向きに対して左右に伸びる線(見た目の帯と同じ向き)
	const Vector3 up = std::abs(moveDir.y) < 0.99f ? Vector3(0.0f, 1.0f, 0.0f) : Vector3(1.0f, 0.0f, 0.0f);
	const Vector3 right = up.Cross(moveDir).Normalized();

	slash.Update(trans.pos - right * BLADE_HALF, trans.pos + right * BLADE_HALF);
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

		// 切断面の元になる刃の位置を更新する(これがないと切れない)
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

	// 座標(オフセットも持ち主の向きに合わせて回す)
	trans.pos = framePos + ownerTrans.VTrans(Offset) + forward * 80.0f;

	// 向きも持ち主に合わせる(当たり判定の箱が持ち主の正面を向くように)
	trans.rotation = ownerTrans.rotation;
}

void Senku::SubDraw(void)
{
}

void Senku::SubRelease(void)
{
}
