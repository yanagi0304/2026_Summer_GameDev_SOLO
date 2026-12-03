#pragma once
#include "../WeaponBase.h"
#include "../../Common/AnimationController/CharacterAnimeTypeDefine.h"

class Senku :
    public WeaponBase
{
public:

    Senku(const Transform& ownerTrans, const DecreaseTrionFunc& decreaseTrion = nullptr);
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

private:

    void SubInit(void) override;
    void SubUpdate(void) override;
    void SubDraw(void) override;
    void SubRelease(void) override;

#pragma region 定数

    const Vector3 Offset = Vector3(0.0f, 150.0f, 100.0f);

#pragma endregion

};

