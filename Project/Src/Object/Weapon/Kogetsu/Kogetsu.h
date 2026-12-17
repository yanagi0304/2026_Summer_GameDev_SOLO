#pragma once
#include "../WeaponBase.h"
#include "../../Common/Effect/PolyDecompose/PolyDecompose.h"

#include "../../Common/AnimationController/CharacterAnimeTypeDefine.h"

#include "../../Common/MeshSlicer/SlashTracker.h"

#include "../../../Utility/Utility.h"

class CapsuleCollider;

class Kogetsu :
    public WeaponBase
{
public:


	Kogetsu();
    // baseModel: 複製元の弧月モデル(-1ならファイルから読み込む。敵を多く出す時は、複製の方が軽い)
    Kogetsu(const Transform& ownerTrans, int baseModel = -1, const DecreaseTrionFunc& decreaseTrion = nullptr);
	~Kogetsu() override = default;

    void Load(void) override;

    // 描画(生成演出中は、ポリゴン分解で描く)
    void Draw(void) override;

    // 出現演出の間は、影を落とさない
    void DrawShadow(void) override { if (spawnEffect == nullptr) { WeaponBase::DrawShadow(); } }

    int GetIdleAnimeID(void) const { return CHARACTER_ANIME::SWORD_IDLE_R; }
    int GetAttackAnimeID(void) const { return CHARACTER_ANIME::SLASH_A1; }

    void On(void) override;
    void Off(void) override;

    void OnCollision(COLLIDER_TAG ownTag, const ColliderBase& other, const CollisionResult& result)override;

    void OnEquip(void)override;
	void OnUnequip(void)override;

    //納刀中かどうかの設定
    void SetSheathed(bool sheathed) { isSheathed = sheathed; }

    // 生成演出の設定(長さ・破片の動き)を変える。シーンに追加する前に呼ぶ
    void SetSpawnParams(const PolyDecompose::Params& params) { spawnParams = params; }

    //デフォルト描画タイプの設定
    ACTOR_DRAW_TYPE DefaultDrawType(void)const override { return ACTOR_DRAW_TYPE::Alpha; }


private:

    void SubInit(void) override;
    void SubUpdate(void) override;
    void SubDraw(void) override;
	void SubRelease(void) override;

    // 右手ボーンに合わせて、座標と回転を更新する(ボーンが無ければ false)
    bool FollowBone(void);

    // 刀身の根元と先端から、斬撃の軌跡(Slash:スラッシュ=斬る)を更新する
    void UpdateSlash(void);

private:

    static constexpr float COLL_RADIUS = 10.0f;

    // 刃の向き（手のボーン基準）。逆向きなら Yonly(-1.0f) や Xonly / Zonly に変える
    static Vector3 BladeDirHand(void) { return Vector3::Xonly(1.0f); }
    static constexpr float BLADE_START = 0.0f;     // 柄の原点から刃の根本まで
    static constexpr float BLADE_LENGTH = 100.0f;   // 刃の長さ
    static constexpr float BLADE_RADIUS = 8.0f;     // 当たり判定の太さ（COLL_RADIUS は削除）
    CapsuleCollider* attackColl;                    // SphereCollider* から変更
    SlashTracker slash_;
    int cutId_ = -1;

    // 手に持つときの、手のボーンからのずらし量
    const Vector3 HAND_OFFSET = GetParameterToVector3("Init", "HandOffset");
    // 腰に付けるときの、腰のボーンからのずらし量
    const Vector3 SHEATH_OFFSET = GetParameterToVector3("Init", "SheathOffset");
    // 腰に付けるときの追加回転(Z軸まわり、度数)
    const Vector3 SHEATH_ROTATION_OFFSET = GetParameter("Init", "SheathRotationOffset");

    MATRIX weaponMatrix_;

	//納刀中かどうかのフラグ
    bool isSheathed;

    // ブレードを生成したトリオンを、もう消費したか(出撃中に1回だけ)
    bool trionUsed = false;

    // ブレード生成のトリオン消費量(Load でパラメーターから読む)
    float trionCost = 0.0f;


    // 複製元のモデル(-1ならファイルから読み込む)
    int baseModel;

    // 腰に付けるときのボーン名
    static constexpr const char* WAIST_BONE_NAME = "mixamorig:Hips";

    // 腰に付けるときの追加回転
    Quaternion SheathRotation(void) const { return Quaternion::FromRotationY(Deg2Rad(SHEATH_ROTATION_OFFSET.x)); }

    // 生成演出
    PolyDecompose* spawnEffect = nullptr;

    // 生成演出の経過フレーム
    float spawnFrame = 0.0f;

    // 生成演出の設定(初期値はPolyDecompose::Paramsの固定値)
    PolyDecompose::Params spawnParams;

};

