#include "BossAtmosphere.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <random>
#include <vector>

#include "../../../pch.h"

#include "../../../Application/Application.h"

#include "../../../Manager/TimeScale/TimeScale.h"

#include "../Stage.h"
#include "../Building/Building.h"

namespace
{
	// 1フレームの時間(秒)
	constexpr float FRAME_TIME = 1.0f / 60.0f;

	float Mix(float a, float b, float t) { return a + (b - a) * t; }

	// ビルの、ワールド座標での大きさ(最小・最大の座標)
	bool GetWorldBounds(const Building& building, Vector3& outMin, Vector3& outMax)
	{
		const CutMesh& mesh = building.GetMesh();
		if (mesh.vertices.empty()) { return false; }

		const MATRIX mat = building.GetTrans().GetWorldMatrix();
		outMin = Vector3(FLT_MAX);
		outMax = Vector3(-FLT_MAX);
		for (const CutVertex& v : mesh.vertices) {
			const Vector3 p(VTransform(v.pos.ToVECTOR(), mat));
			outMin = Vector3((std::min)(outMin.x, p.x), (std::min)(outMin.y, p.y), (std::min)(outMin.z, p.z));
			outMax = Vector3((std::max)(outMax.x, p.x), (std::max)(outMax.y, p.y), (std::max)(outMax.z, p.z));
		}
		return true;
	}
}

BossAtmosphere::BossAtmosphere(const Param& param) :
	param(param),
	fireSmoke(param.particle),
	active(false),
	strength(0.0f),
	fogSaved(false),
	baseFogEnable(FALSE),
	baseFogColor{ 0, 0, 0 },
	baseFogStart(0.0f),
	baseFogEnd(0.0f)
{
}

void BossAtmosphere::Init(const Stage* stage)
{
	active = false;
	strength = 0.0f;
	fireSmoke.ClearEmitters();

	// もやの元の設定を覚えておく
	baseFogEnable = GetFogEnable();
	GetFogColor(&baseFogColor[0], &baseFogColor[1], &baseFogColor[2]);
	GetFogStartEnd(&baseFogStart, &baseFogEnd);
	fogSaved = true;

	// ビルごとの大きさ
	struct Box { Vector3 minPos; Vector3 maxPos; };
	std::vector<Box> boxes;
	if (stage != nullptr) {
		for (const ActorBase* child : stage->GetChildActors()) {
			const Building* building = dynamic_cast<const Building*>(child);
			if (building == nullptr) { continue; }

			Box box;
			if (GetWorldBounds(*building, box.minPos, box.maxPos)) { boxes.push_back(box); }
		}
	}

	// 大きさや速さの基準は、ビルの平均の高さ
	float heightSum = 0.0f;
	for (const Box& box : boxes) { heightSum += box.maxPos.y - box.minPos.y; }
	const float averageHeight = boxes.empty() ? 2500.0f : heightSum / boxes.size();
	fireSmoke.Init(averageHeight, param.seed);

	// いくつかのビルの屋上から、煙や火を出す
	std::mt19937 random(param.seed);
	std::uniform_real_distribution<float> rand01(0.0f, 1.0f);
	for (const Box& box : boxes) {
		const bool fire = rand01(random) < param.fireRate;
		const bool smoke = fire || rand01(random) < param.smokeRate;
		if (!smoke) { continue; }

		const Vector3 center = (box.minPos + box.maxPos) * 0.5f;
		const float halfSize = (std::min)(box.maxPos.x - box.minPos.x, box.maxPos.z - box.minPos.z) * 0.5f;
		fireSmoke.AddEmitter(Vector3(center.x, box.maxPos.y, center.z), halfSize * 0.5f, fire, Mix(0.6f, 1.3f, rand01(random)));
	}
}

void BossAtmosphere::Start(void)
{
	active = true;
}

void BossAtmosphere::Update(void)
{
	if (!active) { return; }

	// 少しずつ濃くする
	strength = (std::min)(1.0f, strength + FRAME_TIME / (std::max)(0.01f, param.fadeSeconds));
	fireSmoke.SetStrength(strength);

	// 煙や火は、ゲームの時間の速さに合わせて動かす(ヒットストップ中はゆっくりになる)
	fireSmoke.Update(FRAME_TIME * TimeScale::Get());

	// もやを、元の色から少しずつオレンジ色に変える
	SetFogEnable(TRUE);
	SetFogColor(
		static_cast<int>(Mix(static_cast<float>(baseFogColor[0]), static_cast<float>(param.fogColor[0]), strength)),
		static_cast<int>(Mix(static_cast<float>(baseFogColor[1]), static_cast<float>(param.fogColor[1]), strength)),
		static_cast<int>(Mix(static_cast<float>(baseFogColor[2]), static_cast<float>(param.fogColor[2]), strength)));
	SetFogStartEnd(Mix(baseFogStart, param.fogStart, strength), Mix(baseFogEnd, param.fogEnd, strength));
}

void BossAtmosphere::DrawSky(void) const
{
	if (strength <= 0.0f) { return; }

	// 上から下へ、暗い色から火に照らされた赤へ変わる帯を、空に重ねる
	constexpr int STEP = 3;
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, static_cast<int>(255.0f * param.skyAlpha * strength));
	for (int y = 0; y < App::SCREEN_SIZE_Y; y += STEP) {
		const float t = std::pow(static_cast<float>(y) / App::SCREEN_SIZE_Y, 1.6f);
		const int r = static_cast<int>(Mix(static_cast<float>(param.skyTop[0]), static_cast<float>(param.skyBottom[0]), t));
		const int g = static_cast<int>(Mix(static_cast<float>(param.skyTop[1]), static_cast<float>(param.skyBottom[1]), t));
		const int b = static_cast<int>(Mix(static_cast<float>(param.skyTop[2]), static_cast<float>(param.skyBottom[2]), t));
		DrawBox(0, y, App::SCREEN_SIZE_X, y + STEP, GetColor(r, g, b), TRUE);
	}
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void BossAtmosphere::DrawEffect(void)
{
	if (!active) { return; }

	fireSmoke.Draw();
}

void BossAtmosphere::Release(void)
{
	fireSmoke.Release();

	// もやを元に戻す(次のシーンに残らないように)
	if (fogSaved) {
		SetFogEnable(baseFogEnable);
		SetFogColor(baseFogColor[0], baseFogColor[1], baseFogColor[2]);
		SetFogStartEnd(baseFogStart, baseFogEnd);
		fogSaved = false;
	}

	active = false;
	strength = 0.0f;
}
