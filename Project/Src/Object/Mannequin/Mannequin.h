#pragma once
#include "../Common/CuttableActor/CuttableActor.h"

#include "../../Common/Vector3.h"

class WeaponBase;

class Mannequin :
    public CuttableActor
{
public:
    // sourceMesh: 切る対象の形（モデルの座標）。modelHandle: テクスチャを借りるモデル
    Mannequin(const Vector3& pos, bool AttackFlg, const Vector3& targetPos, const CutMesh& sourceMesh, int modelHandle);
    ~Mannequin() = default;
    void Load(void) override;
    void SubInit(void) override;
    void SubUpdate(void)override;

    void OnCollision(COLLIDER_TAG ownTag, const ColliderBase& other, const CollisionResult& result)override;

private:

    WeaponBase* weapon;
    const Vector3& targetPos;

    // 配置の基準位置（モデルの原点を置く場所）
    const Vector3 basePos;

    // Loadで取り込むまでの元の形
    CutMesh sourceMesh;

    // モデルの原点から、この形の中心までのずれ
    Vector3 centerOffset;

    // テクスチャを借りるモデル（所有はMannequinManager）
    const int modelHandle;

    // 向く速さ(1フレームで目標の向きへ寄せる割合。大きいほど素早く向く)
    static constexpr float TURN_RATE = 0.1f;

    // モデルの正面の補正角度(ラジアン)
    // モデルがターゲットの反対を向く場合は 3.14159265f(π) にする
    static constexpr float MODEL_FORWARD_OFFSET = 0.0f;

    //ターゲットの方向を向く
	void TargetLookAt(void);
};
