#include "BailOut.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <utility>
#include <vector>

#include "../SphereMesh.h"

#include "../../../../pch.h"

#include "../../../../Manager/Shader/ShaderResourceManager.h"
#include "../../../../Manager/TimeScale/TimeScale.h"

int BailOut::glowGraph = -1;
int BailOut::smokeVertexBuffer = -1;
int BailOut::smokeIndexBuffer = -1;
int BailOut::smokeConstantBuffer = -1;
int BailOut::sharedRefCount = 0;

namespace
{
	// 単位はcm。時間はフレーム

	// 弾ける中心の高さ(足元から)
	constexpr float CENTER_HEIGHT = 110.0f;

	// 光の柱が伸びる速さ / 高さの上限
	constexpr float BEAM_SPEED = 320.0f;
	constexpr float BEAM_HEIGHT = 12000.0f;

	// 光の柱の太さ(出た直後 → 細くなった後)
	constexpr float BEAM_WIDTH_START = 130.0f;
	constexpr float BEAM_WIDTH_END = 28.0f;

	// 光の柱が地面を離れる時間 / 離れる速さ / 消え始め / 消え終わり
	constexpr float BEAM_LIFT_FRAME = 55.0f;
	constexpr float BEAM_LIFT_SPEED = 60.0f;
	constexpr float BEAM_FADE_START = 80.0f;
	constexpr float BEAM_FADE_END = 125.0f;

	// 煙が消え始める時間(消え終わりは演出の最後)
	constexpr float SMOKE_FADE_START = 75.0f;

	// 画像の一辺の大きさ
	constexpr int TEXTURE_SIZE = 128;

	float Clamp01(float value) { return std::clamp(value, 0.0f, 1.0f); }

	// 最初は速く、だんだんゆっくり
	float EaseOut(float t) { const float r = 1.0f - Clamp01(t); return 1.0f - r * r * r; }

	float SmoothStep(float edge0, float edge1, float value)
	{
		const float t = Clamp01((value - edge0) / (edge1 - edge0));
		return t * t * (3.0f - 2.0f * t);
	}

	// 中心が明るく、外へ行くほど薄くなる丸
	int CreateGlowGraph(void)
	{
		const int image = MakeARGB8ColorSoftImage(TEXTURE_SIZE, TEXTURE_SIZE);
		const float half = TEXTURE_SIZE * 0.5f;

		for (int y = 0; y < TEXTURE_SIZE; ++y)
		{
			for (int x = 0; x < TEXTURE_SIZE; ++x)
			{
				const float u = (x + 0.5f - half) / half;
				const float v = (y + 0.5f - half) / half;
				const float r = std::sqrt(u * u + v * v);
				const float a = Clamp01(1.0f - r);
				DrawPixelSoftImage(image, x, y, 255, 255, 255, static_cast<int>(255.0f * a * a));
			}
		}

		const int graph = CreateGraphFromSoftImage(image);
		DeleteSoftImage(image);
		return graph;
	}

	// 煙の球の数 / そのうち中心に残る大きな球の数 / 球の細かさ(分割回数)
	constexpr int PUFF_NUM = 40;
	constexpr int CORE_PUFF_NUM = 8;
	constexpr int SPHERE_SUBDIVIDE = 3;

	// 煙の定数バッファ(BailOutSmoke.hlsliのb4と同じ並び)
	struct SmokeParam
	{
		float origin[3];
		float frame;
		float fade;
		float warm;
		float padding[2];
	};

	VERTEX3D MakeVertex(const Vector3& pos, int r, int g, int b, int a)
	{
		VERTEX3D vertex{};
		vertex.pos = pos.ToVECTOR();
		vertex.norm = VGet(0.0f, 1.0f, 0.0f);
		vertex.dif = GetColorU8(r, g, b, a);
		vertex.spc = GetColorU8(0, 0, 0, 0);
		return vertex;
	}

	// 下端から上端まで、カメラの方を向いた帯を描く(中心が濃く、左右の端は透明)
	void DrawVerticalBand(const Vector3& bottom, const Vector3& top, float width, int r, int g, int b, int alpha)
	{
		const Vector3 camera(GetCameraPosition());

		Vector3 side(camera.z - bottom.z, 0.0f, bottom.x - camera.x);
		side = side.LengthSq() > 1.0e-6f ? side.Normalized() : Vector3(1.0f, 0.0f, 0.0f);
		side = side * (width * 0.5f);

		const VERTEX3D bl = MakeVertex(bottom - side, r, g, b, 0);
		const VERTEX3D bc = MakeVertex(bottom, r, g, b, alpha);
		const VERTEX3D br = MakeVertex(bottom + side, r, g, b, 0);
		const VERTEX3D tl = MakeVertex(top - side, r, g, b, 0);
		const VERTEX3D tc = MakeVertex(top, r, g, b, alpha);
		const VERTEX3D tr = MakeVertex(top + side, r, g, b, 0);

		const VERTEX3D vertices[12] =
		{
			bl, bc, tl,		bc, tc, tl,
			bc, br, tc,		br, tr, tc,
		};
		DrawPolygon3D(vertices, 4, DX_NONE_GRAPH, TRUE);
	}
}

