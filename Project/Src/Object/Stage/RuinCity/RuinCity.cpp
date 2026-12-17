#include "RuinCity.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <utility>

#include "../../../pch.h"

#include "../../../Application/Application.h"

#include "../../../Common/Quaternion.h"

#include "../../../Utility/Utility.h"

#include "../../Common/DataLoad/ParameterLoad.h"
#include "../../Common/MeshSlicer/CutMeshBuilder.h"
#include "../../Common/MeshSlicer/MeshCutter.h"

namespace
{
	// 床の大きさと位置を読む、ステージのパラメーター
	constexpr const char* STAGE_PARAMETER = "Data/Parameter/Stage/Stage/";

	// 床とビルのモデル
	constexpr const char* FLOOR_MODEL = "Data/Model/Stage/FlooOnly.mv1";
	constexpr const char* BUILDING_MODEL = "Data/Model/Stage/bilOnly.mv1";

	// パラメーターが無いときのビルの置き方(Stage.cpp と同じ)
	const Vector3 DEFAULT_BUILDING_POS(0.0f, -500.0f, 0.0f);
	const Vector3 DEFAULT_BUILDING_SCALE(3.05f, 3.05f, 3.05f);

	// 1フレームの時間(秒)
	constexpr float FRAME_TIME = 1.0f / 60.0f;

	// 最初から煙が立っているように、始める前に進めておく時間(秒)
	constexpr float PREWARM_TIME = 8.0f;

	// 空の色(上の方 / 地平線のあたり)
	constexpr float SKY_TOP[3] = { 14.0f, 10.0f, 18.0f };
	constexpr float SKY_BOTTOM[3] = { 135.0f, 60.0f, 30.0f };

	// 遠くをかすませる、もやの色
	constexpr int FOG_COLOR[3] = { 92, 46, 28 };

	// 床の色(暗く、すすけた色にする)
	const COLOR_F FLOOR_COLOR = { 0.30f, 0.25f, 0.22f, 1.0f };

	// 床より外に敷く地面の色と、広さ(街の半径に対する割合)
	constexpr unsigned char GROUND_COLOR[3] = { 40, 32, 28 };
	constexpr float GROUND_SIZE_RATE = 8.0f;

	// 建物の色(くすんだ灰色) / 切り口の色(焼けて黒い)
	const Vector3 WALL_COLOR(0.62f, 0.56f, 0.50f);
	const Vector3 CAP_COLOR(0.16f, 0.13f, 0.11f);

	// 火の照り返しの色
	const Vector3 FIRE_LIGHT_COLOR(1.0f, 0.42f, 0.12f);

	// 光が来る向き(にごった夕日。上から斜めに差す)
	const Vector3 TO_LIGHT = Vector3(-0.45f, 0.55f, 0.7f).Normalized();

	float Saturate(float v) { return (std::min)(1.0f, (std::max)(0.0f, v)); }

	// e0～e1 の間で、なめらかに 0 から 1 へ変わる
	float SmoothStep(float e0, float e1, float x)
	{
		const float t = Saturate((x - e0) / (e1 - e0));
		return t * t * (3.0f - 2.0f * t);
	}

	float Mix(float a, float b, float t) { return a + (b - a) * t; }

