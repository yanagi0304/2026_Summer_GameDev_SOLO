#pragma once
#include "../WeaponBase.h"
#include "../../Common/AnimationController/CharacterAnimeTypeDefine.h"

#include <vector>

class Shield;

class AutoShield :
    public WeaponBase
{
public:
    // isEnemy: 敵が使うか(プレイヤーの弾を防ぐ)
    AutoShield(const Transform& ownerTrans, const DecreaseTrionFunc& decreaseTrion, bool isEnemy = false);
    ~AutoShield() override = default;

    void Load(void) override;

    int GetIdleAnimeID(void) const { return CHARACTER_ANIME::SWORD_IDLE_TO_SHILD_L; }
    int GetAttackAnimeID(void) const { return CHARACTER_ANIME::SLASH_A1; }

    void OnCollision(COLLIDER_TAG ownTag, const ColliderBase& other, const CollisionResult& result)override;

    //デフォルト描画タイプの設定
    ACTOR_DRAW_TYPE DefaultDrawType(void)const override { return ACTOR_DRAW_TYPE::Alpha; }

    // 板を出している最中か
    bool IsShielding(void) const;

    // 選ばれた時
    void OnEquip(void)override;
    // 外れた時
    void OnUnequip(void)override;

private:

    // 板を1枚出す必要のある範囲(複数の弾をまとめたもの)
    struct Cluster
    {
        // 含まれる弾の方向(体の中心から見た向き)
        std::vector<Vector3> dirs;
        // 板を出す方向
        Vector3 center;
        // 板の広がりの角度(ラジアン)
        float halfAngle = 0.0f;
        // 一番近い弾の、板に届くまでの距離
        float distance = 0.0f;
    };

    // 板1枚ぶんの管理情報
    struct Slot
    {
        Shield* shield = nullptr;
        // 出している方向(体の中心から見た向き)
        Vector3 dir;
        // 出している板の広がりの角度(ラジアン)
        float halfAngle = 0.0f;
    };

    void SubUpdate(void) override;

    // 重なっている板をまとめる
    void MergeClusters(void);

    // 2つの板をまとめる。大きくなりすぎる場合はまとめずにfalseを返す
    bool TryMerge(Cluster& base, const Cluster& other) const;

    // 弾を防ぐ板を選ぶ(出ている板と重なるならそれを使い、なければ空いている板を使う。なければ-1)
    int FindSlot(const Cluster& cluster, const std::vector<bool>& used) const;

    // 板を全部消す
    void HideShields(void);

    // 体の中心の座標
    Vector3 GetBodyCenter(void) const;

#pragma region 定数

    // シールドの最大表示数
    static constexpr int MAX_SHIELD_NUM = 8;

    // 検知用コライダー情報
    const Vector3 StartPos = Vector3::Yonly(35);
    const Vector3 EndPos = Vector3::Yonly(250);
    static constexpr float SENSOR_RADIUS = 300.0f;      // 弾を見つける範囲

    static constexpr float CENTER_HEIGHT = 128.0f;      // 足元から体の中心までの高さ
    static constexpr float SHIELD_RADIUS = 160.0f;      // 体の中心から板を出す距離
    static constexpr float INNER_MARGIN = 30.0f;        // 板より内側に入った弾を、まだ対象にする距離
    static constexpr float BASE_HALF_SIZE = 45.0f;      // 弾1発に出す板の、一辺の半分
    static constexpr float MAX_HALF_ANGLE_DEG = 35.0f;  // まとめた板の広がりの上限(度)

    static constexpr float HOLD_FRAMES = 45.0f;         // 弾がなくなってから、板が消えるまでのフレーム数
    static constexpr float TRION_COST = 5.0f;           // 板を新しく出すたびに使うトリオン

#pragma endregion

    std::string parameterPath;

    // 敵が使うか
    const bool isEnemy;

    // 生成した板(解放は子アクターとして行われる)
    std::vector<Slot> slots;

    // このフレームで防ぐ弾
    std::vector<Cluster> clusters;

};
