#include "EnemyAirState.h"

#include <algorithm>
#include <cmath>

#include "../../../Manager/TimeScale/TimeScale.h"

#include "../../Common/MotionController/GroundMotionController.h"

namespace
{
	// 続けて跳ぶ間隔(フレーム)
	constexpr float HOP_COOLDOWN = 15.0f;

	// 目標との高さの差がこれより大きければ登る / これより小さければ普通のジャンプで届く
	constexpr float CLIMB_HEIGHT = 100.0f;
	constexpr float JUMP_HEIGHT = 350.0f;

	// 壁を調べる距離(止まっている時の距離と、速さ1あたりに足す距離)
	constexpr float WALL_LOOK = 150.0f;
	constexpr float WALL_LOOK_PER_SPEED = 10.0f;

	// 壁を調べる高さ(足元・腰・頭)
	constexpr float WALL_HEIGHTS[] = { 10.0f, 110.0f, 210.0f };

	// 足場があるとみなす、足元からの深さ
	constexpr float FLOOR_DEPTH = 250.0f;

	// 1回跳んでこれだけ登れなければ失敗とみなす / 続けて失敗したら、横へ回り込む回数と時間
	constexpr float HOP_MIN_RISE = 100.0f;
	constexpr int HOP_FAIL_MAX = 3;
	constexpr float SIDE_FRAMES = 90.0f;

	// 遠い目標へ向けて跳ぶ時の傾き
	constexpr float HOP_TILT = 0.5f;
	constexpr float HOP_TILT_DISTANCE = 600.0f;
}

EnemyAirState::EnemyAirState(const Params& params, GroundMotionController& motion, const Callbacks& callbacks) :
	params(params),
	motion(motion),
	callbacks(callbacks),
	hopCooldown(0.0f),
	lastHopHeight(-1.0e9f),
	failCount(0),
	sideTimer(0.0f),
	sideSign(1.0f),
	sideDir(),
	goalDir(),
	anime(ANIME::None)
{
}

void EnemyAirState::OwnStateConditionUpdate(void)
{
	if (callbacks.isNeeded()) { OwnChangeState(); }
}

void EnemyAirState::Enter(void)
{
	motion.SetMoveSpeed(params.moveSpeed);

	hopCooldown = 0.0f;
	lastHopHeight = -1.0e9f;
	failCount = 0;
	sideTimer = 0.0f;

	anime = ANIME::None;
}

void EnemyAirState::Update(void)
{
	const float timeScale = TimeScale::Get();
	if (timeScale <= 0.0f) { return; }

	const bool grounded = motion.IsGrounded();

	// 目標も自分も地上に戻ったら、経路探索を使う追跡へ戻る
	if (grounded && !callbacks.isNeeded())
	{
		callbacks.onFinished();
		return;
	}

	hopCooldown -= timeScale;
	sideTimer -= timeScale;

	// 少し浮いただけでは空中の動きにしない
	const bool air = !grounded && std::abs(callbacks.getVelocity().y) > 5.0f;

	const Vector3 toGoal = callbacks.getGoal() - callbacks.getPos();
	const Vector3 flat(toGoal.x, 0.0f, toGoal.z);
	const float distance = flat.Length();

	// 目標のそばで止まっている間は、待機のアニメーションにする
	if (air) { PlayAnime(ANIME::Air); }
	else { PlayAnime(distance > params.stopDistance ? ANIME::Run : ANIME::Idle); }

	Vector3 dir = (distance > 1.0f) ? flat / distance : Vector3();

	// 登れない場所では、横へ回り込む
	goalDir = dir;
	if (sideTimer > 0.0f) { dir = sideDir; }

	const bool wall = IsWallAhead(dir, distance);

	if (grounded) { UpdateGround(dir, distance, toGoal.y, wall); }
	else { UpdateAir(dir, distance, toGoal.y, wall); }
}

void EnemyAirState::PlayAnime(ANIME next)
{
	if (anime == next) { return; }

	anime = next;
	if (next == ANIME::Air) { callbacks.playAnimeAir(); }
	else if (next == ANIME::Run) { callbacks.playAnimeRun(); }
	else { callbacks.playAnimeIdle(); }
}

