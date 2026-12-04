#include "SenkuSlash.h"

#include <cmath>
#include <random>

#include "../../../../Manager/TimeScale/TimeScale.h"

SenkuSlash::SenkuSlash() :
	ActorBase(),
	vertices(),
	indices(),
	state{}
{
	state.forward = Vector3(0.0f, 0.0f, 1.0f);
	state.right = Vector3(1.0f, 0.0f, 0.0f);
	state.hitAge = 99.0f;
}

void SenkuSlash::Load(void)
{
	// 頂点データを作る
	CreateVertices();

	// 出るまでは描画しない
	SetIsDraw(false);
}

void SenkuSlash::CreateVertices(void)
{
	vertices.assign(VERTEX_NUM, VERTEX3DSHADER{});
	indices.clear();
	indices.reserve(POLYGON_NUM * 3);

	// 頂点の共通部分(位置はシェーダー側で計算するので使わない)
	const auto resetVertex = [](VERTEX3DSHADER& vertex)
	{
		vertex.pos = VGet(0.0f, 0.0f, 0.0f);
		vertex.dif = GetColorU8(255, 255, 255, 255);
		vertex.spc = GetColorU8(0, 0, 0, 0);
		vertex.su = 0.0f;
		vertex.sv = 0.0f;
	};

	// ---- 三日月 ----
	// 前縁・中心・後縁の位置(シェーダー側で、厚みに掛ける倍率として使う)と、明るさ
	static const float ROW_FACTOR[ROW_NUM] = { 1.0f, 0.0f, -0.5f };
	static const float ROW_BRIGHT[ROW_NUM] = { 0.0f, 1.0f, 0.0f };

	for (int layer = 0; layer < LAYER_NUM; ++layer) {

		const int layerBase = layer * (SEGMENT_NUM + 1) * ROW_NUM;

		for (int i = 0; i <= SEGMENT_NUM; ++i) {

			// -1(左端)〜1(右端)
			const float t = -1.0f + 2.0f * static_cast<float>(i) / SEGMENT_NUM;

			for (int row = 0; row < ROW_NUM; ++row) {

				VERTEX3DSHADER& vertex = vertices[layerBase + i * ROW_NUM + row];
				resetVertex(vertex);

				// x:左右の位置
				vertex.norm = VGet(t, 0.0f, 0.0f);
				// x:種類(0=三日月) y:層の番号 z:前縁・中心・後縁の倍率
				vertex.tan = VGet(0.0f, static_cast<float>(layer), ROW_FACTOR[row]);
				// x:明るさ(中心だけ明るい)
				vertex.binorm = VGet(ROW_BRIGHT[row], 0.0f, 0.0f);

				vertex.u = t;
				vertex.v = ROW_FACTOR[row];
			}
		}

		// 分割ごとに、帯2本(前縁〜中心、中心〜後縁)の三角形を並べる
		for (int i = 0; i < SEGMENT_NUM; ++i) {
			for (int band = 0; band < 2; ++band) {

				const unsigned short a = static_cast<unsigned short>(layerBase + i * ROW_NUM + band);

				indices.push_back(a);
				indices.push_back(a + 1);
				indices.push_back(a + ROW_NUM);

				indices.push_back(a + 1);
				indices.push_back(a + ROW_NUM + 1);
				indices.push_back(a + ROW_NUM);
			}
		}
	}

	// ---- 火花 ----
	// 毎回同じ並びになるよう、乱数の種は固定する
	std::mt19937 engine(20260203u);
	std::uniform_real_distribution<float> rand01(0.0f, 1.0f);

	// 板ポリの4つの角(-1〜1)
	static const float CORNER[4][2] = {
		{ -1.0f, -1.0f },
		{  1.0f, -1.0f },
		{  1.0f,  1.0f },
		{ -1.0f,  1.0f },
	};

	for (int spark = 0; spark < SPARK_NUM; ++spark) {

		// 粒ごとの乱数
		const float r1 = rand01(engine);
		const float r2 = rand01(engine);
		const float r3 = rand01(engine);
		const float r4 = rand01(engine);

		const int base = CRESCENT_VERTEX_NUM + spark * 4;

		for (int corner = 0; corner < 4; ++corner) {

			VERTEX3DSHADER& vertex = vertices[base + corner];
			resetVertex(vertex);

			// xyz:粒ごとの乱数
			vertex.norm = VGet(r1, r2, r3);
			// x:種類(1=火花)
			vertex.tan = VGet(1.0f, 0.0f, 0.0f);
			// x:粒ごとの乱数
			vertex.binorm = VGet(r4, 0.0f, 0.0f);

			// 板ポリの角
			vertex.u = CORNER[corner][0];
			vertex.v = CORNER[corner][1];
		}

		const unsigned short b = static_cast<unsigned short>(base);

		indices.push_back(b + 0);
		indices.push_back(b + 1);
		indices.push_back(b + 2);

		indices.push_back(b + 0);
		indices.push_back(b + 2);
		indices.push_back(b + 3);
	}

	// ---- にじみの光 ----
	// 帯に沿った光(種類2)が BLOOM_NUM 枚、最後に中心の光(種類3)が1枚
	for (int bloom = 0; bloom < BLOOM_QUAD_NUM; ++bloom)
	{
		const int base = CRESCENT_VERTEX_NUM + SPARK_VERTEX_NUM + bloom * 4;
		const float kind = bloom < BLOOM_NUM ? 2.0f : 3.0f;

		for (int corner = 0; corner < 4; ++corner) {

			VERTEX3DSHADER& vertex = vertices[base + corner];
			resetVertex(vertex);

			vertex.norm = VGet(0.0f, 0.0f, 0.0f);
			// x:種類(2=帯に沿った光 3=中心の光) y:光の番号
			vertex.tan = VGet(kind, static_cast<float>(bloom), 0.0f);
			vertex.binorm = VGet(0.0f, 0.0f, 0.0f);

			vertex.u = CORNER[corner][0];
			vertex.v = CORNER[corner][1];
		}

		const unsigned short b = static_cast<unsigned short>(base);

		indices.push_back(b + 0);
		indices.push_back(b + 1);
		indices.push_back(b + 2);

		indices.push_back(b + 0);
		indices.push_back(b + 2);
		indices.push_back(b + 3);
	}
}