BailOut::BailOut() :
	ActorBase(),
	spikes{},
	origin(0.0f),
	elapsed(0.0f)
{
}

void BailOut::CreateSharedResources(void)
{
	// シーンの読み込みは非同期で、そのままだと中身ができる前に使ったり元データを消したりして
	// 壊れるので、ここだけ同期で作る
	const int prevAsync = GetUseASyncLoadFlag();
	SetUseASyncLoadFlag(FALSE);

	glowGraph = CreateGlowGraph();
	CreateSmokeMesh();

	ShaderResourceManager& manager = ShaderResourceManager::GetIns();
	manager.CreateVertexShader(VERTEX_SHADER_TYPE::BailOutSmoke);
	manager.CreatePixelShader(PIXEL_SHADER_TYPE::BailOutSmoke);
	smokeConstantBuffer = CreateShaderConstantBuffer(sizeof(SmokeParam));

	SetUseASyncLoadFlag(prevAsync);
}

void BailOut::CreateSmokeMesh(void)
{
	std::vector<Vector3> points;
	std::vector<int> triangles;
	CreateSphereMesh(SPHERE_SUBDIVIDE, points, triangles);

	// 毎回同じ形になるよう、乱数の種は固定する
	std::mt19937 engine(20261208u);
	std::uniform_real_distribution<float> rand01(0.0f, 1.0f);

	// 全部の球を1つにまとめて、1回の描画で出す
	std::vector<VERTEX3DSHADER> vertices;
	std::vector<unsigned short> indices;
	vertices.reserve(points.size() * PUFF_NUM);
	indices.reserve(triangles.size() * PUFF_NUM);

	for (int puff = 0; puff < PUFF_NUM; ++puff)
	{
		// 最初のいくつかは、中心に残る大きな球
		const bool isCore = puff < CORE_PUFF_NUM;

		// 横に広がりやすく、上にも少し
		const float yaw = 6.2831853f * rand01(engine);
		const float up = 0.55f * rand01(engine);
		const float flat = std::sqrt(1.0f - up * up);
		const VECTOR moveDir = VGet(std::cos(yaw) * flat, up, std::sin(yaw) * flat);

		const float distance = isCore ? 40.0f + 80.0f * rand01(engine) : 180.0f + 220.0f * rand01(engine);
		const float size = isCore ? 240.0f + 90.0f * rand01(engine) : 110.0f + 130.0f * rand01(engine);
		const float rise = 0.2f + 0.9f * rand01(engine);
		const float delay = isCore ? 0.0f : 5.0f * rand01(engine);
		const float shade = rand01(engine);
		const float seed = rand01(engine);

		const unsigned short base = static_cast<unsigned short>(vertices.size());

		for (const Vector3& point : points)
		{
			VERTEX3DSHADER vertex{};
			// 球の中心から見た頂点の向き(位置はシェーダー側で計算する)
			vertex.norm = point.ToVECTOR();
			// 広がる向き
			vertex.tan = moveDir;
			// x:広がる距離 y:大きさ z:浮かぶ速さ
			vertex.binorm = VGet(distance, size, rise);
			vertex.dif = GetColorU8(255, 255, 255, 255);
			vertex.u = delay;
			vertex.v = shade;
			vertex.su = seed;
			vertices.push_back(vertex);
		}

		for (int index : triangles) { indices.push_back(static_cast<unsigned short>(base + index)); }
	}

	smokeVertexBuffer = CreateVertexBuffer(static_cast<int>(vertices.size()), DX_VERTEX_TYPE_SHADER_3D);
	SetVertexBufferData(0, vertices.data(), static_cast<int>(vertices.size()), smokeVertexBuffer);
	smokeIndexBuffer = CreateIndexBuffer(static_cast<int>(indices.size()), DX_INDEX_TYPE_16BIT);
	SetIndexBufferData(0, indices.data(), static_cast<int>(indices.size()), smokeIndexBuffer);
}

void BailOut::DeleteSharedResources(void)
{
	DeleteGraph(glowGraph);
	DeleteVertexBuffer(smokeVertexBuffer);
	DeleteIndexBuffer(smokeIndexBuffer);
	DeleteShaderConstantBuffer(smokeConstantBuffer);
	glowGraph = -1;
	smokeVertexBuffer = -1;
	smokeIndexBuffer = -1;
	smokeConstantBuffer = -1;
}

