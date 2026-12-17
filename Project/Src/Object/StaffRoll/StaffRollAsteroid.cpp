#include "StaffRollAsteroid.h"

#include <algorithm>
#include <cfloat>
#include <cmath>

#include "../../Utility/Utility.h"

#include "StaffRollParams.h"

namespace
{
	// 本編のアステロイドと同じモデルと軌跡の色(ShooterConfig の既定値)
	constexpr const char* MODEL_PATH = "Data/Model/Weapon/Asteroid.mv1";
	constexpr unsigned int TRAIL_COLOR = 0x78ffdc;

	// 軌跡として覚えておく数
	constexpr int TRAIL_MAX = 10;

	// 1回に進める距離の上限(速い弾がブロックをすり抜けないよう、これより長ければ分けて進める)
	constexpr float STEP_MAX = 8.0f;

	// 画面の端から、これだけ出たら消す
	constexpr float OUT_MARGIN = 100.0f;

	float RandF(float min, float max)
	{
		constexpr int RESOLUTION = 10000;
		return min + (max - min) * static_cast<float>(GetRand(RESOLUTION)) / RESOLUTION;
	}
}

StaffRollAsteroid::StaffRollAsteroid(void) :
	model(-1),
	modelScale(1.0f),
	modelCenter(),
	radius(0.0f),
	cooldown(0),
	spin(0.0f)
{
}

void StaffRollAsteroid::Load(const StaffRollParams& param)
{
	// 大きさを測るので、読み終わるまで待つ(本編の Asteroid と同じく、ここだけ同期で読む)
	const int prevAsync = GetUseASyncLoadFlag();
	SetUseASyncLoadFlag(FALSE);
	model = MV1LoadModel(MODEL_PATH);
	SetUseASyncLoadFlag(prevAsync);

	radius = param.asteroidSize * 0.5f;
	spin = Deg2Rad(param.asteroidSpin);

	// モデルの一番長い辺を測って、弾の大きさに合わせる倍率を求める
	modelScale = 1.0f;
	modelCenter = VGet(0.0f, 0.0f, 0.0f);
	if (model < 0) { return; }

	// 参照用メッシュで測る(フレームの拡大縮小・移動を掛けた後の形になる)
	// MV1GetMeshMaxPosition などは、フレームの変換を掛ける前の値なので、FBXのモデルだと大きさを見誤る
	MV1SetMatrix(model, MGetIdent());
	MV1SetupReferenceMesh(model, -1, TRUE);
	const MV1_REF_POLYGONLIST ref = MV1GetReferenceMesh(model, -1, TRUE);
	const VECTOR minPos = ref.MinPosition;
	const VECTOR maxPos = ref.MaxPosition;
	MV1TerminateReferenceMesh(model, -1, TRUE);

	const float longest = (std::max)({ maxPos.x - minPos.x, maxPos.y - minPos.y, maxPos.z - minPos.z });
	if (ref.PolygonNum <= 0 || longest <= 0.0f) { return; }

	modelScale = param.asteroidSize / longest;

	// モデルの原点が真ん中に無くても、弾の位置を中心に回るように、中心のずれを覚えておく
	modelCenter = VScale(VAdd(minPos, maxPos), 0.5f);
}

void StaffRollAsteroid::Init(int maxCount)
{
	bullets.assign(maxCount, Bullet());
	cooldown = 0;
}

bool StaffRollAsteroid::UpdateCooldown(void)
{
	if (cooldown > 0) { cooldown--; }
	return cooldown <= 0;
}

