#pragma once

#include "../../Common/Effect/FireSmoke/FireSmoke.h"

class Stage;

// ボス戦の時だけ、街を燃えているように見せる
// ・ビルの屋上から煙・火・火の粉を出す
// ・空を暗い赤にして、もやをオレンジ色にする
// ・Start を呼ぶと、少しずつ濃くなる(ステージの形や当たり判定は変えない)
class BossAtmosphere
{
public:

	// 調整値
	struct Param
	{
		// 乱数の種(同じなら、毎回同じビルから煙が出る)
		unsigned int seed = 4242;

		// 煙・火を出すビルの割合(0～1)
		float smokeRate = 0.35f;
		float fireRate = 0.2f;

		// 始まってから、一番濃くなるまでの時間(秒)
		float fadeSeconds = 4.0f;

		// もやの色と、始まる距離・完全にかすむ距離(cm)
		int fogColor[3] = { 105, 52, 30 };
		float fogStart = 1500.0f;
		float fogEnd = 9000.0f;

		// 空に重ねる色(上の方 / 地平線のあたり)と、その濃さ(0～1)
		int skyTop[3] = { 20, 12, 18 };
		int skyBottom[3] = { 150, 66, 30 };
		float skyAlpha = 0.85f;

		// 煙・火・火の粉(大きさや速さは、ビルの平均の高さに対する割合)
		FireSmoke::Param particle;
	};

	explicit BossAtmosphere(const Param& param = Param());
	~BossAtmosphere() = default;

	// ステージのビルから、煙や火を出す場所を決める(ビルを作り終えた後に呼ぶ)
	void Init(const Stage* stage);

	// ボス戦が始まった時に呼ぶ(ここから少しずつ濃くなる)
	void Start(void);

	// 濃さを進め、煙や火を動かし、もやの色を変える
	void Update(void);

	// 空に色を重ねる(スカイボックスを描いた後、ステージを描く前に呼ぶ)
	void DrawSky(void) const;

	// 煙や火を描く(半透明なので、不透明なものを描いた後に呼ぶ)
	void DrawEffect(void);

	// 解放(もやの設定を元に戻す)
	void Release(void);

private:

	// 調整値
	Param param;

	// 煙・火・火の粉
	FireSmoke fireSmoke;

	// 始まったか
	bool active;

	// 今の濃さ(0～1)
	float strength;

	// もやの元の設定(終わった時に戻す)
	bool fogSaved;
	int baseFogEnable;
	int baseFogColor[3];
	float baseFogStart;
	float baseFogEnd;
};
