#pragma once
#include "../WeaponBase.h"

#include "../../Common/AnimationController/CharacterAnimeTypeDefine.h"

class BoxCollider;

// シールドの板1枚。位置・向き・大きさはAutoShieldが決める
class Shield :
    public WeaponBase
{
public:

    Shield(const Transform& ownerTrans, const std::string& parameterPath, const DecreaseTrionFunc& decreaseTrion = nullptr, COLLIDER_TAG tag = COLLIDER_TAG::PlayerShield);
    ~Shield() override = default;

    void Load(void) override;

    int GetIdleAnimeID(void) const { return CHARACTER_ANIME::SWORD_IDLE_TO_SHILD_L; }
    int GetAttackAnimeID(void) const { return CHARACTER_ANIME::SLASH_A1; }

    // 指定した位置・向き・一辺の長さで出す(holdFramesの間、出し続ける。もう一度呼ぶと延長される)
    void Create(const Vector3& pos, const Quaternion& rot, float side, float holdFrames);

    // すぐに消す
    void Hide(void);

    // 出ている最中か
    bool IsAlive(void) const { return remainFrames > 0.0f; }

    //デフォルト描画タイプの設定
    ACTOR_DRAW_TYPE DefaultDrawType(void)const override { return ACTOR_DRAW_TYPE::Alpha; }

    // 半透明の板なので、影を落とさない
    void DrawShadow(void) override {}

    // 最初と最後の処理
    void OnEquip(void)override;
    void OnUnequip(void)override;

private:

    void SubInit(void) override;
    void SubUpdate(void) override;

private:

    // 当たり判定の厚み(薄いと、移動中に弾がすり抜ける)
    static constexpr float THICKNESS = 20.0f;

    // モデルの基準の拡大率
    const float BASE_SCALE = GetParameter("Init", "scale");

    // 基準の拡大率のときの、板の大きさ
    const Vector3 BASE_SIZE = GetParameterToVector3("Collider", "Size");

    // 当たり判定(所有はActorBase側)
    BoxCollider* collider = nullptr;

    // 板のタグ(プレイヤーの板か、敵の板か)
    const COLLIDER_TAG tag;

    // 持ち主から見た相対位置
    Vector3 offsetPos;

    // 消えるまでの残りフレーム数
    float remainFrames = 0.0f;
};
