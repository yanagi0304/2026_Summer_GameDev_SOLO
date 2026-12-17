#include "FireSmoke.h"

#include <algorithm>
#include <cmath>

#include "../../../../pch.h"

namespace
{
	float Saturate(float v) { return (std::min)(1.0f, (std::max)(0.0f, v)); }

	// e0～e1 の間で、なめらかに 0 から 1 へ変わる
	float SmoothStep(float e0, float e1, float x)
	{
		const float t = Saturate((x - e0) / (e1 - e0));
		return t * t * (3.0f - 2.0f * t);
	}

	float Mix(float a, float b, float t) { return a + (b - a) * t; }

	// 格子の点ごとの、0～1 の乱数
	float Hash(int x, int y, unsigned int seed)
	{
		unsigned int h = static_cast<unsigned int>(x) * 374761393u + static_cast<unsigned int>(y) * 668265263u + seed * 2246822519u;
		h = (h ^ (h >> 13)) * 1274126177u;
		return static_cast<float>((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
	}

	// なめらかにつながる、0～1 のノイズ
	float ValueNoise(float x, float y, unsigned int seed)
	{
		const int ix = static_cast<int>(std::floor(x));
		const int iy = static_cast<int>(std::floor(y));
		const float fx = SmoothStep(0.0f, 1.0f, x - ix);
		const float fy = SmoothStep(0.0f, 1.0f, y - iy);
		const float a = Mix(Hash(ix, iy, seed), Hash(ix + 1, iy, seed), fx);
		const float b = Mix(Hash(ix, iy + 1, seed), Hash(ix + 1, iy + 1, seed), fx);
		return Mix(a, b, fy);
	}
}

FireSmoke::FireSmoke(const Param& param) :
	param(param),
	random(1u),
	unit(1.0f),
	strength(1.0f),
	time(0.0f),
	emitters(),
	particles(),
	sorted(),
	smokeTexture(-1),
	glowTexture(-1)
{
}

void FireSmoke::Init(float unitLength, unsigned int seed)
{
	unit = (std::max)(1.0f, unitLength);
	random.seed(seed);
	particles.clear();
	time = 0.0f;

	// 煙はもくもくした形、光はまるい形
	if (smokeTexture == -1) { smokeTexture = MakeSoftTexture(128, 1.4f, 0.75f, 7u); }
	if (glowTexture == -1) { glowTexture = MakeSoftTexture(64, 2.2f, 0.0f, 3u); }
}

void FireSmoke::AddEmitter(const Vector3& pos, float radius, bool fire, float power)
{
	Emitter emitter;
	emitter.pos = pos;
	emitter.radius = radius;
	emitter.fire = fire;
	emitter.power = power;
	emitters.push_back(emitter);
}

void FireSmoke::Update(float dt)
{
	if (dt <= 0.0f) { return; }

	time += dt;

	// 出す
	for (Emitter& emitter : emitters) {
		const float rate = emitter.power * strength * dt;

		emitter.smokeAcc += param.smokeSpawnPerSec * rate;
		while (emitter.smokeAcc >= 1.0f) { emitter.smokeAcc -= 1.0f; Spawn(PARTICLE::Smoke, emitter); }

		if (!emitter.fire) { continue; }

		emitter.fireAcc += param.fireSpawnPerSec * rate;
		while (emitter.fireAcc >= 1.0f) { emitter.fireAcc -= 1.0f; Spawn(PARTICLE::Fire, emitter); }

		emitter.emberAcc += param.emberSpawnPerSec * rate;
		while (emitter.emberAcc >= 1.0f) { emitter.emberAcc -= 1.0f; Spawn(PARTICLE::Ember, emitter); }
	}

	// 動かす(寿命が来たものは、最後のものと入れ替えて消す)
	const float slow = std::pow(0.998f, dt * 60.0f);
	for (size_t i = 0; i < particles.size();) {
		Particle& p = particles[i];
		p.life -= dt;
		if (p.life <= 0.0f) {
			p = particles.back();
			particles.pop_back();
			continue;
		}

		p.pos += p.vel * dt;
		p.size = (std::max)(0.0f, p.size + p.grow * dt);
		p.angle += p.spin * dt;

		if (p.kind == PARTICLE::Smoke) {
			// 上がるほど、ゆっくりになる
			p.vel.y *= slow;
		}
		else if (p.kind == PARTICLE::Ember) {
			// ふらふら揺れながら上がる
			p.pos.x += std::sin(time * 2.7f + p.seed) * unit * 0.02f * dt;
			p.pos.z += std::cos(time * 2.1f + p.seed) * unit * 0.02f * dt;
		}
		i++;
	}
}

void FireSmoke::Spawn(PARTICLE kind, const Emitter& emitter)
{
	if (static_cast<int>(particles.size()) >= param.particleMax) { return; }

	const float h = unit;
	const Vector3 wind(param.windX * h, 0.0f, param.windZ * h);

	Particle p;
	p.kind = kind;
	p.seed = Rand(0.0f, 100.0f);
	p.angle = Rand(0.0f, DX_TWO_PI_F);

	// 出る場所の円の中のどこか
	const float angle = Rand(0.0f, DX_TWO_PI_F);
	const float r = emitter.radius * std::sqrt(Rand(0.0f, 1.0f));
	p.pos = emitter.pos + Vector3(std::cos(angle) * r, 0.0f, std::sin(angle) * r);

	switch (kind) {
	case PARTICLE::Smoke:
		p.size = param.smokeSizeStart * h * Rand(0.7f, 1.3f) * emitter.power;
		p.grow = param.smokeSizeGrow * h * Rand(0.7f, 1.3f);
		p.vel = wind + Vector3(Rand(-0.01f, 0.01f) * h, param.smokeRiseSpeed * h * Rand(0.7f, 1.2f), Rand(-0.01f, 0.01f) * h);
		p.life = Rand(param.smokeLifeMin, param.smokeLifeMax);
		p.spin = Rand(-0.25f, 0.25f);
		p.warm = emitter.fire ? 1.0f : 0.0f;
		break;

	case PARTICLE::Fire:
		p.size = param.fireSize * h * Rand(0.6f, 1.4f) * emitter.power;
		p.life = Rand(param.fireLifeMin, param.fireLifeMax);
		p.grow = -p.size * 0.6f / p.life;
		p.vel = wind * 0.3f + Vector3(0.0f, param.fireRiseSpeed * h * Rand(0.7f, 1.3f), 0.0f);
		p.spin = Rand(-1.0f, 1.0f);
		break;

	case PARTICLE::Ember:
		p.size = param.emberSize * h * Rand(0.6f, 1.4f);
		p.vel = wind * 1.2f + Vector3(Rand(-0.03f, 0.03f) * h, param.emberRiseSpeed * h * Rand(0.6f, 1.4f), Rand(-0.03f, 0.03f) * h);
		p.life = Rand(param.emberLifeMin, param.emberLifeMax);
		break;
	}

	p.maxLife = p.life;
	particles.push_back(p);
}

void FireSmoke::Draw(void)
{
	if (smokeTexture == -1 || glowTexture == -1 || particles.empty()) { return; }

	const Vector3 cameraPos(GetCameraPosition());

	// 煙(重なりが正しく見えるよう、遠いものから描く)
	sorted.clear();
	for (const Particle& p : particles) {
		if (p.kind == PARTICLE::Smoke) { sorted.push_back(&p); }
	}
	std::sort(sorted.begin(), sorted.end(), [&](const Particle* a, const Particle* b) {
		return (a->pos - cameraPos).LengthSq() > (b->pos - cameraPos).LengthSq();
	});

	SetUseLighting(FALSE);
	SetUseZBuffer3D(TRUE);
	SetWriteZBuffer3D(FALSE);

	for (const Particle* p : sorted) {
		const float t = 1.0f - p->life / p->maxLife;
		const float fade = SmoothStep(0.0f, 0.1f, t) * (1.0f - SmoothStep(0.5f, 1.0f, t));

		// 根元は火に照らされて赤い。上がるほど黒っぽい灰色
		const float glow = p->warm * (1.0f - SmoothStep(0.0f, 0.3f, t));
		SetDrawBright(
			static_cast<int>(Mix(78.0f, 185.0f, glow)),
			static_cast<int>(Mix(68.0f, 90.0f, glow)),
			static_cast<int>(Mix(62.0f, 40.0f, glow)));
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, static_cast<int>(255.0f * param.smokeAlpha * fade));
		DrawBillboard3D(p->pos.ToVECTOR(), 0.5f, 0.5f, p->size, p->angle, smokeTexture, TRUE);
	}

	// 火と火の粉(色を足して光らせる)
	for (const Particle& p : particles) {
		if (p.kind == PARTICLE::Smoke) { continue; }

		const float t = 1.0f - p.life / p.maxLife;
		float power = 0.0f;
		if (p.kind == PARTICLE::Fire) {
			// 黄色から赤へ変わりながら消える
			power = (1.0f - t) * 0.85f;
			SetDrawBright(255, static_cast<int>(Mix(200.0f, 70.0f, t)), static_cast<int>(Mix(90.0f, 20.0f, t)));
		}
		else {
			// ちかちか光る
			power = (1.0f - t) * (0.6f + 0.4f * std::sin(time * 11.0f + p.seed));
			SetDrawBright(255, 150, 60);
		}

		SetDrawBlendMode(DX_BLENDMODE_ADD, static_cast<int>(255.0f * Saturate(power)));
		DrawBillboard3D(p.pos.ToVECTOR(), 0.5f, 0.5f, p.size, p.angle, glowTexture, TRUE);
	}

	// 元に戻す
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	SetDrawBright(255, 255, 255);
	SetWriteZBuffer3D(TRUE);
	SetUseLighting(TRUE);
}

void FireSmoke::Release(void)
{
	emitters.clear();
	particles.clear();
	sorted.clear();

	if (smokeTexture != -1) { DeleteGraph(smokeTexture); smokeTexture = -1; }
	if (glowTexture != -1) { DeleteGraph(glowTexture); glowTexture = -1; }
}

int FireSmoke::MakeSoftTexture(int size, float edgePower, float noiseAmount, unsigned int noiseSeed)
{
	const int soft = MakeARGB8ColorSoftImage(size, size);
	if (soft == -1) { return -1; }

	const float half = size * 0.5f;
	const float noiseScale = 128.0f / size;
	for (int y = 0; y < size; y++) {
		for (int x = 0; x < size; x++) {
			const float dx = (x + 0.5f - half) / half;
			const float dy = (y + 0.5f - half) / half;
			const float d = std::sqrt(dx * dx + dy * dy);

			// 真ん中ほど濃い、まるい形
			float alpha = std::pow(Saturate(1.0f - d), edgePower);

			// もくもくした模様を重ねる
			if (noiseAmount > 0.0f) {
				const float nx = x * noiseScale;
				const float ny = y * noiseScale;
				const float n =
					ValueNoise(nx / 20.0f, ny / 20.0f, noiseSeed) * 0.55f +
					ValueNoise(nx / 9.0f, ny / 9.0f, noiseSeed + 1u) * 0.3f +
					ValueNoise(nx / 4.0f, ny / 4.0f, noiseSeed + 2u) * 0.15f;
				alpha *= Mix(1.0f, n * 1.8f, noiseAmount);
			}

			DrawPixelSoftImage(soft, x, y, 255, 255, 255, static_cast<int>(Saturate(alpha) * 255.0f));
		}
	}

	const int graph = CreateGraphFromSoftImage(soft);
	DeleteSoftImage(soft);
	return graph;
}

float FireSmoke::Rand(float min, float max)
{
	std::uniform_real_distribution<float> dist(min, max);
	return dist(random);
}
