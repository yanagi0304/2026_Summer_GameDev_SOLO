#include "Asteroid.h"

#include <algorithm>
#include <cmath>

#include "../../Common/Collider/BoxCollider.h"
#include "../../Common/CharacterBase/CharacterBase.h"
#include "../../../Manager/TimeScale/TimeScale.h"

static int glowGraph = -1;

static int MakeGlowGraph(void)
{
	const int size = 128;
	const int soft = MakeARGB8ColorSoftImage(size, size);

	for (int y = 0; y < size; y++) {
		for (int x = 0; x < size; x++) {
			// 中心からの距離(0=中心, 1=端)
			const float dx = (x - size * 0.5f) / (size * 0.5f);
			const float dy = (y - size * 0.5f) / (size * 0.5f);
			const float d = (std::min)(1.0f, std::sqrt(dx * dx + dy * dy));

			// 中心が明るく、外側へなめらかに消える
			const float a = std::pow(1.0f - d, 2.0f);

			DrawPixelSoftImage(soft, x, y, 255, 255, 255, static_cast<int>(a * 255));
		}
	}

	const int graph = CreateGraphFromSoftImage(soft);
	DeleteSoftImage(soft);
	return graph;
}

Asteroid::Asteroid(const Transform& ownerTrans, const ShooterConfig& config, const DecreaseTrionFunc& decreaseTrion) :
	WeaponBase(ownerTrans, config.parameterPath, decreaseTrion),

	state_(STATE::Hold),
	moveDir_(Vector3::Zonly(1.0f)),
	trail_(),
	baseScale(GetParameter("Init", "scale")),
	config(config)
{
}

void Asteroid::Load(void)
{
	static int sourceModel = -1;
	if (sourceModel < 0) {
		// 複製元は非同期読み込み中だと使えないため、ここだけ同期で読む
		const int prevAsync = GetUseASyncLoadFlag();
		SetUseASyncLoadFlag(FALSE);
		sourceModel = MV1LoadModel("Data/Model/Weapon/Asteroid.mv1");
		SetUseASyncLoadFlag(prevAsync);
	}

	if (glowGraph < 0) { glowGraph = MakeGlowGraph(); }

	trans.Duplicate(sourceModel);

	// 色を掛ける(複製したモデルごとに設定できる)
	MV1SetDifColorScale(trans.model, GetColorF(config.tint.x, config.tint.y, config.tint.z, 1.0f));

	AddCollider(new BoxCollider(config.bulletTag, GetParameterToVector3("Collider", "Size"), Vector3(0.0f, 0.0f, 0.0f)));

	SetIsDraw(false);
	SetJudgeFlg(false);
	SetContactResponseEnabled(config.contactResponse);

	EnablePhysics();

	// 更新を有効にする(WeaponBase::Update は有効でないと動かない)。
	// 描画・当たり判定は OnEquip で切るので、この後で手元の状態にそろえる
	SetIsActive(true);
	SetIsDraw(false);
	SetJudgeFlg(false);
}

void Asteroid::Appear(void)
{
	// 更新・描画・当たり判定をオンにする
	SetIsDraw(true);
	SetJudgeFlg(true);
	// 待機状態に戻す
	Recall();
}

void Asteroid::Disappear(void)
{
	// 更新・描画・当たり判定をオフにする
	SetIsDraw(false);
	SetJudgeFlg(false);

	ResetMotion();
}

void Asteroid::Place(const Vector3& pos, const Vector3& scale)
{
	trans.pos = pos;
	trans.scale = scale;
}

void Asteroid::Fire(const Vector3& dir, int index, int count)
{
	// 向きが0に近いときは、いまの向きのまま飛ばす
	if (dir.LengthSq() > 1.0e-6f) { moveDir_ = dir.Normalized(); }

	trail_.clear();

	// 撃った後にロックオン先が変わっても、この弾の目標は変えない
	targetId_ = config.getLockOnId ? config.getLockOnId() : std::nullopt;

	state_ = STATE::Flying;
	hitConsumed_ = false;
	lifeLeft_ = config.lifeFrames;
	flownDistance_ = 0.0f;
	lastPos_ = trans.pos;

	// 弾ごとに速さをばらけさせる(-1～+1 の乱数を、ばらつきの幅に掛ける)
	const float random = static_cast<float>(GetRand(2000) - 1000) / 1000.0f;
	speedRate_ = 1.0f + random * config.speedSpread;

	if (config.surround) { StartSurround(index, count); }

	// 一定速度の弾は、撃った瞬間に速度を与える
	if (config.speed > 0.0f && GetPhysicsBody() != nullptr) { GetPhysicsBody()->GiveVelocity(moveDir_ * (config.speed * speedRate_)); }

	// 飛んでいる間だけ当たり判定を有効にする
	SetJudgeFlg(true);
}

