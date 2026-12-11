#include "FragmentMotion.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <utility>

#include "../../../pch.h"

#include "../../../Manager/Collision/CurrentCollisionManager.h"
#include "../../../Manager/TimeScale/TimeScale.h"

#include "../Transform/Transform.h"

namespace
{
	const Vector3 UP(0.0f, 1.0f, 0.0f);
	const Vector3 DOWN(0.0f, -1.0f, 0.0f);

	// 重力（1フレームあたり）と、落ちる速さの上限
	constexpr float GRAVITY = 0.9f;
	constexpr float FALL_MAX = 100.0f;

	// 床を探す距離
	constexpr float FLOOR_DISTANCE = 100000.0f;

	// 切り口がこれより立っていたら、滑らせずに押し出して倒す（切り口の法線のY）
	constexpr float STEEP_LIMIT = 0.25f;

	// 切り口がこれより急なら、滑り落ちたあと外側へ倒す（切り口の法線のY）
	constexpr float STEEP_TOPPLE = 0.85f;

	// 滑り始めの速さ・平らでも滑る加速・速さの上限
	constexpr float SLIDE_START = 4.0f;
	constexpr float SLIDE_ACCEL = 0.3f;
	constexpr float SLIDE_MAX = 40.0f;

	// 縦切りで押し出す速さ
	constexpr float PUSH_OUT = 5.0f;

	// 落ちている間に傾く速さ（ラジアン/フレーム）
	constexpr float FALL_TILT = 0.015f;

	// 床を滑る間に残る速さの割合（1フレームあたり）
	constexpr float FLOOR_FRICTION = 0.9f;

	// 倒れる速さの上限（ラジアン/フレーム）と、向きが変わったときに残る割合
	constexpr float TOPPLE_MAX = 0.06f;
	constexpr float TOPPLE_HIT_RATE = 0.3f;

	// 幅に対してこれ以上高ければ、外側へ倒す
	constexpr float TALL_RATE = 1.2f;

	// 滑る・倒れるのを打ち切る時間（フレーム）
	constexpr float SLIDE_LIMIT = 240.0f;
	constexpr float SETTLE_LIMIT = 400.0f;

	// これより床が低くなったら、支えがなくなったとみなす
	constexpr float SUPPORT_LOST = 10.0f;

	Vector3 Horizontal(const Vector3& v) { return Vector3(v.x, 0.0f, v.z); }

	float MaxAlong(const std::vector<Vector3>& points, const Vector3& dir)
	{
		float result = -FLT_MAX;
		for (const Vector3& p : points) { result = (std::max)(result, p.Dot(dir)); }
		return result;
	}

	float MinAlong(const std::vector<Vector3>& points, const Vector3& dir)
	{
		float result = FLT_MAX;
		for (const Vector3& p : points) { result = (std::min)(result, p.Dot(dir)); }
		return result;
	}
}

FragmentMotion::FragmentMotion(void) :
	state(STATE::Fall),
	cutPlane(),
	cutDir(),
	stumpEdge(),
	stump(nullptr),
	localCenter(),
	size(1.0f),
	velocity(),
	outDir(1.0f, 0.0f, 0.0f),
	slideDir(),
	slideSpeed(0.0f),
	edgeLimit(0.0f),
	floorHeight(0.0f),
	floorLimit(0.0f),
	forceTopple(false),
	toppleSpeed(0.0f),
	toppleDir(),
	stateTime(0.0f)
{
}

void FragmentMotion::SetCut(const CutPlane& plane, const Vector3& dir, std::vector<Vector3> edge, const ActorBase* stumpActor)
{
	cutPlane = plane;
	cutDir = dir;
	stumpEdge = std::move(edge);
	stump = stumpActor;
}

