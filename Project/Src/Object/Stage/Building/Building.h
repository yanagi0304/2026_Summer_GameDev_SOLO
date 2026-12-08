#pragma once
#include "../../Common/CuttableActor/CuttableActor.h"

#include "../../../Common/Vector3.h"

// ステージに建つビル(斬れる。動かない)
class Building :
    public CuttableActor
{
public:
    /// <summary>
    /// コンストラクタ
    /// </summary>
    /// <param name="sourceMesh">ビル1棟の形(モデルの座標)</param>
    /// <param name="modelHandle">テクスチャを借りるモデル(このアクターより長く残しておく)</param>
    /// <param name="basePos">モデルの原点を置く場所</param>
    /// <param name="scale">大きさ</param>
    Building(const CutMesh& sourceMesh, int modelHandle, const Vector3& basePos, const Vector3& scale);
    ~Building()override = default;

    void Load(void) override;
    void SubInit(void) override;

private:

    // Loadで取り込むまでの元の形
    CutMesh sourceMesh;

    // テクスチャを借りるモデル(所有はステージ)
    const int modelHandle;

    // 配置の基準位置と大きさ
    const Vector3 basePos;
    const Vector3 baseScale;

    // モデルの原点から、この形の中心までのずれ
    Vector3 centerOffset;
};