void BailOut::Load(void)
{
	if (sharedRefCount++ == 0) { CreateSharedResources(); }

	// 毎回同じ形になるよう、乱数の種は固定する
	std::mt19937 engine(20261209u);
	std::uniform_real_distribution<float> rand01(0.0f, 1.0f);

	for (Spike& spike : spikes)
	{
		const float yaw = 6.2831853f * rand01(engine);
		const float up = -0.1f + 1.1f * rand01(engine);
		const float flat = std::sqrt((std::max)(0.0f, 1.0f - up * up));
		spike.dir = Vector3(std::cos(yaw) * flat, up, std::sin(yaw) * flat);
		spike.length = 250.0f + 350.0f * rand01(engine);
		spike.width = 14.0f + 22.0f * rand01(engine);
	}

	// 発生するまでは描画しない
	SetIsDraw(false);
}

void BailOut::Play(const Vector3& footPos)
{
	origin = footPos;
	elapsed = 0.0f;
	SetIsDraw(true);
}

void BailOut::SetBodyGlow(int model, float rate)
{
	const float level = Clamp01(rate);
	const int materialNum = MV1GetMaterialNum(model);
	for (int i = 0; i < materialNum; ++i)
	{
		MV1SetMaterialEmiColor(model, i, GetColorF(level, level, level, 1.0f));
	}
}

void BailOut::SubUpdate(void)
{
	if (!GetIsDraw()) { return; }

	elapsed += TimeScale::Get();

	if (elapsed >= TOTAL_FRAMES) { SetIsDraw(false); }
}

void BailOut::SubDraw(void)
{
	// 呼び出し前の描画設定を覚えておく
	int blendMode = DX_BLENDMODE_NOBLEND;
	int blendParam = 0;
	GetDrawBlendMode(&blendMode, &blendParam);
	const int fogEnable = GetFogEnable();

	// 深度は見るが書き込まない
	SetUseLighting(false);
	SetUseZBuffer3D(true);
	SetWriteZBuffer3D(false);
	SetUseBackCulling(false);
	// 遠くや空の高い所でも光が霧に埋もれないようにする
	SetFogEnable(false);

	// 弾けてからのフレーム
	const float burst = elapsed - CHARGE_FRAMES;

	if (burst >= 0.0f)
	{
		DrawSmoke(burst);
		DrawBeam(burst);
		DrawSpikes(burst);
	}
	DrawFlash(burst);

	// 設定を元に戻す
	SetDrawBlendMode(blendMode, blendParam);
	SetFogEnable(fogEnable);
	SetUseBackCulling(true);
	SetWriteZBuffer3D(true);
	SetUseLighting(true);
}

void BailOut::DrawSmoke(float frame)const
{
	const float fade = SmoothStep(SMOKE_FADE_START, TOTAL_FRAMES - CHARGE_FRAMES, frame);
	if (fade >= 1.0f) { return; }

	SmokeParam* param = static_cast<SmokeParam*>(GetBufferShaderConstantBuffer(smokeConstantBuffer));
	if (param == nullptr) { return; }
	param->origin[0] = origin.x;
	param->origin[1] = origin.y;
	param->origin[2] = origin.z;
	param->frame = frame;
	param->fade = fade;
	// 出た直後は白く、だんだんクリーム色になる
	param->warm = SmoothStep(4.0f, 30.0f, frame);
	UpdateShaderConstantBuffer(smokeConstantBuffer);

	ShaderResourceManager& manager = ShaderResourceManager::GetIns();
	SetUseVertexShader(manager.GetVertexShader(VERTEX_SHADER_TYPE::BailOutSmoke));
	SetUsePixelShader(manager.GetPixelShader(PIXEL_SHADER_TYPE::BailOutSmoke));
	SetShaderConstantBuffer(smokeConstantBuffer, DX_SHADERTYPE_VERTEX, 4);
	SetShaderConstantBuffer(smokeConstantBuffer, DX_SHADERTYPE_PIXEL, 4);

	// 立体として前後が正しく重なるように、不透明で深度も書く
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	SetWriteZBuffer3D(true);

	DrawPolygonIndexed3DToShader_UseVertexBuffer(smokeVertexBuffer, smokeIndexBuffer);

	// この後の光は、深度を書かない
	SetWriteZBuffer3D(false);

	SetShaderConstantBuffer(-1, DX_SHADERTYPE_VERTEX, 4);
	SetShaderConstantBuffer(-1, DX_SHADERTYPE_PIXEL, 4);
	SetUseVertexShader(-1);
	SetUsePixelShader(-1);
}

