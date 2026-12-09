#include "SmokeBurst.h"

#include <cmath>
#include <random>
#include <vector>

#include "../SphereMesh.h"

#include "../../Shader/SmokeBurstShader.h"

#include "../../../../Manager/TimeScale/TimeScale.h"

int SmokeBurst::vertexBuffer = -1;
int SmokeBurst::indexBuffer = -1;
int SmokeBurst::sharedRefCount = 0;

SmokeBurst::SmokeBurst() :
	ActorBase(),
	elapsed(0.0f),
	emitCount(0)
{
}

void SmokeBurst::Load(void)
{
	if (sharedRefCount++ == 0)
	{
		// シーンの読み込みは非同期で、そのままだと中身ができる前に使われるので、ここだけ同期で作る
		const int prevAsync = GetUseASyncLoadFlag();
		SetUseASyncLoadFlag(FALSE);
		CreateMesh();
		SetUseASyncLoadFlag(prevAsync);
	}

	// 発生するまでは描画しない
	SetIsDraw(false);
}

void SmokeBurst::CreateMesh(void)
{
	std::vector<Vector3> points;
	std::vector<int> triangles;
	CreateSphereMesh(SPHERE_SUBDIVIDE, points, triangles);

	// 毎回同じ並びになるよう、乱数の種は固定する
	std::mt19937 engine(20260117u);
	std::uniform_real_distribution<float> rand01(0.0f, 1.0f);

	// 全部の球を1つにまとめて、1回の描画で出す
	std::vector<VERTEX3DSHADER> vertices;
	std::vector<unsigned short> indices;
	vertices.reserve(points.size() * PUFF_NUM);
	indices.reserve(triangles.size() * PUFF_NUM);

	// 中心に残る濃い粒の数
	const int coreNum = 4;

	for (int puff = 0; puff < PUFF_NUM; ++puff) {

		const bool isCore = puff < coreNum;

		// 飛ぶ向き(法線を+Zとした半球の中。cosThetaが小さいほど横へ広がる)
		const float cosTheta = 0.15f + 0.85f * rand01(engine);
		const float sinTheta = std::sqrt(1.0f - cosTheta * cosTheta);
		const float phi = 6.2831853f * rand01(engine);
		const VECTOR dir = VGet(sinTheta * std::cos(phi), sinTheta * std::sin(phi), cosTheta);

		// 粒ごとの値
		// 中心の粒はあまり飛ばず大きい。周りの粒は速く飛んで少し小さい
		const float speedRate = isCore ? 0.1f + 0.2f * rand01(engine) : 0.5f + 0.5f * rand01(engine);
		const float sizeRate = isCore ? 1.2f + 0.2f * rand01(engine) : 0.7f + 0.5f * rand01(engine);
		const float delay = SmokeBurstShader::MAX_DELAY * rand01(engine);
		const float seedRate = rand01(engine);
		const float riseRate = 0.5f + 0.5f * rand01(engine);
		const float lifeRate = 0.7f + 0.3f * rand01(engine);
		const int brightness = 215 + static_cast<int>(40.0f * rand01(engine));

		const unsigned short base = static_cast<unsigned short>(vertices.size());

		for (const Vector3& point : points) {

			VERTEX3DSHADER vertex{};

			// 球の中心から見た頂点の向き(位置はシェーダー側で計算する)
			vertex.pos = point.ToVECTOR();

			// 飛ぶ向き
			vertex.norm = dir;
			// x:初速の倍率 y:大きさの倍率 z:発生の遅れ
			vertex.tan = VGet(speedRate, sizeRate, delay);
			// x:粒ごとの乱数 y:浮かぶ強さの倍率 z:寿命の倍率
			vertex.binorm = VGet(seedRate, riseRate, lifeRate);

			// 粒ごとの明るさ(Rに入れる)
			vertex.dif = GetColorU8(brightness, brightness, brightness, 255);
			vertex.spc = GetColorU8(0, 0, 0, 0);

			vertices.push_back(vertex);
		}

		for (int index : triangles) { indices.push_back(static_cast<unsigned short>(base + index)); }
	}

	vertexBuffer = CreateVertexBuffer(static_cast<int>(vertices.size()), DX_VERTEX_TYPE_SHADER_3D);
	SetVertexBufferData(0, vertices.data(), static_cast<int>(vertices.size()), vertexBuffer);
	indexBuffer = CreateIndexBuffer(static_cast<int>(indices.size()), DX_INDEX_TYPE_16BIT);
	SetIndexBufferData(0, indices.data(), static_cast<int>(indices.size()), indexBuffer);
}

void SmokeBurst::SubRelease(void)
{
	if (--sharedRefCount == 0)
	{
		DeleteVertexBuffer(vertexBuffer);
		DeleteIndexBuffer(indexBuffer);
		vertexBuffer = -1;
		indexBuffer = -1;
	}
}

void SmokeBurst::Emit(const Vector3& pos, const Vector3& normal)
{
	// 黄金比で回して、毎回違う乱数にする
	++emitCount;
	const float seed = std::fmod(emitCount * 0.6180339f, 1.0f);

	// 経過時間を戻して、描画を再開する
	elapsed = 0.0f;
	SetIsDraw(true);

	// シェーダーを差し替える(前の煙が残っていれば破棄される)
	CreateShader(new SmokeBurstShader(pos, normal, seed));
}

void SmokeBurst::SubUpdate(void)
{
	// 描画していない間は何もしない
	if (!GetIsDraw()) { return; }

	// シェーダー側と同じ時間の進め方で、消える時間を判定する
	elapsed += (1.0f / 60.0f) * TimeScale::Get();

	// 最後の粒が消えたら描画を止める
	if (elapsed >= SmokeBurstShader::TOTAL_TIME) { SetIsDraw(false); }
}

void SmokeBurst::SubDraw(void)
{
	// 呼び出し前の合成設定を覚えておく
	int blendMode = DX_BLENDMODE_NOBLEND;
	int blendParam = 0;
	GetDrawBlendMode(&blendMode, &blendParam);

	// 描画設定(立体として前後が正しく重なるように、不透明で深度も書く)
	SetUseLighting(false);
	SetUseZBuffer3D(true);
	SetWriteZBuffer3D(true);
	SetUseBackCulling(false);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

	// 頂点シェーダーとピクセルシェーダーはActorBase::Drawが適用済み
	DrawPolygonIndexed3DToShader_UseVertexBuffer(vertexBuffer, indexBuffer);

	// 設定を元に戻す
	SetDrawBlendMode(blendMode, blendParam);
	SetUseBackCulling(true);
	SetUseLighting(true);
}