	unsigned char ToByte(float v) { return static_cast<unsigned char>(Saturate(v) * 255.0f + 0.5f); }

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

RuinCity::RuinCity(const Param& param) :
	param(param),
	random(param.seed),
	floorModel(-1),
	buildingModel(-1),
	floorScale(1.0f),
	floorPos(),
	buildingScale(DEFAULT_BUILDING_SCALE),
	buildingPos(DEFAULT_BUILDING_POS),
	textures(),
	pieces(),
	emitters(),
	particles(),
	smokeTexture(-1),
	glowTexture(-1),
	cityCenter(),
	cityRadius(1.0f),
	groundY(0.0f),
	averageHeight(1.0f),
	cameraAngle(0.0f),
	time(0.0f)
{
}

void RuinCity::Load(void)
{
	floorModel = MV1LoadModel(FLOOR_MODEL);
	buildingModel = MV1LoadModel(BUILDING_MODEL);

	// ゲームのステージと同じ置き方にする
	const ParameterLoad stage(STAGE_PARAMETER);
	floorScale = stage.GetParameterToVector3("Init", "Scale");
	floorPos = stage.GetParameterToVector3("Init", "InitPos");
	if (stage.IsParameterExist("Init", "BuildingScale")) { buildingScale = stage.GetParameterToVector3("Init", "BuildingScale"); }
	if (stage.IsParameterExist("Init", "BuildingPos1")) { buildingPos = stage.GetParameterToVector3("Init", "BuildingPos1"); }
}

void RuinCity::Init(void)
{
	random.seed(param.seed);
	pieces.clear();
	emitters.clear();
	particles.clear();

	// 床
	if (floorModel != -1) {
		MV1SetScale(floorModel, floorScale.ToVECTOR());
		MV1SetPosition(floorModel, floorPos.ToVECTOR());
		MV1SetDifColorScale(floorModel, FLOOR_COLOR);
	}

	// ビルのテクスチャ(マテリアルごと)
	textures.clear();
	const int materialNum = (buildingModel != -1) ? MV1GetMaterialNum(buildingModel) : 0;
	for (int i = 0; i < materialNum; i++) {
		const int textureIndex = MV1GetMaterialDifMapTexture(buildingModel, i);
		textures.push_back(textureIndex >= 0 ? MV1GetTextureGraphHandle(buildingModel, textureIndex) : DX_NONE_GRAPH);
	}

	// 1つのモデルに並んだビルを、1棟ずつに分けて、ワールド座標にする
	std::vector<CutMesh> buildings;
	CutMesh whole;
	if (buildingModel != -1 && CutMeshBuilder::FromModel(buildingModel, whole)) { buildings = whole.SplitIslands(); }

	for (CutMesh& building : buildings) {
		for (CutVertex& v : building.vertices) {
			v.pos = v.pos * buildingScale + buildingPos;
			v.normal = (v.normal / buildingScale).Normalized();
		}
	}

	// 街の広さと、ビルの平均の高さ
	Vector3 cityMin(FLT_MAX);
	Vector3 cityMax(-FLT_MAX);
	float heightSum = 0.0f;
	groundY = FLT_MAX;
	for (const CutMesh& building : buildings) {
		Vector3 minPos, maxPos;
		GetBounds(building, minPos, maxPos);
		cityMin = Vector3((std::min)(cityMin.x, minPos.x), (std::min)(cityMin.y, minPos.y), (std::min)(cityMin.z, minPos.z));
		cityMax = Vector3((std::max)(cityMax.x, maxPos.x), (std::max)(cityMax.y, maxPos.y), (std::max)(cityMax.z, maxPos.z));
		heightSum += maxPos.y - minPos.y;
		groundY = (std::min)(groundY, minPos.y);
	}

	if (buildings.empty()) {
		// ビルが無いときは、床のあたりを映す
		cityMin = floorPos - Vector3(5000.0f, 0.0f, 5000.0f);
		cityMax = floorPos + Vector3(5000.0f, 0.0f, 5000.0f);
		groundY = floorPos.y;
		heightSum = 1000.0f;
	}

	averageHeight = (std::max)(1.0f, heightSum / (std::max)(1, static_cast<int>(buildings.size())));
	cityCenter = Vector3((cityMin.x + cityMax.x) * 0.5f, groundY, (cityMin.z + cityMax.z) * 0.5f);
	cityRadius = (std::max)(1.0f, (std::max)(cityMax.x - cityMin.x, cityMax.z - cityMin.z) * 0.5f);

	// 壊す
	for (CutMesh& building : buildings) { Ruin(std::move(building)); }

	// 色を付けて、描画データを作る(火の位置が決まってから)
	for (Piece& piece : pieces) { BakePiece(piece); }

	// テクスチャ(煙はもくもくした形、光はまるい形)
	if (smokeTexture == -1) { smokeTexture = MakeSoftTexture(128, 1.4f, 0.75f, 7u); }
	if (glowTexture == -1) { glowTexture = MakeSoftTexture(64, 2.2f, 0.0f, 3u); }

	cameraAngle = param.cameraStartAngle;
	time = 0.0f;

	// 始めから煙が立ちのぼっているように、先に進めておく
	const int prewarm = static_cast<int>(PREWARM_TIME / FRAME_TIME);
	for (int i = 0; i < prewarm; i++) { Update(); }
	cameraAngle = param.cameraStartAngle;
}

void RuinCity::Ruin(CutMesh building)
{
	Vector3 minPos, maxPos;
	GetBounds(building, minPos, maxPos);
	const float height = maxPos.y - minPos.y;
	if (height <= 0.0f) { return; }

	const Vector3 center = (minPos + maxPos) * 0.5f;
	const float halfSize = (std::min)(maxPos.x - minPos.x, maxPos.z - minPos.z) * 0.5f;

	Piece base;
	base.baseY = minPos.y;
	base.height = height;
	base.burn = Rand(0.3f, 1.0f);

	float topY = maxPos.y;

	if (Rand(0.0f, 1.0f) >= param.intactRate) {
		// 斜めの面で折る(法線を上へ向けると、上の方が front になる)
		const float breakY = minPos.y + height * Rand(param.breakMin, param.breakMax);
		const float axisAngle = Rand(0.0f, DX_TWO_PI_F);
		const Vector3 axis(std::cos(axisAngle), 0.0f, std::sin(axisAngle));
		const Vector3 normal = Quaternion::FromAxisAngle(axis, Deg2Rad(Rand(param.breakTiltMin, param.breakTiltMax))).Rotate(Vector3(0.0f, 1.0f, 0.0f));

		CutMesh top, bottom;
		if (MeshCutter::Cut(building, CutPlane(Vector3(center.x, breakY, center.z), normal), top, bottom)) {
			building = std::move(bottom);
			base.broken = true;
			base.breakY = breakY;
			topY = breakY;

			if (Rand(0.0f, 1.0f) < param.rubbleRate) { Topple(std::move(top), minPos.y, minPos.y, height); }

			// もう1回、反対向きに傾けて切り、折れ口をギザギザにする(切り取った細い所は無くなったことにする)
			if (Rand(0.0f, 1.0f) < param.jaggedRate) {
				const float secondAngle = axisAngle + DX_PI_F * Rand(0.35f, 0.65f);
				const Vector3 secondAxis(std::cos(secondAngle), 0.0f, std::sin(secondAngle));
				const Vector3 secondNormal = Quaternion::FromAxisAngle(secondAxis, Deg2Rad(Rand(param.jaggedTiltMin, param.jaggedTiltMax))).Rotate(Vector3(0.0f, 1.0f, 0.0f));
				const float secondY = breakY + height * Rand(-0.04f, 0.06f);

				CutMesh sliver, rest;
				if (MeshCutter::Cut(building, CutPlane(Vector3(center.x, secondY, center.z), secondNormal), sliver, rest)) {
					building = std::move(rest);
				}
			}
		}
	}

	// 角が吹き飛んだように、斜めにえぐる
	if (Rand(0.0f, 1.0f) < param.chipRate) {
		const float cornerX = Rand(0.0f, 1.0f) < 0.5f ? minPos.x : maxPos.x;
		const float cornerZ = Rand(0.0f, 1.0f) < 0.5f ? minPos.z : maxPos.z;
		Vector3 outward(cornerX - center.x, 0.0f, cornerZ - center.z);
		if (outward.LengthSq() > 1.0e-4f) {
			outward = outward.Normalized();

			// 角の、真ん中くらいの高さから上を、外向きに斜めに切り落とす
			const float chipY = minPos.y + (topY - minPos.y) * Rand(0.3f, 0.8f);
			const Vector3 point(
				Mix(center.x, cornerX, Rand(0.45f, 0.75f)),
				chipY,
				Mix(center.z, cornerZ, Rand(0.45f, 0.75f)));
			const Vector3 normal = (outward + Vector3(0.0f, Rand(0.4f, 1.2f), 0.0f)).Normalized();

			CutMesh chip, rest;
			if (MeshCutter::Cut(building, CutPlane(point, normal), chip, rest)) {
				building = std::move(rest);

				// すすを付ける高さは、折れ口とえぐった所の高い方にする
				base.breakY = base.broken ? (std::max)(base.breakY, chipY) : chipY;
				base.broken = true;
			}
		}
	}

	base.mesh = std::move(building);
	pieces.push_back(std::move(base));

	ScatterDebris(minPos, maxPos);

	// 煙と火(折れ口・屋上の真ん中から出す)
	const bool fire = Rand(0.0f, 1.0f) < param.fireRate;
	const bool smoke = fire || Rand(0.0f, 1.0f) < param.smokeRate;
	if (smoke) {
		Emitter emitter;
		emitter.pos = Vector3(center.x, topY, center.z);
		emitter.radius = halfSize * 0.5f;
		emitter.fire = fire;
		emitter.power = Rand(0.6f, 1.3f);
		emitters.push_back(emitter);
	}
}

void RuinCity::Topple(CutMesh top, float ground, float baseY, float height)
{
	Vector3 topMin, topMax;
	GetBounds(top, topMin, topMax);

	// 大きな塊は、2つに割ってから倒す
	std::vector<CutMesh> chunks;
	if (topMax.y - topMin.y > averageHeight * 0.3f && Rand(0.0f, 1.0f) < 0.6f) {
		const float angle = Rand(0.0f, DX_TWO_PI_F);
		const Vector3 normal(std::cos(angle), Rand(-0.3f, 0.3f), std::sin(angle));
		CutMesh front, back;
		if (MeshCutter::Cut(top, CutPlane((topMin + topMax) * 0.5f, normal), front, back)) {
			chunks.push_back(std::move(front));
			chunks.push_back(std::move(back));
		}
	}
	if (chunks.empty()) { chunks.push_back(std::move(top)); }

	const float fallAngle = Rand(0.0f, DX_TWO_PI_F);

	for (CutMesh& chunk : chunks) {
		Vector3 minPos, maxPos;
		GetBounds(chunk, minPos, maxPos);

		const float dirAngle = fallAngle + Rand(-0.5f, 0.5f);
		const Vector3 dir(std::cos(dirAngle), 0.0f, std::sin(dirAngle));
		const Vector3 center = (minPos + maxPos) * 0.5f;
		const Vector3 half = (maxPos - minPos) * 0.5f;

		// 倒れる側の、下の端を支点にして回す
		const Vector3 pivot(center.x + dir.x * half.x, minPos.y, center.z + dir.z * half.z);
		const Quaternion rot = Quaternion::FromAxisAngle(Vector3(0.0f, 1.0f, 0.0f).Cross(dir), Deg2Rad(Rand(param.fallAngleMin, param.fallAngleMax)));
		for (CutVertex& v : chunk.vertices) {
			v.pos = rot.Rotate(v.pos - pivot) + pivot;
			v.normal = rot.Rotate(v.normal);
		}

		// 地面まで落とす(少しめり込ませて、地面に刺さったように見せる)
		GetBounds(chunk, minPos, maxPos);
		const float drop = ground - minPos.y - (maxPos.y - minPos.y) * 0.06f;
		for (CutVertex& v : chunk.vertices) { v.pos.y += drop; }

		Piece piece;
		piece.mesh = std::move(chunk);
		piece.baseY = baseY;
		piece.height = height;
		piece.burn = Rand(0.6f, 1.0f);
		pieces.push_back(std::move(piece));
	}
}

void RuinCity::ScatterDebris(const Vector3& minPos, const Vector3& maxPos)
{
	const Vector3 center = (minPos + maxPos) * 0.5f;
	const float halfX = (maxPos.x - minPos.x) * 0.5f;
	const float halfZ = (maxPos.z - minPos.z) * 0.5f;
	const float h = averageHeight;

	for (int i = 0; i < param.debrisPerBuilding; i++) {
		const Vector3 size(Rand(0.02f, 0.07f) * h, Rand(0.015f, 0.05f) * h, Rand(0.02f, 0.07f) * h);
		CutMesh box = CutMesh::MakeBox(size);

		// テクスチャは使わず、コンクリートの色だけにする
		for (CutSubMesh& sub : box.subMeshes) { sub.materialIndex = -1; }

		// ビルの足元の周りに置く
		const float angle = Rand(0.0f, DX_TWO_PI_F);
		const float spread = Rand(0.0f, 0.15f) * h;
		const Vector3 pos(
			center.x + std::cos(angle) * (halfX + spread),
			minPos.y + size.y * 0.2f,
			center.z + std::sin(angle) * (halfZ + spread));

		Vector3 axis(Rand(-1.0f, 1.0f), Rand(-1.0f, 1.0f), Rand(-1.0f, 1.0f));
		if (axis.LengthSq() < 1.0e-4f) { axis = Vector3(0.0f, 1.0f, 0.0f); }
		const Quaternion rot = Quaternion::FromAxisAngle(axis.Normalized(), Rand(0.0f, DX_PI_F));

		for (CutVertex& v : box.vertices) {
			v.pos = rot.Rotate(v.pos) + pos;
			v.normal = rot.Rotate(v.normal);
		}

		Piece piece;
		piece.mesh = std::move(box);
		piece.baseY = minPos.y;
		piece.height = h;
		piece.burn = Rand(0.3f, 0.8f);
		pieces.push_back(std::move(piece));
	}
}

void RuinCity::BakePiece(Piece& piece)
{
	const CutMesh& mesh = piece.mesh;
	piece.vertices.clear();
	piece.batches.clear();
	if (mesh.vertices.empty()) { return; }

	// 切り口(テクスチャのない面)の頂点
	std::vector<bool> isCap(mesh.vertices.size(), false);
	for (const CutSubMesh& sub : mesh.subMeshes) {
		if (sub.materialIndex >= 0) { continue; }
		for (unsigned int index : sub.indices) { isCap[index] = true; }
	}

	const float lightRange = (std::max)(1.0f, param.fireLightRange * averageHeight);

	piece.vertices.resize(mesh.vertices.size());
	for (size_t i = 0; i < mesh.vertices.size(); i++) {
		const CutVertex& src = mesh.vertices[i];
		VERTEX3D& dst = piece.vertices[i];

		// 光の当たり方(裏側も真っ暗にはしない)
		const float light = 0.32f + 0.6f * Saturate(src.normal.Dot(TO_LIGHT)) + 0.12f * Saturate(src.normal.y);

		// すす: 根元と、折れ口の近くほど黒い
		const float t = Saturate((src.pos.y - piece.baseY) / piece.height);
		float soot = Mix(0.65f, 1.0f, SmoothStep(0.0f, 0.15f, t));
		if (piece.broken) {
			const float fromBreak = (piece.breakY - src.pos.y) / (piece.height * 0.35f);
			soot *= Mix(1.0f, Mix(0.2f, 1.0f, SmoothStep(0.0f, 1.0f, fromBreak)), piece.burn);
		}
		else {
			soot *= Mix(1.0f, 0.55f, piece.burn * 0.6f);
		}

		Vector3 color = (isCap[i] ? CAP_COLOR : WALL_COLOR) * (light * (isCap[i] ? 1.0f : soot));

		// 近くの火に照らされる
		for (const Emitter& emitter : emitters) {
			if (!emitter.fire) { continue; }
			const float d = (src.pos - emitter.pos).Length() / lightRange;
			if (d >= 1.0f) { continue; }
			color += FIRE_LIGHT_COLOR * ((1.0f - d) * (1.0f - d) * 0.9f * emitter.power);
		}

		dst.pos = src.pos.ToVECTOR();
		dst.norm = src.normal.ToVECTOR();
		dst.dif = GetColorU8(ToByte(color.x), ToByte(color.y), ToByte(color.z), 255);
		dst.spc = GetColorU8(0, 0, 0, 0);
		dst.u = src.u;
		dst.v = src.v;
		dst.su = 0.0f;
		dst.sv = 0.0f;
	}

	// マテリアルごとに分ける(頂点が多くて16bitで指せないときは、三角形ごとに頂点を並べる)
	constexpr size_t INDEX16_MAX = 65535;
	const bool useIndex16 = piece.vertices.size() <= INDEX16_MAX;
	for (const CutSubMesh& sub : mesh.subMeshes) {
		if (sub.indices.size() < 3) { continue; }

		Piece::Batch batch;
		batch.materialIndex = sub.materialIndex;
		const size_t indexNum = sub.indices.size() / 3 * 3;
		for (size_t i = 0; i < indexNum; i++) {
			if (useIndex16) { batch.indices16.push_back(static_cast<unsigned short>(sub.indices[i])); }
			else { batch.expanded.push_back(piece.vertices[sub.indices[i]]); }
		}
		piece.batches.push_back(std::move(batch));
	}

	// 形はもう使わないので捨てる
	piece.mesh.Clear();
}

void RuinCity::Update(void)
{
	time += FRAME_TIME;
	cameraAngle += param.cameraTurnSpeed * FRAME_TIME;

	// 出す
	for (Emitter& emitter : emitters) {
		emitter.smokeAcc += param.smokeSpawnPerSec * emitter.power * FRAME_TIME;
		while (emitter.smokeAcc >= 1.0f) { emitter.smokeAcc -= 1.0f; Spawn(PARTICLE::Smoke, emitter); }

		if (!emitter.fire) { continue; }

		emitter.fireAcc += param.fireSpawnPerSec * emitter.power * FRAME_TIME;
		while (emitter.fireAcc >= 1.0f) { emitter.fireAcc -= 1.0f; Spawn(PARTICLE::Fire, emitter); }

		emitter.emberAcc += param.emberSpawnPerSec * emitter.power * FRAME_TIME;
		while (emitter.emberAcc >= 1.0f) { emitter.emberAcc -= 1.0f; Spawn(PARTICLE::Ember, emitter); }
	}

	// 動かす(寿命が来たものは、最後のものと入れ替えて消す)
	const float h = averageHeight;
	for (size_t i = 0; i < particles.size();) {
		Particle& p = particles[i];
		p.life -= FRAME_TIME;
		if (p.life <= 0.0f) {
			p = particles.back();
			particles.pop_back();
			continue;
		}

		p.pos += p.vel * FRAME_TIME;
		p.size = (std::max)(0.0f, p.size + p.grow * FRAME_TIME);
		p.angle += p.spin * FRAME_TIME;

		if (p.kind == PARTICLE::Smoke) {
			// 上がるほど、ゆっくりになる
			p.vel.y *= 0.998f;
		}
		else if (p.kind == PARTICLE::Ember) {
			// ふらふら揺れながら上がる
			p.pos.x += std::sin(time * 2.7f + p.seed) * h * 0.02f * FRAME_TIME;
			p.pos.z += std::cos(time * 2.1f + p.seed) * h * 0.02f * FRAME_TIME;
		}
		i++;
	}
}

void RuinCity::Spawn(PARTICLE kind, const Emitter& emitter)
{
	if (static_cast<int>(particles.size()) >= param.particleMax) { return; }

	const float h = averageHeight;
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

void RuinCity::Draw(void)
{
	// 元の設定を覚えておく
	const int fogEnable = GetFogEnable();
	int fogR = 0, fogG = 0, fogB = 0;
	GetFogColor(&fogR, &fogG, &fogB);
	float fogStart = 0.0f, fogEnd = 0.0f;
	GetFogStartEnd(&fogStart, &fogEnd);
	const float fov = GetCameraFov();

	DrawSky();

	// カメラ(街の周りをゆっくり回る)
	const float rad = Deg2Rad(cameraAngle);
	const float distance = cityRadius * param.cameraDistanceRate;
	const Vector3 eye = cityCenter + Vector3(std::cos(rad) * distance, averageHeight * param.cameraHeightRate, std::sin(rad) * distance);
	const Vector3 target = cityCenter + Vector3(0.0f, averageHeight * param.cameraTargetHeightRate, 0.0f);
	SetupCamera_Perspective(Deg2Rad(param.cameraFov));
	SetCameraNearFar(averageHeight * 0.02f, cityRadius * 4.0f);
	SetCameraPositionAndTarget_UpVecY(eye.ToVECTOR(), target.ToVECTOR());
	SetCameraScreenCenter(param.screenCenterX, param.screenCenterY);

	// 光は頂点の色に入れてあるので、ライティングは切る。遠くはもやでかすませる
	SetUseLighting(FALSE);
	SetFogEnable(TRUE);
	SetFogColor(FOG_COLOR[0], FOG_COLOR[1], FOG_COLOR[2]);
	// カメラから街の手前まではくっきり、奥へ行くほどかすむ
	const float viewDistance = (eye - target).Length();
	SetFogStartEnd(viewDistance * param.fogStartRate, viewDistance * param.fogEndRate);
	SetUseZBuffer3D(TRUE);
	SetWriteZBuffer3D(TRUE);

	DrawGround();
	if (floorModel != -1) { MV1DrawModel(floorModel); }
	DrawPieces();
	DrawParticles();

	// 元に戻す
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	SetDrawBright(255, 255, 255);
	SetWriteZBuffer3D(TRUE);
	SetUseLighting(TRUE);
	SetFogEnable(fogEnable);
	SetFogColor(fogR, fogG, fogB);
	SetFogStartEnd(fogStart, fogEnd);
	SetCameraScreenCenter(App::SCREEN_SIZE_X * 0.5f, App::SCREEN_SIZE_Y * 0.5f);
	SetupCamera_Perspective(fov);

	// 後で描く3D(ホログラムのキャラ)が、街の奥行きで隠れないようにする
	ClearDrawScreenZBuffer();
}

void RuinCity::DrawSky(void) const
{
	constexpr int STEP = 3;
	for (int y = 0; y < App::SCREEN_SIZE_Y; y += STEP) {
		// 下の方ほど、火に照らされて赤い
		const float t = std::pow(static_cast<float>(y) / App::SCREEN_SIZE_Y, 1.6f);
		const int r = static_cast<int>(Mix(SKY_TOP[0], SKY_BOTTOM[0], t));
		const int g = static_cast<int>(Mix(SKY_TOP[1], SKY_BOTTOM[1], t));
		const int b = static_cast<int>(Mix(SKY_TOP[2], SKY_BOTTOM[2], t));
		DrawBox(0, y, App::SCREEN_SIZE_X, y + STEP, GetColor(r, g, b), TRUE);
	}
}

void RuinCity::DrawGround(void) const
{
	// 床のモデルより外も、焼けた地面が続いているように見せる(床より少し下に、大きな板を敷く)
	const float size = cityRadius * GROUND_SIZE_RATE;
	const float y = groundY - averageHeight * 0.05f;
	const COLOR_U8 color = GetColorU8(GROUND_COLOR[0], GROUND_COLOR[1], GROUND_COLOR[2], 255);

	VERTEX3D vertex[4]{};
	const float xs[4] = { -size, size, -size, size };
	const float zs[4] = { size, size, -size, -size };
	for (int i = 0; i < 4; i++) {
		vertex[i].pos = VGet(cityCenter.x + xs[i], y, cityCenter.z + zs[i]);
		vertex[i].norm = VGet(0.0f, 1.0f, 0.0f);
		vertex[i].dif = color;
		vertex[i].spc = GetColorU8(0, 0, 0, 0);
	}

	// 上から見て表になる向き
	const unsigned short index[6] = { 0, 1, 2, 2, 1, 3 };
	DrawPolygonIndexed3D(vertex, 4, index, 2, DX_NONE_GRAPH, FALSE);
}

void RuinCity::DrawPieces(void) const
{
	for (const Piece& piece : pieces) {
		for (const Piece::Batch& batch : piece.batches) {
			const int index = batch.materialIndex;
			const int texture = (index >= 0 && index < static_cast<int>(textures.size())) ? textures[index] : DX_NONE_GRAPH;

			if (!batch.indices16.empty()) {
				DrawPolygonIndexed3D(
					piece.vertices.data(), static_cast<int>(piece.vertices.size()),
					batch.indices16.data(), static_cast<int>(batch.indices16.size() / 3),
					texture, TRUE);
			}
			else if (!batch.expanded.empty()) {
				DrawPolygon3D(batch.expanded.data(), static_cast<int>(batch.expanded.size() / 3), texture, TRUE);
			}
		}
	}
}

void RuinCity::DrawParticles(void)
{
	if (smokeTexture == -1 || glowTexture == -1) { return; }

	const Vector3 cameraPos(GetCameraPosition());

	// 煙(重なりが正しく見えるよう、遠いものから描く)
	std::vector<const Particle*> smoke;
	for (const Particle& p : particles) {
		if (p.kind == PARTICLE::Smoke) { smoke.push_back(&p); }
	}
	std::sort(smoke.begin(), smoke.end(), [&](const Particle* a, const Particle* b) {
		return (a->pos - cameraPos).LengthSq() > (b->pos - cameraPos).LengthSq();
	});

	SetWriteZBuffer3D(FALSE);

	for (const Particle* p : smoke) {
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

	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	SetDrawBright(255, 255, 255);
	SetWriteZBuffer3D(TRUE);
}

void RuinCity::Release(void)
{
	pieces.clear();
	emitters.clear();
	particles.clear();
	textures.clear();

	if (smokeTexture != -1) { DeleteGraph(smokeTexture); smokeTexture = -1; }
	if (glowTexture != -1) { DeleteGraph(glowTexture); glowTexture = -1; }

	if (floorModel != -1) { MV1DeleteModel(floorModel); floorModel = -1; }
	if (buildingModel != -1) { MV1DeleteModel(buildingModel); buildingModel = -1; }
}

int RuinCity::MakeSoftTexture(int size, float edgePower, float noiseAmount, unsigned int noiseSeed)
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

float RuinCity::Rand(float min, float max)
{
	std::uniform_real_distribution<float> dist(min, max);
	return dist(random);
}

void RuinCity::GetBounds(const CutMesh& mesh, Vector3& outMin, Vector3& outMax)
{
	outMin = Vector3(FLT_MAX);
	outMax = Vector3(-FLT_MAX);
	for (const CutVertex& v : mesh.vertices) {
		outMin = Vector3((std::min)(outMin.x, v.pos.x), (std::min)(outMin.y, v.pos.y), (std::min)(outMin.z, v.pos.z));
		outMax = Vector3((std::max)(outMax.x, v.pos.x), (std::max)(outMax.y, v.pos.y), (std::max)(outMax.z, v.pos.z));
	}
	if (mesh.vertices.empty()) {
		outMin = Vector3();
		outMax = Vector3();
	}
}