void BailOut::DrawSpikes(float frame)const
{
	constexpr float SPIKE_FRAMES = 18.0f;
	if (frame >= SPIKE_FRAMES) { return; }

	const Vector3 center = origin + Vector3(0.0f, CENTER_HEIGHT, 0.0f);
	const Vector3 camera(GetCameraPosition());
	const float grow = EaseOut(frame / 8.0f);
	const int alpha = static_cast<int>(255.0f * (1.0f - SmoothStep(6.0f, SPIKE_FRAMES, frame)));

	SetDrawBlendMode(DX_BLENDMODE_ADD, 255);
	for (const Spike& spike : spikes)
	{
		// カメラから見て、トゲの向きに直交する向きに幅を持たせる
		const Vector3 view = camera - center;
		Vector3 side(
			spike.dir.y * view.z - spike.dir.z * view.y,
			spike.dir.z * view.x - spike.dir.x * view.z,
			spike.dir.x * view.y - spike.dir.y * view.x);
		if (side.LengthSq() < 1.0e-6f) { continue; }
		side = side.Normalized() * spike.width;

		// 根元は中心から離れていく
		const Vector3 base = center + spike.dir * (spike.length * 0.6f * frame / SPIKE_FRAMES);
		const Vector3 tip = center + spike.dir * (spike.length * grow);

		const VERTEX3D vertices[3] =
		{
			MakeVertex(base - side, 255, 255, 255, alpha),
			MakeVertex(base + side, 255, 255, 255, alpha),
			MakeVertex(tip, 255, 255, 255, 0),
		};
		DrawPolygon3D(vertices, 1, DX_NONE_GRAPH, TRUE);
	}
}

void BailOut::DrawBeam(float frame)const
{
	const float fade = 1.0f - SmoothStep(BEAM_FADE_START, BEAM_FADE_END, frame);
	if (fade <= 0.0f) { return; }

	const float head = (std::min)(CENTER_HEIGHT + BEAM_SPEED * frame, BEAM_HEIGHT);
	const float tail = (std::max)(0.0f, frame - BEAM_LIFT_FRAME) * BEAM_LIFT_SPEED;
	if (tail >= head) { return; }

	const float width = BEAM_WIDTH_START + (BEAM_WIDTH_END - BEAM_WIDTH_START) * EaseOut(frame / 45.0f);
	const Vector3 bottom = origin + Vector3(0.0f, tail, 0.0f);
	const Vector3 top = origin + Vector3(0.0f, head, 0.0f);

	SetDrawBlendMode(DX_BLENDMODE_ADD, 255);

	// 外側の青白い光 → 内側の白い芯(芯は2回重ねて白飛びさせる)
	DrawVerticalBand(bottom, top, width * 3.5f, 150, 195, 255, static_cast<int>(150.0f * fade));
	DrawVerticalBand(bottom, top, width, 255, 255, 255, static_cast<int>(255.0f * fade));
	DrawVerticalBand(bottom, top, width * 0.5f, 255, 255, 255, static_cast<int>(255.0f * fade));

	// 飛んでいく先端
	SetDrawBlendMode(DX_BLENDMODE_ADD, static_cast<int>(255.0f * fade));
	DrawBillboard3D(top.ToVECTOR(), 0.5f, 0.5f, width * 5.0f, 0.0f, glowGraph, TRUE);
}

void BailOut::DrawFlash(float frame)const
{
	const Vector3 center = origin + Vector3(0.0f, CENTER_HEIGHT, 0.0f);

	// 体や煙に隠れないように、カメラ側に出す(弾けた後は、煙の外まで出す)
	Vector3 toCamera = Vector3(GetCameraPosition()) - center;
	const float cameraDistance = toCamera.Length();
	if (cameraDistance > 1.0e-3f) { toCamera = toCamera / cameraDistance; }
	const float forward = frame < 0.0f ? 60.0f : (std::min)(350.0f, cameraDistance * 0.5f);
	const Vector3 pos = center + toCamera * forward;

	float size = 0.0f;
	float alpha = 0.0f;
	if (frame < 0.0f)
	{
		// 溜め: 光がだんだん大きくなる
		const float t = Clamp01(1.0f + frame / CHARGE_FRAMES);
		size = 120.0f + 330.0f * t * t;
		alpha = t;
	}
	else
	{
		// 閃光: 一気に広がって消える
		constexpr float FLASH_FRAMES = 22.0f;
		if (frame >= FLASH_FRAMES) { return; }
		size = 450.0f + 850.0f * EaseOut(frame / 10.0f);
		alpha = 1.0f - SmoothStep(4.0f, FLASH_FRAMES, frame);
	}

	SetDrawBlendMode(DX_BLENDMODE_ADD, static_cast<int>(255.0f * alpha));
	DrawBillboard3D(pos.ToVECTOR(), 0.5f, 0.5f, size, 0.0f, glowGraph, TRUE);
	DrawBillboard3D(pos.ToVECTOR(), 0.5f, 0.5f, size * 0.5f, 0.0f, glowGraph, TRUE);
}

void BailOut::SubRelease(void)
{
	if (--sharedRefCount == 0) { DeleteSharedResources(); }
}
