#pragma once

#include <random>
#include <vector>

// スタッフロールの背景: 戦いが終わった街の夜明け
// ・遠くに、壊れたビルの影を3段に重ねる(奥ほど空の色にかすむ。風でゆっくり横に流れる)
// ・流れの進み具合(0～1)に合わせて、赤黒い夜 → 紫 → 朝焼け → 朝 と空が変わり、最後に日が昇る
// ・始めはビルから煙と火の粉が出ていて、夜が明けるにつれて消えていく
// ・2Dで画面全体に描く(スタッフロールのブロックより先に描く)
class DawnBackground
{
public:

	// 調整値
	struct Param
	{
		// 乱数の種(同じなら、毎回同じ街の形になる)
		unsigned int seed = 1218;

		// 煙が消え始める / 消え終わる進み具合
		float smokeFadeStart = 0.15f;
		float smokeFadeEnd = 0.65f;

		// 火の粉が消え始める / 消え終わる進み具合
		float emberFadeStart = 0.05f;
		float emberFadeEnd = 0.45f;

		// 星が消え始める / 消え終わる進み具合
		float starFadeStart = 0.25f;
		float starFadeEnd = 0.6f;

		// 日が昇り始める / 昇りきる進み具合
		float sunRiseStart = 0.55f;
		float sunRiseEnd = 1.0f;

		// 太陽の横の位置(画面の幅に対する割合)と、昇りきった時の地平線からの高さ(ピクセル)
		float sunXRate = 0.72f;
		float sunHeight = 400.0f;

		// 煙が出る量(1か所あたり 個/秒)
		float smokePerSec = 1.6f;
		// 火の粉が出る量(1か所あたり 個/秒)
		float emberPerSec = 2.0f;

		// 風(ビルの影が横へ流れる速さ。手前の段の速さ ピクセル/秒)
		float windSpeed = 14.0f;
	};

	explicit DawnBackground(const Param& param = Param());
	~DawnBackground() = default;

	// 街の形とテクスチャを作る(horizonY: ビルが立つ地面の、画面での高さ)
	void Init(float horizonY);

	// 進み具合(0～1)を受け取って、煙や火の粉を動かす
	void Update(float progress);

	// 画面全体に描く
	void Draw(void) const;

	// 解放
	void Release(void);

private:

	// ビルの影1つ(座標は、段の中での横の位置。高さは地平線からのピクセル)
	struct Building
	{
		float x = 0.0f;
		float width = 0.0f;
		// 上の形(左から右へ並べた点。横は 0～1 の割合、縦は高さ)
		std::vector<float> topX;
		std::vector<float> topH;
		// アンテナ(高さ0なら無し)
		float antennaX = 0.0f;
		float antennaH = 0.0f;
	};

	// 重ねる段
	struct Layer
	{
		std::vector<Building> buildings;
		// 段の幅(この幅で横にくり返す)
		float width = 0.0f;
		// 風で流れる速さの倍率(奥ほど遅い)
		float speed = 0.0f;
		// 空の色へのかすみ具合(0～1。奥ほど大きい)
		float haze = 0.0f;
		// 今の横のずれ
		float offset = 0.0f;
	};

	// 煙や火が出る場所
	struct Emitter
	{
		int layer = 0;
		float x = 0.0f;
		float height = 0.0f;
		bool fire = false;
		float smokeAcc = 0.0f;
		float emberAcc = 0.0f;
	};

	struct Particle
	{
		int layer = 0;
		bool ember = false;
		float x = 0.0f;
		float y = 0.0f;
		float vx = 0.0f;
		float vy = 0.0f;
		float size = 0.0f;
		float grow = 0.0f;
		float life = 0.0f;
		float maxLife = 1.0f;
		float angle = 0.0f;
		float spin = 0.0f;
		float seed = 0.0f;
	};

	struct Star
	{
		float x = 0.0f;
		float y = 0.0f;
		float size = 0.0f;
		float bright = 0.0f;
		float seed = 0.0f;
	};

	// 色(0～255)
	struct Color
	{
		float r = 0.0f;
		float g = 0.0f;
		float b = 0.0f;
	};

	// 1段分のビルを作る
	Layer MakeLayer(float minHeight, float maxHeight, float minWidth, float maxWidth, float speed, float haze);

	// 進み具合に合わせた、空の上の色 / 地平線の色
	void GetSkyColor(Color& top, Color& bottom) const;

	// 空・星・太陽・ビル・煙を描く
	void DrawSky(void) const;
	void DrawStars(void) const;
	void DrawSun(void) const;
	void DrawLayer(int index) const;
	void DrawParticles(int layer) const;

	// 1棟を、横の位置 screenX に描く
	void DrawBuilding(const Building& building, float screenX, unsigned int color, int rimColor, float rimAlpha) const;

	// 段の中の横の位置を、画面の横の位置にする(くり返しのうち、画面に近い方)
	float ToScreenX(const Layer& layer, float x) const;

	// min～max のランダムな値
	float Rand(float min, float max);

	// 調整値
	Param param;

	std::mt19937 random;

	// ビルが立つ地面の、画面での高さ
	float horizonY;

	// 進み具合(0～1)と、経過時間(秒)
	float progress;
	float time;

	std::vector<Layer> layers;
	std::vector<Emitter> emitters;
	std::vector<Particle> particles;
	std::vector<Star> stars;

	// テクスチャ(煙 / 光)
	int smokeTexture;
	int glowTexture;
};
