#include "DawnBackground.h"

#include <algorithm>
#include <cmath>

#include "../../pch.h"

#include "../../Application/Application.h"

#include "../Common/Effect/FireSmoke/FireSmoke.h"

namespace
{
	// 1フレームの時間(秒)
	constexpr float FRAME_TIME = 1.0f / 60.0f;

	// 段の数(奥 / 真ん中 / 手前)
	constexpr int LAYER_NUM = 3;

	// 段ごとの、煙や火の粉の大きさの倍率(奥ほど小さい)
	constexpr float LAYER_SCALE[LAYER_NUM] = { 0.5f, 0.75f, 1.0f };

	// 段の幅(画面の幅に対する割合。この幅で横にくり返す)
	constexpr float LAYER_WIDTH_RATE = 1.6f;

	// 星の数
	constexpr int STAR_NUM = 140;

	// テクスチャの大きさ(煙 / 光)
	constexpr int SMOKE_TEXTURE_SIZE = 128;
	constexpr int GLOW_TEXTURE_SIZE = 64;

	// 空の色の移り変わり(進み具合 / 上の色 / 地平線の色)
	// 赤黒い夜 → 紫の夜明け前 → 朝焼け → 朝
	struct SkyKey { float at; float top[3]; float bottom[3]; };
	constexpr SkyKey SKY_KEYS[] = {
		{ 0.0f,  {   8.0f,   5.0f,  12.0f }, {  96.0f,  30.0f,  18.0f } },
		{ 0.4f,  {  20.0f,  14.0f,  42.0f }, { 110.0f,  48.0f,  74.0f } },
		{ 0.7f,  {  42.0f,  58.0f, 112.0f }, { 236.0f, 128.0f,  78.0f } },
		{ 1.0f,  {  62.0f, 104.0f, 165.0f }, { 255.0f, 196.0f, 138.0f } },
	};

	// ビルの影の、一番暗い色
	constexpr float SILHOUETTE[3] = { 12.0f, 9.0f, 11.0f };

	float Saturate(float v) { return (std::min)(1.0f, (std::max)(0.0f, v)); }

	// e0～e1 の間で、なめらかに 0 から 1 へ変わる
	float SmoothStep(float e0, float e1, float x)
	{
		const float t = Saturate((x - e0) / (e1 - e0));
		return t * t * (3.0f - 2.0f * t);
	}

	float Mix(float a, float b, float t) { return a + (b - a) * t; }

	int ToInt(float v) { return static_cast<int>((std::min)(255.0f, (std::max)(0.0f, v))); }
}

DawnBackground::DawnBackground(const Param& param) :
	param(param),
	random(param.seed),
	horizonY(static_cast<float>(App::SCREEN_SIZE_Y)),
	progress(0.0f),
	time(0.0f),
	layers(),
	emitters(),
	particles(),
	stars(),
	smokeTexture(-1),
	glowTexture(-1)
{
}

void DawnBackground::Init(float horizon)
{
	random.seed(param.seed);
	horizonY = horizon;
	progress = 0.0f;
	time = 0.0f;
	layers.clear();
	emitters.clear();
	particles.clear();
	stars.clear();

	// 奥から順に、ビルの影の段を作る(高さ・幅の範囲、流れる速さ、かすみ具合)
	layers.push_back(MakeLayer(100.0f, 260.0f, 30.0f, 80.0f, 0.25f, 0.6f));
	layers.push_back(MakeLayer(150.0f, 380.0f, 50.0f, 120.0f, 0.55f, 0.33f));
	layers.push_back(MakeLayer(110.0f, 300.0f, 80.0f, 170.0f, 1.0f, 0.06f));

	// 奥と真ん中の段のいくつかのビルから、煙や火を出す
	for (int i = 0; i < 2; i++) {
		const float rate = (i == 0) ? 0.25f : 0.35f;
		for (const Building& building : layers[i].buildings) {
			if (Rand(0.0f, 1.0f) >= rate) { continue; }

			Emitter emitter;
			emitter.layer = i;
			const float at = Rand(0.3f, 0.7f);
			emitter.x = building.x + building.width * at;

			// 出る場所の高さは、屋上の線のその位置の高さ
			emitter.height = building.topH.front();
			for (size_t k = 0; k + 1 < building.topX.size(); k++) {
				if (at < building.topX[k] || at > building.topX[k + 1]) { continue; }
				const float span = building.topX[k + 1] - building.topX[k];
				const float t = span > 0.0f ? (at - building.topX[k]) / span : 0.0f;
				emitter.height = Mix(building.topH[k], building.topH[k + 1], t);
				break;
			}

			emitter.fire = Rand(0.0f, 1.0f) < 0.5f;
			emitters.push_back(emitter);
		}
	}

	// 星
	for (int i = 0; i < STAR_NUM; i++) {
		Star star;
		star.x = Rand(0.0f, static_cast<float>(App::SCREEN_SIZE_X));
		star.y = std::pow(Rand(0.0f, 1.0f), 1.5f) * horizonY * 0.7f;
		star.size = Rand(0.6f, 1.6f);
		star.bright = Rand(0.3f, 1.0f);
		star.seed = Rand(0.0f, 100.0f);
		stars.push_back(star);
	}

	// テクスチャ(煙はもくもくした形、光はまるい形)
	if (smokeTexture == -1) { smokeTexture = FireSmoke::MakeSoftTexture(SMOKE_TEXTURE_SIZE, 1.4f, 0.75f, 11u); }
	if (glowTexture == -1) { glowTexture = FireSmoke::MakeSoftTexture(GLOW_TEXTURE_SIZE, 2.2f, 0.0f, 5u); }

	// 始めから煙が立ちのぼっているように、先に進めておく
	for (int i = 0; i < 600; i++) { Update(0.0f); }
}