bool Asteroid::ConsumeHit(float& outDamage, Vector3& outDir)
{
	if (hitConsumed_ || config.damage <= 0.0f) { return false; }

	hitConsumed_ = true;
	outDamage = config.damage;
	outDir = moveDir_;
	return true;
}

void Asteroid::Recall(void)
{
	ResetMotion();

	// 命中して消えていた弾も、ここで見えるように戻す
	SetIsDraw(true);

	// 手元にいる間は当たり判定を使わない
	SetJudgeFlg(false);
}

void Asteroid::OnCollision(COLLIDER_TAG ownTag, const ColliderBase& other, const CollisionResult& result)
{
	// 飛んでいる間だけ反応する
	if (state_ != STATE::Flying) { return; }

	const COLLIDER_TAG tag = other.GetTag();

	// 設定された相手以外には反応しない
	if (std::find(config.hitTags.begin(), config.hitTags.end(), tag) == config.hitTags.end()) { return; }

	// ダメージは、当たられた側(Jazz::OnCollision)が ConsumeHit で受け取って処理する

	if (onHit) { onHit(result.point, result.normal); }

	Kill();
}


void Asteroid::OnEquip(void)
{
	SetIsDraw(false);
	SetJudgeFlg(false);
}

void Asteroid::OnUnequip(void)
{
	SetIsDraw(false);
	SetJudgeFlg(false);
}

void Asteroid::SubInit(void)
{
	trans.scale = Vector3(baseScale);
}

void Asteroid::SubUpdate(void)
{
	// 飛んでいるとき以外は何もしない
	if (state_ != STATE::Flying) { return; }

	// 寿命のある弾は、時間が切れたら消す
	if (config.lifeFrames > 0.0f) {
		lifeLeft_ -= TimeScale::Get();
		if (lifeLeft_ <= 0.0f) { Kill(); return; }
	}

	// 一定の距離を飛んだ弾は消す
	if (config.range > 0.0f) {
		flownDistance_ += (trans.pos - lastPos_).Length();
		lastPos_ = trans.pos;
		if (flownDistance_ >= config.range) { Kill(); return; }
	}

	// 軌跡を記録する
	trail_.push_front(trans.pos);
	if (static_cast<int>(trail_.size()) > TRAIL_MAX) { trail_.pop_back(); }

	// 囲む弾は、広がってから目標へ集まる
	if (config.surround) { UpdateSurround(); }
	// 目標がいる追尾弾なら、目標へ向きを寄せる
	else if (targetId_.has_value() && config.getTargetPos) {

		const std::optional<Vector3> targetPos = config.getTargetPos(targetId_.value());

		// 目標が倒れたら、そのまま直進する
		if (targetPos.has_value()) { Steer(targetPos.value()); }
	}

	// 一定速度の弾は速度を保ち、それ以外は進行方向へ加速させる
	PhysicsBody* body = GetPhysicsBody();
	if (body != nullptr) {
		if (config.speed > 0.0f) { body->SetVelocity(moveDir_ * (config.speed * speedRate_)); }
		else { body->AddAcceleration(moveDir_ * (FIRE_ACCEL * speedRate_)); }
	}
}

