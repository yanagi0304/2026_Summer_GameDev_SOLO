#include "WeaponBase.h"

#include "../Common/AnimationController/AnimationController.h"

WeaponBase::WeaponBase(const Transform& ownerTrans, const DecreaseTrionFunc& decreaseTrion)
	:
	ownerTrans(ownerTrans),
	decreaseTrion(decreaseTrion),
	anime(nullptr),
	isActive(false)
{
}

WeaponBase::WeaponBase(const Transform& ownerTrans, const std::string& parameterPath, const DecreaseTrionFunc& decreaseTrion)
	:
	ActorBase(parameterPath),
	ownerTrans(ownerTrans),
	decreaseTrion(decreaseTrion),
	anime(nullptr),
	isActive(false)
{
}

void WeaponBase::BaseUpdate(void)
{
	// アニメーション更新
	if (anime) { anime->Update(); }
}

void WeaponBase::BaseRelease(void)
{
	// アニメーションコントローラーの解放（使われていたら）
	if (anime) {
		anime->Release();
		delete anime;
		anime = nullptr;
	}
}

#pragma region アニメーションコントローラー

void WeaponBase::CreateAnimationController(void) { if (anime == nullptr) anime = new AnimationController(trans.model); }

void WeaponBase::AddInFbxAnimation(int inFbxMaxIndex, float speed, const bool* const loop)
{
	for (int index = 0; index < inFbxMaxIndex; index++) {
		anime->AddInFbx(index, speed, (loop != nullptr) ? loop[index] : true, index);
	}
}

void WeaponBase::AddInFbxAnimation(int inFbxMaxIndex, const float* const speed, const bool* const loop)
{
	for (int index = 0; index < inFbxMaxIndex; index++) {
		anime->AddInFbx(index, speed[index], (loop != nullptr) ? loop[index] : true, index);
	}
}

void WeaponBase::AddAnimation(int index, float speed, bool loop, const char* filePath)
{
	anime->Add(index, speed, loop, filePath);
}

void WeaponBase::AnimePlay(int type, signed char loop)
{
	anime->Play(type, loop);
}

bool WeaponBase::IsAnimeEnd(void) const { return anime->IsAnimEnd(); }

float WeaponBase::GetAnimeRatio(void) const { return anime->GetAnimeRatio(); }

float WeaponBase::GetAnimeTotalTime(void) const { return anime->GetAnimeTotalTime(); }

int WeaponBase::GetAnimePlayType(void)const { return anime->GetAnimePlayType(); }

float WeaponBase::GetAnimeStep(void)const { return anime->GetAnimeStep(); }

void WeaponBase::SetAnimeStep(float step) { anime->SetAnimeStep(step); }

#pragma endregion

const char* WeaponBase::GetHandBoneName(void) const
{
	return hand == HAND::Left ? "mixamorig:LeftHand" : "mixamorig:RightHand";
}

bool WeaponBase::GetOwnerBonePos(const char* boneName, Vector3& out) const
{
	// 持ち主の最新の姿勢でボーンの位置を取る
	MV1SetMatrix(ownerTrans.model, ownerTrans.GetWorldMatrix());

	const int frameIndex = MV1SearchFrame(ownerTrans.model, boneName);
	if (frameIndex < 0) { return false; }

	out = Vector3(MV1GetFramePosition(ownerTrans.model, frameIndex));
	return true;
}

Vector3 WeaponBase::GetHandPos(void) const
{
	Vector3 pos;
	if (GetOwnerBonePos(GetHandBoneName(), pos)) { return pos; }

	// ボーンが見つからないときは、持ち主の座標から手の位置あたりを代用する
	return ownerTrans.pos + ownerTrans.rotation.Rotate(Vector3(80.0f * HandSide(), 160.0f, 0.0f));
}

Vector3 WeaponBase::GetMuzzlePos(void) const
{
	Vector3 pos;
	const char* fingerBone = hand == HAND::Left ? "mixamorig:LeftHandIndex2" : "mixamorig:RightHandIndex2";
	if (GetOwnerBonePos(fingerBone, pos)) { return pos; }

	return GetHandPos();
}