DawnBackground::Layer DawnBackground::MakeLayer(float minHeight, float maxHeight, float minWidth, float maxWidth, float speed, float haze)
{
	Layer layer;
	layer.width = App::SCREEN_SIZE_X * LAYER_WIDTH_RATE;
	layer.speed = speed;
	layer.haze = haze;

	float x = Rand(0.0f, minWidth);
	while (x < layer.width) {
		Building building;
		building.x = x;
		building.width = Rand(minWidth, maxWidth);
		const float h = Rand(minHeight, maxHeight);

		// 上の形: 残っている / 斜めに折れた / ギザギザに崩れた / 半分だけ崩れた
		const float kind = Rand(0.0f, 1.0f);
		if (kind < 0.28f) {
			building.topX = { 0.0f, 1.0f };
			building.topH = { h, h };
			if (Rand(0.0f, 1.0f) < 0.45f) {
				building.antennaX = Rand(0.2f, 0.8f);
				building.antennaH = Rand(15.0f, 45.0f);
			}
		}
		else if (kind < 0.58f) {
			// 斜めの傾きは、幅に対して強すぎないようにする(とげのように見えないように)
			const float low = (std::max)(h * 0.55f, h - building.width * Rand(0.25f, 0.6f));
			building.topX = { 0.0f, 1.0f };
			building.topH = (Rand(0.0f, 1.0f) < 0.5f) ? std::vector<float>{ h, low } : std::vector<float>{ low, h };
		}
		else if (kind < 0.85f) {
			// 小さな凸凹をいくつか並べる
			const int num = 3 + static_cast<int>(Rand(0.0f, 3.0f));
			const float step = building.width * 0.12f;
			building.topX.push_back(0.0f);
			building.topH.push_back(h * Rand(0.85f, 1.0f));
			for (int i = 1; i < num; i++) {
				building.topX.push_back(static_cast<float>(i) / num + Rand(-0.08f, 0.08f));
				building.topH.push_back(h - step * Rand(0.2f, 1.6f));
			}
			building.topX.push_back(1.0f);
			building.topH.push_back(h - step * Rand(0.5f, 2.0f));
		}
		else {
			const float half = Rand(0.35f, 0.65f);
			const float low = h * Rand(0.4f, 0.65f);
			building.topX = { 0.0f, half, half, 1.0f };
			building.topH = { h, h, low, low * Rand(0.85f, 1.0f) };
		}

		layer.buildings.push_back(building);

		// 少し重なったり、すき間が空いたりする
		x += building.width * Rand(0.85f, 1.35f);
	}

	return layer;
}