void Asteroid::SubDraw(void)
{
	//// ---- グロー ----
	//SetWriteZBufferFlag(FALSE);                  // 深度は書かない
	//SetDrawBlendMode(DX_BLENDMODE_ADD, 255);     // 加算(強さ 0〜255)
	//SetDrawBright(150, 255, 210);                // ミントグリーンに着色

	//const float size = 80.0f;     // 立方体より大きく(倍率は調整)
	//DrawBillboard3D(trans.pos.ToVECTOR(), 0.5f, 0.5f, size, 0.0f, glowGraph, TRUE);

	//SetDrawBright(255, 255, 255);                // 元に戻す
	//SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	//SetWriteZBufferFlag(TRUE);

	if (trail_.size() < 2) { return; }

	// 加算合成
	SetWriteZBufferFlag(false);

	for (size_t i = 0; i + 1 < trail_.size(); i++)
	{
		// 古い軌跡ほど薄くする
		const float rate = 1.0f - static_cast<float>(i) / TRAIL_MAX;
		const int alpha = static_cast<int>(255 * rate);

		SetDrawBlendMode(DX_BLENDMODE_ADD, alpha);
		DrawLine3D(trail_[i].ToVECTOR(), trail_[i + 1].ToVECTOR(), config.trailColor);
	}

	// 描画設定を元に戻す
	SetWriteZBufferFlag(TRUE);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void Asteroid::SubRelease(void)
{
}

void Asteroid::ResetMotion(void)
{
	state_ = STATE::Hold;

	trail_.clear();

	targetId_ = std::nullopt;

	// 発射時の速度が残ってズレるのを防ぐ
	if (GetPhysicsBody() != nullptr) { GetPhysicsBody()->SetVelocity(Vector3(0.0f)); }
}

void Asteroid::Kill(void)
{
	// 見た目・当たり判定・動きをすべて止める
	SetIsDraw(false);
	SetJudgeFlg(false);

	ResetMotion();

	state_ = STATE::Dead;
}

void Asteroid::StartSurround(int index, int count)
{
	flyFrames_ = 0.0f;
	fireDir_ = moveDir_;
	spreadScale_ = SURROUND_SPREAD_NO_TARGET / SURROUND_SPREAD;

	// ロックオン中なら、目標の方向を中心に広がる
	if (targetId_.has_value() && config.getTargetPos) {

		const std::optional<Vector3> targetPos = config.getTargetPos(targetId_.value());
		if (targetPos.has_value()) {

			const Vector3 toTarget = targetPos.value() - trans.pos;
			if (toTarget.LengthSq() > 1.0e-6f) { fireDir_ = toTarget.Normalized(); }

			// 近い目標には、曲がりきれるように広がりを弱める
			spreadScale_ = (std::min)(1.0f, toTarget.Length() / SURROUND_FULL_DISTANCE);
		}
	}

	// 撃つ方向から見た右と上(真上・真下に撃つ時は、右をX軸にする)
	Vector3 right = Vector3::Yonly(1.0f).Cross(fireDir_);
	if (right.LengthSq() < 1.0e-6f) { right = Vector3::Xonly(1.0f); }
	right.Normalize();
	const Vector3 up = fireDir_.Cross(right);

	// 右から上を通って左まで、均等な角度に割り当てる(下は地面に当たるので使わない)
	const float t = (count > 1) ? static_cast<float>(index) / (count - 1) : 0.5f;
	const float angle = DX_PI_F * (0.06f + 0.88f * t);

	// 手前・横・奥の3通りに分けて、前後からも囲む
	static constexpr float DEPTH[] = { -0.3f, 0.2f, 0.7f };
	const float depth = DEPTH[index % 3];

	sideDir_ = (right * std::cos(angle) + up * std::sin(angle) + fireDir_ * depth).Normalized();

	// 広がる方向へ飛び出す
	moveDir_ = (fireDir_ + sideDir_ * (SURROUND_SPREAD * spreadScale_)).Normalized();
}

void Asteroid::UpdateSurround(void)
{
	// 撃った直後は、広がる方向へまっすぐ飛ぶ
	flyFrames_ += TimeScale::Get();
	const float turnFrames = flyFrames_ - SURROUND_SPREAD_FRAMES * spreadScale_;
	if (turnFrames < 0.0f) { return; }

	// 追尾する時間が過ぎたら、まっすぐ飛ぶ
	if (config.homingFrames > 0.0f && flyFrames_ > config.homingFrames) { return; }

	const float rate = (std::min)(SURROUND_TURN_MAX, SURROUND_TURN_START + SURROUND_TURN_ADD * turnFrames);

	// 目標がいないなら、撃った方向へそろえる
	if (!targetId_.has_value() || !config.getTargetPos) { TurnTo(fireDir_, rate); return; }

	// 目標が倒れたら、そのまま直進する
	const std::optional<Vector3> targetPos = config.getTargetPos(targetId_.value());
	if (!targetPos.has_value()) { return; }

	// 目標の横を狙う。近づくほど目標そのものを狙うので、囲むように集まる
	const float distance = (targetPos.value() - trans.pos).Length();
	const float offset = (std::min)(SURROUND_OFFSET_MAX, distance * SURROUND_OFFSET_RATE);

	TurnTo(targetPos.value() + sideDir_ * offset - trans.pos, rate);
}

void Asteroid::TurnTo(const Vector3& dir, float rate)
{
	if (dir.LengthSq() < 1.0e-6f) { return; }

	const float t = (std::min)(1.0f, rate * TimeScale::Get());
	const Vector3 next = moveDir_ + (dir.Normalized() - moveDir_) * t;

	// 真逆を向いた瞬間に長さが0になるときは、いまの向きのままにする
	if (next.LengthSq() > 1.0e-6f) { moveDir_ = next.Normalized(); }
}

void Asteroid::Steer(const Vector3& targetPos)
{
	PhysicsBody* body = GetPhysicsBody();
	if (body == nullptr) { return; }

	// 目標への方向
	const Vector3 toTarget = targetPos - trans.pos;
	if (toTarget.LengthSq() < 1.0e-6f) { return; }

	// 進行方向を、目標の方向へ少しだけ寄せる
	const float rate = (std::min)(1.0f, HOMING_TURN_RATE * TimeScale::Get());
	moveDir_ = (moveDir_ + (toTarget.Normalized() - moveDir_) * rate).Normalized();

	// 速度の向きも合わせる
	const float speed = body->GetVelocity().Length();
	body->SetVelocity(moveDir_ * speed);
}
