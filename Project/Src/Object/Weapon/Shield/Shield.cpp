#include "Shield.h"

#include "../../Common/Collider/BoxCollider.h"
#include "../../../Manager/TimeScale/TimeScale.h"

Shield::Shield(const Transform& ownerTrans, const std::string& parameterPath, const DecreaseTrionFunc& decreaseTrion, COLLIDER_TAG tag)
	: WeaponBase(ownerTrans, parameterPath, decreaseTrion),
	tag(tag),
	offsetPos()
{
}

void Shield::Load(void)
{

	static int sourceModel = -1;
	if (sourceModel < 0) {
		// 複製元は非同期読み込み中だと使えないため、ここだけ同期で読む
		const int prevAsync = GetUseASyncLoadFlag();
		SetUseASyncLoadFlag(FALSE);
		sourceModel = MV1LoadModel("Data/Model/Weapon/Shield.mv1");
		SetUseASyncLoadFlag(prevAsync);
	}

	trans.Duplicate(sourceModel);

	// 動的オブジェクトとしての処理を有効にする
	SetColliderMobility(COLLIDER_MOBILITY::Movable);
	SetContactResponseEnabled(false);

	AddCollider(new BoxCollider(tag, BASE_SIZE, Vector3(0.0f, 0.0f, 0.0f)));

	// 出すまでは、更新・描画・当たり判定をオフにする
	// (当たり判定はコライダーを追加した後でないと切れない)
	SetIsActive(false);
}

void Shield::Create(const Vector3& pos, const Quaternion& rot, float side, float holdFrames)
{
	// 更新・描画・当たり判定をオンにする
	SetIsActive(true);

	remainFrames = holdFrames;

	trans.pos = pos;
	trans.SetRotation(rot);

	// 見た目と当たり判定を、指定の大きさに合わせる
	trans.scale = Vector3(BASE_SCALE * side / BASE_SIZE.x, BASE_SCALE * side / BASE_SIZE.y, BASE_SCALE);

	//for (BoxCollider* box : ColliderSerch<BoxCollider>(GetColliders(), COLLIDER_TAG::PlayerShield)) {
	//	box->SetSize(Vector3(side, side, THICKNESS));
	//}

	// 持ち主から見た相対位置
	offsetPos = pos - ownerTrans.pos;
}

void Shield::Hide(void)
{
	remainFrames = 0.0f;
	SetIsActive(false);
}

void Shield::OnEquip(void)
{
	SetIsDraw(true);
	SetJudgeFlg(true);
}

void Shield::OnUnequip(void)
{
	SetIsDraw(false);
	SetJudgeFlg(false);

}

void Shield::SubInit(void)
{
	trans.scale = Vector3(BASE_SCALE);
}

void Shield::SubUpdate(void)
{
	MV1SetOpacityRate(trans.model, 0.4f);

	// 持ち主の移動に追従する
	trans.pos = ownerTrans.pos + offsetPos;

	// 時間が切れたら消す
	remainFrames -= TimeScale::Get();
	if (remainFrames <= 0.0f) { Hide(); }
}