void DawnBackground::Update(float progressValue)
{
	progress = Saturate(progressValue);

	const float dt = FRAME_TIME;
	time += dt;

	// 風で、段ごとに横へ流す
	for (Layer& layer : layers) {
		layer.offset = std::fmod(layer.offset + param.windSpeed * layer.speed * dt, layer.width);
	}

	// 夜が明けるにつれて、煙と火の粉は減っていく
	const float smokeAmount = 1.0f - SmoothStep(param.smokeFadeStart, param.smokeFadeEnd, progress);
	const float emberAmount = 1.0f - SmoothStep(param.emberFadeStart, param.emberFadeEnd, progress);

	for (Emitter& emitter : emitters) {
		const float scale = LAYER_SCALE[emitter.layer];

		emitter.smokeAcc += param.smokePerSec * smokeAmount * dt;
		while (emitter.smokeAcc >= 1.0f) {
			emitter.smokeAcc -= 1.0f;

			Particle p;
			p.layer = emitter.layer;
			p.x = emitter.x + Rand(-6.0f, 6.0f) * scale;
			p.y = horizonY - emitter.height;
			p.size = Rand(40.0f, 70.0f) * scale;
			p.grow = Rand(16.0f, 28.0f) * scale;
			p.vx = -Rand(5.0f, 12.0f) * scale;
			p.vy = -Rand(18.0f, 30.0f) * scale;
			p.life = Rand(7.0f, 11.0f);
			p.maxLife = p.life;
			p.angle = Rand(0.0f, DX_TWO_PI_F);
			p.spin = Rand(-0.2f, 0.2f);
			particles.push_back(p);
		}

		if (!emitter.fire) { continue; }

		emitter.emberAcc += param.emberPerSec * emberAmount * dt;
		while (emitter.emberAcc >= 1.0f) {
			emitter.emberAcc -= 1.0f;

			Particle p;
			p.layer = emitter.layer;
			p.ember = true;
			p.x = emitter.x + Rand(-10.0f, 10.0f) * scale;
			p.y = horizonY - emitter.height;
			p.size = Rand(1.5f, 3.0f) * scale;
			p.vx = Rand(-14.0f, 6.0f) * scale;
			p.vy = -Rand(30.0f, 60.0f) * scale;
			p.life = Rand(2.0f, 4.0f);
			p.maxLife = p.life;
			p.seed = Rand(0.0f, 100.0f);
			particles.push_back(p);
		}
	}

	// 動かす(寿命が来たものは、最後のものと入れ替えて消す)
	for (size_t i = 0; i < particles.size();) {
		Particle& p = particles[i];
		p.life -= dt;
		if (p.life <= 0.0f) {
			p = particles.back();
			particles.pop_back();
			continue;
		}

		p.x += p.vx * dt;
		p.y += p.vy * dt;
		p.size += p.grow * dt;
		p.angle += p.spin * dt;

		if (p.ember) {
			// ふらふら揺れながら上がる
			p.x += std::sin(time * 3.0f + p.seed) * 12.0f * dt;
		}
		else {
			// 上がるほど、ゆっくりになる
			p.vy *= 0.997f;
		}
		i++;
	}
}

void DawnBackground::GetSkyColor(Color& top, Color& bottom) const
{
	constexpr int KEY_NUM = static_cast<int>(sizeof(SKY_KEYS) / sizeof(SKY_KEYS[0]));

	int index = 0;
	while (index + 2 < KEY_NUM && progress > SKY_KEYS[index + 1].at) { index++; }

	const SkyKey& a = SKY_KEYS[index];
	const SkyKey& b = SKY_KEYS[index + 1];
	const float t = SmoothStep(a.at, b.at, progress);

	top = { Mix(a.top[0], b.top[0], t), Mix(a.top[1], b.top[1], t), Mix(a.top[2], b.top[2], t) };
	bottom = { Mix(a.bottom[0], b.bottom[0], t), Mix(a.bottom[1], b.bottom[1], t), Mix(a.bottom[2], b.bottom[2], t) };
}

void DawnBackground::Draw(void) const
{
	// 光や煙は大きく引き伸ばすので、なめらかに描く(終わったら元に戻す)
	const int drawMode = GetDrawMode();
	SetDrawMode(DX_DRAWMODE_BILINEAR);

	DrawSky();
	DrawStars();
	DrawSun();

	// 奥の段から順に、その段の煙と一緒に描く
	for (int i = 0; i < static_cast<int>(layers.size()); i++) {
		DrawLayer(i);
		DrawParticles(i);
	}

	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	SetDrawBright(255, 255, 255);
	SetDrawMode(drawMode);
}

void DawnBackground::DrawSky(void) const
{
	Color top, bottom;
	GetSkyColor(top, bottom);

	// 上から地平線へ、だんだん地平線の色に近づく
	constexpr int STEP = 2;
	for (int y = 0; y < App::SCREEN_SIZE_Y; y += STEP) {
		const float t = std::pow(Saturate(y / horizonY), 1.4f);
		DrawBox(0, y, App::SCREEN_SIZE_X, y + STEP,
			GetColor(ToInt(Mix(top.r, bottom.r, t)), ToInt(Mix(top.g, bottom.g, t)), ToInt(Mix(top.b, bottom.b, t))), TRUE);
	}
}

