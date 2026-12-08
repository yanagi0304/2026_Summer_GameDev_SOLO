#include "Building.h"

#include <utility>

#include "../../../pch.h"

Building::Building(const CutMesh& sourceMesh, int modelHandle, const Vector3& basePos, const Vector3& scale)
	// 斬撃と弾が当たる対象として、切断対象のタグを使う
	:CuttableActor(COLLIDER_TAG::Mannequin, false),
	sourceMesh(sourceMesh),
	modelHandle(modelHandle),
	basePos(basePos),
	baseScale(scale),
	centerOffset()
{
}

void Building::Load(void)
{
	// 切断用のMeshColliderを生成して登録する
	CuttableActor::Load();

	// 形とテクスチャを取り込む
	centerOffset = SetSourceMesh(std::move(sourceMesh));
	SetTexturesFromModel(modelHandle);

	// 当たり判定による押し出しを有効にする
	SetContactResponseEnabled(true);

	// 動かないようにする
	GetPhysicsBody()->SetRestitution(0.0f);
	GetPhysicsBody()->SetGravityEnabled(false);
	GetPhysicsBody()->SetMode(PhysicsBody::MotionMode::Kinematic);
	SetColliderMobility(COLLIDER_MOBILITY::Static);
}

void Building::SubInit(void)
{
	trans.scale = baseScale;

	// 形を中心へずらした分を足し戻して、見た目の位置を元のモデルに合わせる
	trans.pos = basePos + Vector3(
		centerOffset.x * baseScale.x,
		centerOffset.y * baseScale.y,
		centerOffset.z * baseScale.z);
}
