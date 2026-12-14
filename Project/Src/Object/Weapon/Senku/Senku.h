#pragma once
#include "../WeaponBase.h"
#include "../../Common/AnimationController/CharacterAnimeTypeDefine.h"
#include "../../Common/MeshSlicer/SlashTracker.h"

class SenkuSlash;

class Senku :
    public WeaponBase
{
public:

    // tag: 当たり判定のタグ(敵が使う時は EnemySenku)
    Senku(const Transform& ownerTrans, const DecreaseTrionFunc& decreaseTrion = nullptr, COLLIDER_TAG tag = COLLIDER_TAG::Senku);
    ~Senku() override = default;
    void Load(void) override;
    int GetIdleAnimeID(void) const override { return CHARACTER_ANIME::SWORD_IDLE_R; }
	int GetAttackAnimeID(void) const override { return 0; }

    // 呼び出し時の設定
	void OnEquip(void) override;
	void OnUnequip(void) override;

    // オンオフ
	void On(void) override;
	void Off(void) override;

    // 飛ばす
    // camRot: カメラの回転（カメラの正面へ飛び、画面の右・上方向が刃の角度の基準になる）
    // screenAngle: 画面上の刃の角度（ラジアン。0=水平、π/2=垂直。上が正）
    void Fire(const Quaternion& camRot, float screenAngle);

    // 飛んでいる最中か
    bool IsFlying(void) const { return state == STATE::Flying; }

    // 一振りごとの番号(同じ一振りで何度も当たらないようにするのに使う)
    int GetCutId(void) const { return cutId; }

    // 飛んでいられる時間(フレーム)を変える
    void SetLifeFrames(float frames) { lifeFrames = frames; }

    // 飛ぶ向き
    const Vector3& GetMoveDir(void) const { return moveDir; }

    // 当たり判定
	void OnCollision(COLLIDER_TAG ownTag, const ColliderBase& other, const CollisionResult& result) override;


private:

    // 手元に付いている状態 / 飛んでいる状態
    enum class STATE { Hold, Flying };

    // 飛行を終わらせて手元に戻す
    void Finish(void);

    // 切断面の元になる刃の位置を、いまの位置に合わせて更新する
    void UpdateBlade(void);


    void SubInit(void) override;
    void SubUpdate(void) override;
    void SubDraw(void) override;
    void SubRelease(void) override;

#pragma region 定数

    const Vector3 Offset = Vector3(0.0f, 0.0f, 100.0f);

    // 飛ぶ速さ（要調整）
    static constexpr float SPEED = 120.0f;
    // 飛んでいられる時間（フレーム、要調整）
    static constexpr float LIFE_FRAMES = 15.0f;
    // 切断面を作るための刃の半分の長さ（面の向きが決まればよいので、短くてよい）
    static constexpr float BLADE_HALF = 100.0f;


#pragma endregion

#pragma region 変数

    // 当たり判定のタグ
    const COLLIDER_TAG tag;

    STATE state = STATE::Hold;
    // 飛ぶ向き
    Vector3 moveDir = Vector3::Zonly(1.0f);
    // 刃が伸びる向き（飛ぶ向きと垂直。見た目・切断面・当たり判定の箱で共通に使う）
    Vector3 bladeAxis = Vector3(1.0f, 0.0f, 0.0f);

    // この一振りで、ヒット演出を出したか(1回だけ出す)
    bool hitEffectDone = false;
    float lifeLeft = 0.0f;

    // 飛んでいられる時間(フレーム)
    float lifeFrames = LIFE_FRAMES;

    // 斬撃の見た目（頂点シェーダーで描く。子アクターとして持つ）
    SenkuSlash* slashEffect = nullptr;

    SlashTracker slash;
    int cutId;

#pragma endregion

};

