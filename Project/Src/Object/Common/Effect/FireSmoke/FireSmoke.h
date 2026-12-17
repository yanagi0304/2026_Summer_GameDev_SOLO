#pragma once

#include <random>
#include <vector>

#include "../../../../Common/Vector3.h"

// 燃えている街の、煙・火・火の粉
// ・出る場所(エミッター)を足しておくと、そこから自前の小さなパーティクルを出し続ける
// ・大きさや速さは「基準の長さ」(ビルの平均の高さなど)に対する割合で決める
class FireSmoke
{
public:

	// 調整値(大きさ・上がる速さ・広がる速さは、基準の長さに対する割合)
	struct Param
	{
		// 煙
		float smokeSpawnPerSec = 1.4f;
		float smokeSizeStart = 0.2f;
		float smokeSizeGrow = 0.11f;
		float smokeRiseSpeed = 0.1f;
		float smokeLifeMin = 8.0f;
		float smokeLifeMax = 13.0f;
		float smokeAlpha = 0.8f;

		// 火
		float fireSpawnPerSec = 10.0f;
		float fireSize = 0.12f;
		float fireRiseSpeed = 0.12f;
		float fireLifeMin = 0.5f;
		float fireLifeMax = 1.0f;

		// 火の粉
		float emberSpawnPerSec = 2.5f;
		float emberSize = 0.008f;
		float emberRiseSpeed = 0.07f;
		float emberLifeMin = 2.5f;
		float emberLifeMax = 5.0f;

		// 風(煙が流れる向きと速さ。基準の長さに対する割合/秒)
		float windX = 0.035f;
		float windZ = 0.012f;

		// パーティクルの最大数
		int particleMax = 2000;
	};

	// 煙や火が出る場所
	struct Emitter
	{
		Vector3 pos;
		// 出る場所の広がり(半径)
		float radius = 0.0f;
		bool fire = false;
		// 出る量の倍率
		float power = 1.0f;
		float smokeAcc = 0.0f;
		float fireAcc = 0.0f;
		float emberAcc = 0.0f;
	};

	explicit FireSmoke(const Param& param = Param());
	~FireSmoke() = default;

	// テクスチャを作る(unit: 大きさや速さの基準の長さ)
	void Init(float unit, unsigned int seed);

	// 出る場所を足す / 全部消す
	void AddEmitter(const Vector3& pos, float radius, bool fire, float power);
	void ClearEmitters(void) { emitters.clear(); }
	const std::vector<Emitter>& GetEmitters(void) const { return emitters; }

	// 出る量の倍率(0なら新しく出さない。出ているものは消えるまで動く)
	void SetStrength(float value) { strength = value; }

	// dt秒進める
	void Update(float dt);

	// 今のカメラで描く(半透明なので、不透明なものを描いた後に呼ぶ)
	void Draw(void);

	// 解放
	void Release(void);

	// 調整値の参照
	Param& GetParam(void) { return param; }

	// ふんわりした丸いテクスチャを作る(edgePower: 大きいほどふちが薄い / noiseAmount: もくもくした模様の強さ)
	static int MakeSoftTexture(int size, float edgePower, float noiseAmount, unsigned int noiseSeed);

private:

	// パーティクルの種類
	enum class PARTICLE { Smoke, Fire, Ember };

	struct Particle
	{
		PARTICLE kind = PARTICLE::Smoke;
		Vector3 pos;
		Vector3 vel;
		float size = 0.0f;
		float grow = 0.0f;
		float life = 0.0f;
		float maxLife = 1.0f;
		float angle = 0.0f;
		float spin = 0.0f;
		float seed = 0.0f;
		// 火に照らされている度合い(煙の根元を赤くする)
		float warm = 0.0f;
	};

	// パーティクルを出す
	void Spawn(PARTICLE kind, const Emitter& emitter);

	// min～max のランダムな値
	float Rand(float min, float max);

	// 調整値
	Param param;

	std::mt19937 random;

	// 大きさや速さの基準の長さ
	float unit;

	// 出る量の倍率
	float strength;

	// 経過時間(秒。火の粉のちらつきに使う)
	float time;

	std::vector<Emitter> emitters;
	std::vector<Particle> particles;

	// 描く順に並べるための入れ物(毎回確保しないように残しておく)
	std::vector<const Particle*> sorted;

	// テクスチャ(煙 / 光)
	int smokeTexture;
	int glowTexture;
};