void StaffRollAsteroid::Fire(const StaffRollParams& param, const VECTOR& pos, float dirX)
{
	const int count = (std::max)(1, param.asteroidCount);

	for (int n = 0; n < count; n++) {
		// 空いている弾を探す(無ければ、その分は撃たない)
		auto it = std::find_if(bullets.begin(), bullets.end(), [](const Bullet& b) { return !b.active; });
		if (it == bullets.end()) { break; }

		Bullet& b = *it;

		// 上下に扇状に広げる(1発なら真横)
		const float t = (count > 1) ? static_cast<float>(n) / (count - 1) * 2.0f - 1.0f : 0.0f;
		const float angle = Deg2Rad(param.asteroidSpreadDeg) * t;

		b.active = true;
		b.pos = pos;
		b.dir = VGet(std::cos(angle) * dirX, std::sin(angle), 0.0f);
		b.speed = param.asteroidStartSpeed;
		b.speedRate = 1.0f + RandF(-1.0f, 1.0f) * param.asteroidSpeedSpread;
		b.flown = 0.0f;
		b.angle = VGet(RandF(0.0f, DX_TWO_PI_F), RandF(0.0f, DX_TWO_PI_F), 0.0f);
		b.trail.clear();
	}

	cooldown = param.asteroidCooldown;
}

void StaffRollAsteroid::Update(const StaffRollParams& param, const HitFunc& hit, float halfW)
{
	for (Bullet& b : bullets) {
		if (!b.active) { continue; }

		// 本編と同じく、飛びながら加速する
		b.speed = (std::min)(b.speed + param.asteroidAccel * b.speedRate, param.asteroidMaxSpeed * b.speedRate);

		// 速い時は何回かに分けて進め、そのたびに当たりを調べる
		const int steps = (std::max)(1, static_cast<int>(std::ceil(b.speed / STEP_MAX)));
		const float stepLength = b.speed / steps;
		for (int i = 0; i < steps; i++) {
			b.pos = VAdd(b.pos, VScale(b.dir, stepLength));
			if (hit(b.pos, radius)) {
				b.active = false;
				break;
			}
		}
		if (!b.active) { continue; }

		b.flown += b.speed;
		b.angle = VAdd(b.angle, VGet(spin, spin * 0.7f, 0.0f));

		// 軌跡を覚える
		b.trail.push_front(b.pos);
		if (static_cast<int>(b.trail.size()) > TRAIL_MAX) { b.trail.pop_back(); }

		// 決めた距離を飛んだか、画面から大きく出たら消す
		if (b.flown >= param.asteroidRange || std::fabs(b.pos.x) > halfW + OUT_MARGIN) { b.active = false; }
	}
}

void StaffRollAsteroid::Draw(void) const
{
	if (model < 0) { return; }

	// 弾(1つのモデルを、位置を変えながら何回も描く)
	for (const Bullet& b : bullets) {
		if (!b.active) { continue; }

		// 中心を原点へ動かしてから、縮める → 回す → 弾の位置へ
		MATRIX mat = MGetTranslate(VScale(modelCenter, -1.0f));
		mat = MMult(mat, MGetScale(VGet(modelScale, modelScale, modelScale)));
		mat = MMult(mat, MGetRotX(b.angle.x));
		mat = MMult(mat, MGetRotY(b.angle.y));
		mat = MMult(mat, MGetTranslate(b.pos));
		MV1SetMatrix(model, mat);
		MV1DrawModel(model);
	}

	// 軌跡(本編と同じく、加算合成で古いほど薄くする)
	SetWriteZBuffer3D(FALSE);
	for (const Bullet& b : bullets) {
		if (!b.active) { continue; }

		for (size_t i = 0; i + 1 < b.trail.size(); i++) {
			const float rate = 1.0f - static_cast<float>(i) / TRAIL_MAX;
			SetDrawBlendMode(DX_BLENDMODE_ADD, static_cast<int>(255 * rate));
			DrawLine3D(b.trail[i], b.trail[i + 1], TRAIL_COLOR);
		}
	}
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	SetWriteZBuffer3D(TRUE);
}

void StaffRollAsteroid::Release(void)
{
	if (model >= 0) {
		MV1DeleteModel(model);
		model = -1;
	}
	bullets.clear();
}