void DawnBackground::DrawStars(void) const
{
	const float amount = 1.0f - SmoothStep(param.starFadeStart, param.starFadeEnd, progress);
	if (amount <= 0.0f) { return; }

	SetDrawBlendMode(DX_BLENDMODE_ADD, 255);
	for (const Star& star : stars) {
		// ちらちら瞬く
		const float twinkle = 0.65f + 0.35f * std::sin(time * 2.3f + star.seed);
		const int v = ToInt(255.0f * star.bright * twinkle * amount);
		DrawCircleAA(star.x, star.y, star.size, 8, GetColor(v, v, v), TRUE);
	}
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void DawnBackground::DrawSun(void) const
{
	const float rise = SmoothStep(param.sunRiseStart, param.sunRiseEnd, progress);
	if (rise <= 0.0f || glowTexture == -1) { return; }

	const float x = App::SCREEN_SIZE_X * param.sunXRate;
	const float y = horizonY + 60.0f - rise * (param.sunHeight + 60.0f);

	// まわりの光(地平線の下にあるうちから、空がぼんやり明るくなる)
	SetDrawBlendMode(DX_BLENDMODE_ADD, ToInt(200.0f * rise));
	SetDrawBright(255, 150, 80);
	DrawRotaGraphF(x, y, 900.0 / GLOW_TEXTURE_SIZE, 0.0, glowTexture, TRUE);
	SetDrawBright(255, 220, 170);
	DrawRotaGraphF(x, y, 260.0 / GLOW_TEXTURE_SIZE, 0.0, glowTexture, TRUE);
	SetDrawBright(255, 255, 255);

	// 太陽そのもの
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, ToInt(255.0f * SmoothStep(0.0f, 0.3f, rise)));
	DrawCircleAA(x, y, 46.0f, 64, GetColor(255, 238, 205), TRUE);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void DawnBackground::DrawLayer(int index) const
{
	const Layer& layer = layers[index];

	// 奥の段ほど、空の色にかすむ(地平線の色そのままだと明るすぎるので、上の色と混ぜて暗くする)
	Color top, bottom;
	GetSkyColor(top, bottom);
	const Color haze = { Mix(top.r, bottom.r, 0.5f) * 0.8f, Mix(top.g, bottom.g, 0.5f) * 0.8f, Mix(top.b, bottom.b, 0.5f) * 0.8f };
	const unsigned int color = GetColor(
		ToInt(Mix(SILHOUETTE[0], haze.r, layer.haze)),
		ToInt(Mix(SILHOUETTE[1], haze.g, layer.haze)),
		ToInt(Mix(SILHOUETTE[2], haze.b, layer.haze)));

	// 日が昇ると、屋上のふちが朝日で光る(手前の段ほど強い)
	const float rise = SmoothStep(param.sunRiseStart, param.sunRiseEnd, progress);
	const float rimAlpha = rise * (1.0f - layer.haze) * 0.9f;
	const int rimColor = static_cast<int>(GetColor(255, 170, 100));

	for (const Building& building : layer.buildings) {
		// 横にくり返すので、画面にかかる方に描く
		for (int k = -1; k <= 1; k++) {
			const float screenX = building.x - layer.offset + k * layer.width;
			if (screenX + building.width < 0.0f || screenX > App::SCREEN_SIZE_X) { continue; }
			DrawBuilding(building, screenX, color, rimColor, rimAlpha);
		}
	}
}

void DawnBackground::DrawBuilding(const Building& building, float screenX, unsigned int color, int rimColor, float rimAlpha) const
{
	const float w = building.width;

	// 屋上の線の、一番低いところまでは四角で塗る
	const float lowest = *std::min_element(building.topH.begin(), building.topH.end());
	const float baseY = horizonY - lowest;
	DrawBoxAA(screenX, baseY, screenX + w, horizonY + 2.0f, color, TRUE);

	// その上は、屋上の線に沿って三角で塗る(崩れた形になる)
	// 塗りはふちをぼかさない(ぼかすと、三角のつなぎ目に線が見える)。屋上の線だけ、なめらかな線を重ねる
	for (size_t i = 0; i + 1 < building.topX.size(); i++) {
		const float xa = screenX + building.topX[i] * w;
		const float xb = screenX + building.topX[i + 1] * w;
		const float ya = horizonY - building.topH[i];
		const float yb = horizonY - building.topH[i + 1];
		const int ixa = static_cast<int>(std::floor(xa));
		const int ixb = static_cast<int>(std::ceil(xb));
		const int iBase = static_cast<int>(std::ceil(baseY)) + 1;
		DrawTriangle(ixa, iBase, ixa, static_cast<int>(ya), ixb, static_cast<int>(yb), color, TRUE);
		DrawTriangle(ixa, iBase, ixb, static_cast<int>(yb), ixb, iBase, color, TRUE);
		DrawLineAA(xa, ya, xb, yb, color, 1.5f);
	}

	// アンテナ
	if (building.antennaH > 0.0f) {
		const float ax = screenX + building.antennaX * w;
		const float ay = horizonY - building.topH.front();
		DrawLineAA(ax, ay, ax, ay - building.antennaH, color, 2.0f);
	}

	// 屋上のふちの光
	if (rimAlpha > 0.01f) {
		SetDrawBlendMode(DX_BLENDMODE_ADD, ToInt(255.0f * rimAlpha));
		for (size_t i = 0; i + 1 < building.topX.size(); i++) {
			DrawLineAA(
				screenX + building.topX[i] * w, horizonY - building.topH[i],
				screenX + building.topX[i + 1] * w, horizonY - building.topH[i + 1],
				static_cast<unsigned int>(rimColor), 1.5f);
		}
		SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	}
}

float DawnBackground::ToScreenX(const Layer& layer, float x) const
{
	float screenX = std::fmod(x - layer.offset, layer.width);
	if (screenX < -layer.width * 0.25f) { screenX += layer.width; }
	if (screenX > layer.width * 0.75f) { screenX -= layer.width; }
	return screenX;
}

void DawnBackground::DrawParticles(int layerIndex) const
{
	if (smokeTexture == -1 || glowTexture == -1) { return; }

	const Layer& layer = layers[layerIndex];
	Color top, bottom;
	GetSkyColor(top, bottom);

	// 火の根元の光(火の粉と一緒に消えていく)
	const float emberAmount = 1.0f - SmoothStep(param.emberFadeStart, param.emberFadeEnd, progress);
	if (emberAmount > 0.0f) {
		SetDrawBright(255, 120, 50);
		for (const Emitter& emitter : emitters) {
			if (emitter.layer != layerIndex || !emitter.fire) { continue; }
			const float flicker = 0.75f + 0.25f * std::sin(time * 9.0f + emitter.x);
			SetDrawBlendMode(DX_BLENDMODE_ADD, ToInt(200.0f * emberAmount * flicker));
			const double scale = 70.0 * LAYER_SCALE[layerIndex] / GLOW_TEXTURE_SIZE;
			DrawRotaGraphF(ToScreenX(layer, emitter.x), horizonY - emitter.height, scale, 0.0, glowTexture, TRUE);
		}
	}

	for (const Particle& p : particles) {
		if (p.layer != layerIndex) { continue; }

		const float t = 1.0f - p.life / p.maxLife;
		const float x = ToScreenX(layer, p.x);

		if (p.ember) {
			const float power = (1.0f - t) * (0.6f + 0.4f * std::sin(time * 11.0f + p.seed));
			SetDrawBright(255, 160, 70);
			SetDrawBlendMode(DX_BLENDMODE_ADD, ToInt(255.0f * power));
			DrawRotaGraphF(x, p.y, p.size * 4.0 / GLOW_TEXTURE_SIZE, 0.0, glowTexture, TRUE);
			continue;
		}

		// 煙: 根元は火に照らされて赤く、上の方は空の色になじむ
		const float fade = SmoothStep(0.0f, 0.1f, t) * (1.0f - SmoothStep(0.45f, 1.0f, t));
		const float warm = (1.0f - SmoothStep(0.0f, 0.25f, t)) * emberAmount;
		const float sky = 0.25f + layer.haze * 0.5f;
		SetDrawBright(
			ToInt(Mix(Mix(48.0f, top.r, sky), 170.0f, warm * 0.6f)),
			ToInt(Mix(Mix(42.0f, top.g, sky), 80.0f, warm * 0.6f)),
			ToInt(Mix(Mix(42.0f, top.b, sky), 40.0f, warm * 0.6f)));
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, ToInt(190.0f * fade * (1.0f - layer.haze * 0.4f)));
		DrawRotaGraphF(x, p.y, p.size / SMOKE_TEXTURE_SIZE, p.angle, smokeTexture, TRUE);
	}

	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	SetDrawBright(255, 255, 255);
}

void DawnBackground::Release(void)
{
	layers.clear();
	emitters.clear();
	particles.clear();
	stars.clear();

	if (smokeTexture != -1) { DeleteGraph(smokeTexture); smokeTexture = -1; }
	if (glowTexture != -1) { DeleteGraph(glowTexture); glowTexture = -1; }
}

float DawnBackground::Rand(float min, float max)
{
	std::uniform_real_distribution<float> dist(min, max);
	return dist(random);
}