void FragmentMotion::Reset(const Transform& trans, const CutMesh& mesh)
{
	const std::vector<Vector3> points = WorldPoints(trans, mesh);

	localCenter = CalcCenter(mesh);

	const Vector3 extent(
		MaxAlong(points, Vector3(1.0f, 0.0f, 0.0f)) - MinAlong(points, Vector3(1.0f, 0.0f, 0.0f)),
		MaxAlong(points, UP) - MinAlong(points, UP),
		MaxAlong(points, Vector3(0.0f, 0.0f, 1.0f)) - MinAlong(points, Vector3(0.0f, 0.0f, 1.0f)));
	size = (std::max)(1.0f, extent.Length());

	floorLimit = LowestOf(points);
	floorHeight = floorLimit;

	velocity = Vector3();
	forceTopple = false;
	toppleSpeed = 0.0f;
	toppleDir = Vector3();
}

bool FragmentMotion::Start(const Transform& trans, const CutMesh& mesh)
{
	if (mesh.vertices.empty()) { return false; }

	Reset(trans, mesh);

	if (!UpdateFloor(ToWorld(trans, localCenter))) { return false; }

	// 切り口から断片へ向かう方向
	const Vector3 away = cutPlane.normal * -1.0f;

	// 離れる水平方向。切り口がほぼ水平なら、刃が進んだ方向
	outDir = Horizontal(away);
	if (outDir.Length() < 0.1f) { outDir = Horizontal(cutDir); }
	outDir = (outDir.Length() < 0.001f) ? Vector3(1.0f, 0.0f, 0.0f) : outDir.Normalized();

	const std::vector<Vector3> points = WorldPoints(trans, mesh);

	if (away.y >= STEEP_LIMIT && !stumpEdge.empty()) {

		// 切り株の上に乗っているので、切り口に沿って滑らせる
		slideDir = (outDir - away * outDir.Dot(away)).Normalized();
		slideSpeed = SLIDE_START;
		edgeLimit = MaxAlong(stumpEdge, outDir);

		// 急な切り口では、着地したあと切り株の側へ倒れ込まないよう、外側へ倒す
		forceTopple = away.y < STEEP_TOPPLE;

		ChangeState(STATE::Slide);
		return true;
	}

	// 切り口が立っているので、外側へ押し出す。背が高ければ倒す
	velocity = outDir * PUSH_OUT;

	const float height = MaxAlong(points, UP) - MinAlong(points, UP);
	const float depth = MaxAlong(points, outDir) - MinAlong(points, outDir);
	forceTopple = height > depth * TALL_RATE;

	ChangeState(STATE::Fall);
	return true;
}

void FragmentMotion::StartFall(const Transform& trans, const CutMesh& mesh)
{
	if (mesh.vertices.empty()) { return; }

	Reset(trans, mesh);
	UpdateFloor(ToWorld(trans, localCenter));
	ChangeState(STATE::Fall);
}

bool FragmentMotion::Update(Transform& trans, const CutMesh& mesh)
{
	const float timeScale = TimeScale::Get();
	if (timeScale <= 0.0f || mesh.vertices.empty()) { return false; }

	stateTime += timeScale;

	switch (state) {
	case STATE::Slide:	UpdateSlide(trans, mesh, timeScale);	break;
	case STATE::Fall:	UpdateFall(trans, mesh, timeScale);		break;
	case STATE::Settle:	return UpdateSettle(trans, mesh, timeScale);
	}

	return false;
}

bool FragmentMotion::IsSupportLost(const Transform& trans, const ActorBase* self) const
{
	if (!CurrentCollisionManager::Exists()) { return false; }

	RaycastHit hit;
	return CurrentCollisionManager::Get().RaycastObstacle(ToWorld(trans, localCenter), DOWN, FLOOR_DISTANCE, hit, stump, self)
		&& hit.point.y < floorHeight - SUPPORT_LOST;
}

void FragmentMotion::ChangeState(STATE next)
{
	state = next;
	stateTime = 0.0f;
}