void EnemyAirState::UpdateGround(const Vector3& dir, float distance, float rise, bool wall)
{
	const bool climb = wall || (rise > CLIMB_HEIGHT && distance < params.climbDistance);

	if (climb && hopCooldown <= 0.0f)
	{
		// 低い段差なら、普通のジャンプで足りる
		if (!wall && rise < JUMP_HEIGHT && motion.TryJump())
		{
			hopCooldown = HOP_COOLDOWN;
			return;
		}

		Hop(Vector3(), true);
		return;
	}

	if (distance > params.stopDistance) { motion.ApplyInput(dir); }
	else { motion.FaceDirection(dir); }
}

void EnemyAirState::UpdateAir(const Vector3& dir, float distance, float rise, bool wall)
{
	const bool falling = callbacks.getVelocity().y <= 0.0f;

	if (wall)
	{
		// 壁を越えるまで、前へは進まずに登る
		motion.ApplyInput(dir * -0.1f);
		motion.FaceDirection(dir);
		if (falling && hopCooldown <= 0.0f) { Hop(Vector3(), true); }
		return;
	}

	if (distance > params.stopDistance) { motion.ApplyInput(dir); }
	else { motion.FaceDirection(dir); }

	if (!falling || hopCooldown > 0.0f) { return; }

	// 目標より低くなりそうなら、踏み直して高さを保つ(足場があって届く高さなら、そのまま着地する)
	const bool floor = callbacks.isBlocked(callbacks.getPos() + Vector3(0.0f, 50.0f, 0.0f), Vector3(0.0f, -1.0f, 0.0f), 50.0f + FLOOR_DEPTH);
	const bool low = floor ? (rise > CLIMB_HEIGHT && distance < params.climbDistance) : rise > -30.0f;
	if (low && (distance > params.stopDistance || rise > CLIMB_HEIGHT))
	{
		Hop(distance > HOP_TILT_DISTANCE ? dir * HOP_TILT : Vector3(), rise > CLIMB_HEIGHT);
	}
}

bool EnemyAirState::IsWallAhead(const Vector3& dir, float distance) const
{
	if (dir.LengthSq() < 0.5f) { return false; }

	const Vector3 pos = callbacks.getPos();
	const Vector3 velocity = callbacks.getVelocity();
	const float speed = std::sqrt(velocity.x * velocity.x + velocity.z * velocity.z);

	// 目標より奥の壁は気にしない(回り込んでいる間は、目標の距離は関係ない)
	float look = WALL_LOOK + speed * WALL_LOOK_PER_SPEED;
	if (sideTimer <= 0.0f) { look = (std::min)(look, distance); }

	for (float height : WALL_HEIGHTS)
	{
		if (callbacks.isBlocked(pos + Vector3(0.0f, height, 0.0f), dir, look)) { return true; }
	}
	return false;
}

void EnemyAirState::Hop(const Vector3& tilt, bool climbing)
{
	const float height = callbacks.getPos().y;

	// 天井などに当たって登れていない時は、横へ回り込む(回り込んでいる間は、向きを変えないように数えない)
	failCount = (climbing && sideTimer <= 0.0f && lastHopHeight > -1.0e8f && height - lastHopHeight < HOP_MIN_RISE) ? failCount + 1 : 0;
	lastHopHeight = height;
	if (failCount >= HOP_FAIL_MAX)
	{
		failCount = 0;
		sideTimer = SIDE_FRAMES;
		sideSign = -sideSign;

		// 壁から少し離れながら、横へまっすぐ進む
		sideDir = Vector3(goalDir.z * sideSign, 0.0f, -goalDir.x * sideSign) - goalDir * 0.5f;
		sideDir = (sideDir.LengthSq() > 0.01f) ? sideDir.Normalized() : Vector3(1.0f, 0.0f, 0.0f);
	}

	hopCooldown = HOP_COOLDOWN;
	callbacks.hop(tilt);
}