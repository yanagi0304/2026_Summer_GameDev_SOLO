#pragma once
#include <functional>
#include "../WeaponBase.h"

#include "../../Common/AnimationController/CharacterAnimeTypeDefine.h"

class Grasshopper :
    public WeaponBase
{

public:
    Grasshopper(const Transform& ownerTrans, const std::function<void(bool)>& onLaunchedPlayer, const DecreaseTrionFunc& decreaseTrion = nullptr);
    ~Grasshopper() override = default;

    void Load(void) override;

    int GetIdleAnimeID(void) const { return CHARACTER_ANIME::IDLE; }
    int GetAttackAnimeID(void) const { return CHARACTER_ANIME::SLASH_A1; }

    void OnCollision(COLLIDER_TAG ownTag, const ColliderBase& other, const CollisionResult& result)override;

    // 半透明の板なので、影を落とさない
    void DrawShadow(void) override {}

    void OnEquip(void)override;
	void OnUnequip(void)override;

    //デフォルト描画タイプの設定
    ACTOR_DRAW_TYPE DefaultDrawType(void)const override { return ACTOR_DRAW_TYPE::Alpha; }

    // プレイヤーの入力で操作するか(敵が使う時はfalseにして、Placeで出す)
    void SetUserControl(bool value) { userControl_ = value; }

    // 持ち主の足元に出す
    // tilt: 傾ける方向(ワールド。x, z だけ使う。長さ1で一番傾き、0なら真上へ飛ぶ)
    void Place(const Vector3& tilt);

    // 持ち主の足元に、指定した方向へ傾けて出す(tiltDeg: 真上からの角度。大きいほど低く速く飛ぶ)
    void PlaceToward(const Vector3& dir, float tiltDeg);

    // 消す
    void Hide(void);

    // 踏んだ相手を飛ばす速度
    Vector3 GetLaunchVelocity(void) const;

private:

    //武器生成
    void Create(void);

    // プレイヤーの入力で操作するか
    bool userControl_ = true;

    // 踏んだ相手を飛ばす速さ
    static constexpr float LAUNCH_SPEED = 40.0f;
    //入力方向取得
    Vector3 InputVec(void) const;

    void SubInit(void) override;
    void SubUpdate(void) override;
    void SubDraw(void) override;
    void SubRelease(void) override;

private:

    MATRIX weaponMatrix_;

    //生成時の傾き
    MATRIX rotationMat;

    float tiltPitch_;   // 現在のピッチ角(ラジアン)
    float tiltRoll_;   // 現在のロール角(ラジアン)

#pragma region 受け取り参照
    // プレイヤーを打ち上げたときに呼ぶ(引数: 真上に打ち上げたか)
    std::function<void(bool)> onLaunchedPlayer;
#pragma endregion

};