void FragmentMotion::UpdateSlide(Transform& trans, const CutMesh& mesh, float timeScale)
{
	const std::vector<Vector3> points = WorldPoints(trans, mesh);
	const Vector3 center = ToWorld(trans, localCenter);

	slideSpeed = (std::min)(SLIDE_MAX, slideSpeed + (SLIDE_ACCEL + GRAVITY * (std::max)(0.0f, -slideDir.y)) * timeScale);

	const Vector3 move = slideDir * (slideSpeed * timeScale);

	// 壁にぶつかったら、そこから落とす
	if (IsWallAhead(points, center, move)) {
		ChangeState(STATE::Fall);
		return;
	}

	UpdateFloor(center);

	if (TryLand(trans, points, move.y)) {
		velocity = Horizontal(slideDir) * slideSpeed;
		return;
	}

	trans.pos += move;

	// 重心が切り株の端を越えたら落ちる
	if ((center + move).Dot(outDir) > edgeLimit || stateTime > SLIDE_LIMIT) {
		velocity = slideDir * slideSpeed;
		ChangeState(STATE::Fall);
	}
}

void FragmentMotion::UpdateFall(Transform& trans, const CutMesh& mesh, float timeScale)
{
	const Vector3 center = ToWorld(trans, localCenter);

	velocity.y = (std::max)(-FALL_MAX, velocity.y - GRAVITY * timeScale);

	// 横に動いている間は、進む方向へ傾ける
	const Vector3 side = Horizontal(velocity);
	if (side.Length() > 0.1f && stateTime > timeScale) {
		Rotate(trans, center, side.Normalized(), FALL_TILT * timeScale);
	}

	const std::vector<Vector3> points = WorldPoints(trans, mesh);

	if (IsWallAhead(points, center, velocity * timeScale)) { velocity = Vector3(0.0f, velocity.y, 0.0f); }

	UpdateFloor(center);

	if (TryLand(trans, points, velocity.y * timeScale)) { return; }

	trans.pos += velocity * timeScale;
}

