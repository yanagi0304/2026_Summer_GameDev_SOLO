#include "Senku.h"
#include "../../Common/Collider/BoxCollider.h"

Senku::Senku(const Transform& ownerTrans, const DecreaseTrionFunc& decreaseTrion)
	:WeaponBase(ownerTrans, "Data/Parameter/Weapon/Grasshopper/", decreaseTrion)
{
}

void Senku::Load(void)
{
#pragma region コライダーの設定

	AddCollider(new BoxCollider(COLLIDER_TAG::Senku, Vector3(100.0f, 50.0f, 20.0f)));

	SetIsActive(false);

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
	SetIsDraw(true);
	SetJudgeFlg(true);
}

void Senku::Off(void)
{
}

void Senku::SubInit(void)
{
}

void Senku::SubUpdate(void)
{
	if (!GetJudgeFlg()) { return; }
	// 体の向きに合わせてオフセットを回し、真正面に置く
	SetHavePos(ownerTrans.pos + ownerTrans.rotation.Rotate(Offset));

	// 判定の箱も体の向きに合わせる
	trans.SetRotation(ownerTrans.rotation);


}

void Senku::SubDraw(void)
{
}

void Senku::SubRelease(void)
{
}