void SenkuSlash::Emit(const Vector3& pos, const Vector3& dir, const Vector3& bladeAxis, float lifeSec)
{
	// 向きが0なら正面にして、正規化する
	Vector3 forward = dir;
	if (forward.Length() < 1.0e-4f) { forward = Vector3(0.0f, 0.0f, 1.0f); }
	forward = forward.Normalized();

	// 刃の向き(飛ぶ向きと垂直になるよう、飛ぶ向きの成分を取り除く)
	Vector3 right = bladeAxis - forward * bladeAxis.Dot(forward);
	if (right.Length() < 1.0e-4f) { right = Vector3(1.0f, 0.0f, 0.0f); }
	right = right.Normalized();

	state.pos = pos;
	state.forward = forward;
	state.right = right;
	state.age = 0.0f;
	state.life = lifeSec;
	state.speed = 0.0f;
	state.hitAge = 99.0f;

	SetIsDraw(true);

	// シェーダーを差し替える(前の斬撃が残っていれば破棄される)
	CreateShader(new SenkuSlashShader(&state));
}

void SenkuSlash::Follow(const Vector3& pos)
{
	// 1フレームで動いた量から、速さ(1秒あたり)を求める(残像の位置に使う)
	const float moved = (pos - state.pos).Length();
	state.speed = moved * 60.0f;

	state.pos = pos;
}

void SenkuSlash::Stop(void)
{
	SetIsDraw(false);

	// 次に出すときまで、寿命を尽きた状態にしておく
	state.age = state.life;
}

void SenkuSlash::SubUpdate(void)
{
	// 描画していない間は何もしない
	if (!GetIsDraw()) { return; }

	// 経過時間を進める(シェーダーはこの値を読み取る)
	state.age += (1.0f / 60.0f) * TimeScale::Get();

	// 当たった演出の時間は、ヒットストップ中も進める(止まった間に弾けて見せるため)
	state.hitAge += 1.0f / 60.0f;

	// 寿命が尽きたら描画を止める
	if (state.age >= state.life) { SetIsDraw(false); }
}

void SenkuSlash::SubDraw(void)
{
	// 呼び出し前の合成設定を覚えておく
	int blendMode = DX_BLENDMODE_NOBLEND;
	int blendParam = 0;
	GetDrawBlendMode(&blendMode, &blendParam);

	// 描画設定(深度は見るが書き込まない。両面描画。加算合成で光らせる)
	SetUseLighting(false);
	SetUseZBuffer3D(true);
	SetWriteZBuffer3D(false);
	SetZBufferCmpType(DX_CMP_LESSEQUAL);
	SetUseBackCulling(false);
	SetDrawBlendMode(DX_BLENDMODE_ADD, 255);

	// 頂点シェーダーとピクセルシェーダーはActorBase::Drawが適用済み
	DrawPolygonIndexed3DToShader(
		vertices.data(),
		VERTEX_NUM,
		indices.data(),
		POLYGON_NUM
	);

	// 設定を元に戻す
	SetDrawBlendMode(blendMode, blendParam);
	SetUseBackCulling(true);
	SetZBufferCmpType(DX_CMP_LESS);
	SetWriteZBuffer3D(true);
	SetUseLighting(true);
}