bool FragmentMotion::UpdateSettle(Transform& trans, const CutMesh& mesh, float timeScale)
{
	if (stateTime > SETTLE_LIMIT) { return true; }

	std::vector<Vector3> points = WorldPoints(trans, mesh);
	Vector3 center = ToWorld(trans, localCenter);

	// 着地の勢いで、少し床を滑る
	const Vector3 slide = velocity * timeScale;
	const bool sliding = velocity.Length() > 0.5f && !IsWallAhead(points, center, slide);
	if (sliding) {
		trans.pos += slide;
		center += slide;
		for (Vector3& p : points) { p += slide; }
		velocity = velocity * std::pow(FLOOR_FRICTION, timeScale);
	}
	else { velocity = Vector3(); }

	// 床に触れている頂点
	const float contactRange = (std::max)(1.0f, size * 0.005f);
	std::vector<Vector3> contacts;
	for (const Vector3& p : points) {
		if (p.y <= floorHeight + contactRange) { contacts.push_back(p); }
	}

	// 床から浮いていたら、床まで下ろす
	if (contacts.empty()) {
		trans.pos.y += floorHeight - LowestOf(points);
		return false;
	}

	// 支点と、倒れる方向
	Vector3 pivot;
	Vector3 dir;

	if (forceTopple) {
		pivot = contacts[0];
		for (const Vector3& p : contacts) {
			if (p.Dot(outDir) > pivot.Dot(outDir)) { pivot = p; }
		}
		// 重心が支点を越えたら、あとは自然に倒れる
		if ((center - pivot).Dot(outDir) > 0.0f) { forceTopple = false; }
		dir = outDir;
	}

	float lean = 0.0f;
	if (!forceTopple) {

		const bool stable = ClosestSupport(contacts, center, pivot);
		dir = Horizontal(center - pivot);
		lean = dir.Length();

		// 重心が支えの中にあれば安定
		if (stable) {
			toppleSpeed = 0.0f;
			return !sliding;
		}

		// 支点の真上でつり合って止まらないよう、今の向きへ（なければ外側へ）倒し続ける
		const float leanMin = size * 0.005f;
		if (lean < leanMin) {
			dir = (toppleDir.Length() > 0.5f) ? toppleDir : outDir;
			lean = leanMin;
		}
		dir = dir.Normalized();
	}

	// 向きが変わった（別の角が着いた）ら、勢いを失う
	if (dir.Dot(toppleDir) < 0.5f) { toppleSpeed *= TOPPLE_HIT_RATE; }
	toppleDir = dir;

	const float radius = (std::max)(1.0f, (center - pivot).Length());
	const float accel = forceTopple ? GRAVITY * 0.25f / radius : GRAVITY * 0.75f * lean / (radius * radius);
	toppleSpeed = (std::min)(TOPPLE_MAX, toppleSpeed + accel * timeScale);

	float angle = toppleSpeed * timeScale;

	// 床にめり込まない角度まで戻す
	const Vector3 axis = UP.Cross(dir);
	const float depthMax = contactRange * 0.5f;
	const float limit = (std::min)(floorHeight, LowestOf(points)) - depthMax;

	auto lowestAt = [&](float a) {
		const MATRIX mat = Quaternion::FromAxisAngle(axis, a).ToMatrix();
		float lowest = FLT_MAX;
		for (const Vector3& p : points) {
			lowest = (std::min)(lowest, pivot.y + VTransform((p - pivot).ToVECTOR(), mat).y);
		}
		return lowest;
	};

	bool grounded = false;
	if (lowestAt(angle) < limit) {
		float low = 0.0f;
		float high = angle;
		for (int i = 0; i < 8; i++) {
			const float middle = (low + high) * 0.5f;
			if (lowestAt(middle) < limit) { high = middle; }
			else { low = middle; }
		}
		angle = low;
		grounded = true;
	}

	// 一番遠い頂点がビルなどにぶつかるなら、寄りかかって止まる
	Vector3 tip = points[0];
	for (const Vector3& p : points) {
		if ((p - pivot).LengthSq() > (tip - pivot).LengthSq()) { tip = p; }
	}
	const Vector3 tipMove = pivot + Quaternion::FromAxisAngle(axis, angle).Rotate(tip - pivot) - tip;

	RaycastHit hit;
	if (tipMove.Length() > 0.1f && CurrentCollisionManager::Exists() &&
		CurrentCollisionManager::Get().RaycastObstacle(tip, tipMove, tipMove.Length(), hit, stump) &&
		std::fabs(hit.normal.y) < 0.7f) {
		return true;
	}

	Rotate(trans, pivot, dir, angle);

	// 一番低い頂点を床に合わせる
	trans.pos.y += floorHeight - LowestOf(WorldPoints(trans, mesh));
	if (grounded) {
		toppleSpeed *= TOPPLE_HIT_RATE;
	}

	return false;
}

bool FragmentMotion::UpdateFloor(const Vector3& center)
{
	if (!CurrentCollisionManager::Exists()) { return false; }

	RaycastHit hit;
	if (!CurrentCollisionManager::Get().RaycastObstacle(center, DOWN, FLOOR_DISTANCE, hit, stump)) { return false; }

	floorHeight = (std::min)(hit.point.y, floorLimit);
	return true;
}

bool FragmentMotion::IsWallAhead(const std::vector<Vector3>& points, const Vector3& center, const Vector3& move) const
{
	const Vector3 side = Horizontal(move);
	const float length = side.Length();
	if (length < 0.1f || !CurrentCollisionManager::Exists()) { return false; }

	const Vector3 dir = side / length;

	// 重心から、進む側の端まで
	const float reach = (std::max)(0.0f, MaxAlong(points, dir) - center.Dot(dir));

	RaycastHit hit;
	return CurrentCollisionManager::Get().RaycastObstacle(center, dir, reach + length, hit, stump)
		&& std::fabs(hit.normal.y) < 0.7f;
}

bool FragmentMotion::TryLand(Transform& trans, const std::vector<Vector3>& points, float moveY)
{
	const float lowest = LowestOf(points);
	if (lowest + moveY > floorHeight) { return false; }

	trans.pos.y += floorHeight - lowest;

	velocity = Horizontal(velocity);
	toppleSpeed = 0.0f;
	ChangeState(STATE::Settle);

	return true;
}

std::vector<Vector3> FragmentMotion::WorldPoints(const Transform& trans, const CutMesh& mesh)
{
	const MATRIX mat = trans.GetWorldMatrix();

	std::vector<Vector3> points;
	points.reserve(mesh.vertices.size());
	for (const CutVertex& v : mesh.vertices) { points.emplace_back(VTransform(v.pos.ToVECTOR(), mat)); }

	return points;
}

Vector3 FragmentMotion::ToWorld(const Transform& trans, const Vector3& local)
{
	return Vector3(VTransform(local.ToVECTOR(), trans.GetWorldMatrix()));
}

Vector3 FragmentMotion::CalcCenter(const CutMesh& mesh)
{
	// 三角形の面積で重みを付けた平均
	Vector3 sum;
	float total = 0.0f;

	for (const CutSubMesh& sub : mesh.subMeshes) {
		for (size_t i = 0; i + 2 < sub.indices.size(); i += 3) {

			const Vector3& a = mesh.vertices[sub.indices[i]].pos;
			const Vector3& b = mesh.vertices[sub.indices[i + 1]].pos;
			const Vector3& c = mesh.vertices[sub.indices[i + 2]].pos;

			const float area = (b - a).Cross(c - a).Length();
			sum += (a + b + c) * (area / 3.0f);
			total += area;
		}
	}

	return (total > 0.0f) ? sum / total : Vector3();
}

float FragmentMotion::LowestOf(const std::vector<Vector3>& points)
{
	return MinAlong(points, UP);
}

void FragmentMotion::Rotate(Transform& trans, const Vector3& pivot, const Vector3& dir, float angle)
{
	const Quaternion step = Quaternion::FromAxisAngle(UP.Cross(dir), angle);

	trans.pos = pivot + step.Rotate(trans.pos - pivot);
	trans.SetRotation(step * trans.rotation);
}

bool FragmentMotion::ClosestSupport(const std::vector<Vector3>& contacts, const Vector3& center, Vector3& closest)
{
	// 接地点を囲む凸包を作る（XZ平面）
	std::vector<Vector3> sorted = contacts;
	std::sort(sorted.begin(), sorted.end(), [](const Vector3& a, const Vector3& b) {
		return (a.x != b.x) ? a.x < b.x : a.z < b.z;
	});

	auto turn = [](const Vector3& o, const Vector3& a, const Vector3& b) {
		return (a.x - o.x) * (b.z - o.z) - (a.z - o.z) * (b.x - o.x);
	};

	std::vector<Vector3> hull;
	for (int side = 0; side < 2; side++) {

		const size_t start = hull.size();
		for (const Vector3& p : sorted) {
			while (hull.size() >= start + 2 && turn(hull[hull.size() - 2], hull.back(), p) <= 0.0f) { hull.pop_back(); }
			hull.push_back(p);
		}
		hull.pop_back();
		std::reverse(sorted.begin(), sorted.end());
	}

	if (hull.empty()) { hull.push_back(sorted[0]); }

	// 凸包の辺のうち、重心に一番近い点を探す
	bool inside = hull.size() >= 3;
	float nearest = FLT_MAX;

	for (size_t i = 0; i < hull.size(); i++) {

		const Vector3& a = hull[i];
		const Vector3& b = hull[(i + 1) % hull.size()];

		if (turn(a, b, center) < 0.0f) { inside = false; }

		const Vector3 edge = Horizontal(b - a);
		const float lengthSq = edge.LengthSq();
		const float rate = (lengthSq > 0.0001f)
			? (std::max)(0.0f, (std::min)(1.0f, Horizontal(center - a).Dot(edge) / lengthSq)) : 0.0f;

		const Vector3 point = a + (b - a) * rate;
		const float distance = Horizontal(center - point).LengthSq();
		if (distance < nearest) {
			nearest = distance;
			closest = point;
		}
	}

	return inside;
}