#include "AutoShield.h"
#include "Shield.h"
#include "../../Common/DataLoad/BattleParameter.h"

#include <algorithm>
#include <cmath>

#include "../../Common/Collider/CapsuleCollider.h"
#include "../Asteroid/Asteroid.h"
#include "../../../Manager/Camera/CurrentCamera.h"

namespace
{
	// 長さ1の2つのベクトルがなす角度(ラジアン)
	float AngleBetween(const Vector3& a, const Vector3& b)
	{
		return std::acos(std::clamp(a.Dot(b), -1.0f, 1.0f));
	}
}

AutoShield::AutoShield(const Transform& ownerTrans, const DecreaseTrionFunc& decreaseTrion, bool isEnemy)
	:WeaponBase(ownerTrans, decreaseTrion),
	parameterPath("Data/Parameter/Weapon/Shield/"),
	isEnemy(isEnemy)
{
}

void AutoShield::Load(void)
{
	// シールドを最大数生成しておく
	// (コライダーはシーンに追加する時にしか登録されないので、後から増やせない)
	for (int i = 0; i < MAX_SHIELD_NUM; i++)
	{
		Shield* shield = new Shield(ownerTrans, parameterPath, decreaseTrion, isEnemy ? COLLIDER_TAG::Shield : COLLIDER_TAG::PlayerShield);

		AddChildActor(shield);

		Slot slot;
		slot.shield = shield;
		slots.push_back(slot);
	}

#pragma region コライダーの設定

	AddCollider(new CapsuleCollider(isEnemy ? COLLIDER_TAG::EnemyAutoShield : COLLIDER_TAG::AutoShild, StartPos, EndPos, SENSOR_RADIUS));
	SetColliderMobility(COLLIDER_MOBILITY::Movable);

	// 検知するだけで、押し出さない
	SetContactResponseEnabled(false);
	// 選ばれるまで判定しない
	SetJudgeFlg(false);

#pragma endregion

}

void AutoShield::OnCollision(COLLIDER_TAG ownTag, const ColliderBase& other, const CollisionResult& result)
{
	// 相手の弾だけに反応する
	if (other.GetTag() != (isEnemy ? COLLIDER_TAG::Asteroid : COLLIDER_TAG::EnemyAsteroid)) { return; }

	const auto* asteroid = dynamic_cast<const Asteroid*>(other.GetActor());
	if (asteroid == nullptr) { return; }

	// 飛んでる弾だけ
	if (asteroid->GetState() != Asteroid::STATE::Flying) { return; }

	// 進行方向と位置を取得
	const Vector3 direction = asteroid->GetDirection();
	const Vector3 center = GetBodyCenter();
	const Vector3 pos = asteroid->GetTrans().pos;

	// 弾からの中心へのベクトル
	const Vector3 toCenter = center - pos;

	// 進行方向に沿って、中心に一番近づくまでの距離
	const float alongDist = toCenter.Dot(direction);

	// 離れていく弾は無視
	if (alongDist < 0.0f) { return; }

	// 一番近づいたときの、中心からの距離の2乗
	const float perpSq = toCenter.LengthSq() - alongDist * alongDist;
	const float radiusSq = SHIELD_RADIUS * SHIELD_RADIUS;

	// 板を出す球にかすりもしなければ無視
	if (perpSq > radiusSq) { return; }

	// 弾が球の表面に届くまでの距離
	const float t = alongDist - std::sqrt(radiusSq - perpSq);

	// 深く内側に入った弾は除外(板に当たる瞬間に板が消えないよう、少し余裕を持たせる)
	if (t < -INNER_MARGIN) { return; }

	// 弾1発分の板を登録する
	Cluster cluster;
	cluster.center = (pos + direction * t - center).Normalized();
	cluster.dirs.push_back(cluster.center);
	cluster.halfAngle = std::atan(BASE_HALF_SIZE / SHIELD_RADIUS);
	cluster.distance = t;

	// 敵が防いだ時は、画面を揺らさない
	if (!isEnemy)
	{
		TimeScale::GetIns().HitStop(2);
		CurrentCamera::Get().Shake(18.0f, 5);
	}

	clusters.push_back(cluster);
}

void AutoShield::OnEquip(void)
{
	SetJudgeFlg(true);
}

void AutoShield::OnUnequip(void)
{
	SetJudgeFlg(false);

	clusters.clear();
	HideShields();
}

void AutoShield::SubUpdate(void)
{
	// 持ち主の足元に合わせる
	trans.pos = ownerTrans.pos;

	MergeClusters();

	// 板が足りないときは、着弾が近いものから使う
	std::sort(clusters.begin(), clusters.end(),
		[](const Cluster& a, const Cluster& b) { return a.distance < b.distance; });

	const Vector3 center = GetBodyCenter();

	// このフレームで使った板
	std::vector<bool> used(slots.size(), false);

	for (const Cluster& cluster : clusters)
	{
		const int index = FindSlot(cluster, used);

		// 板が足りない(近い順に処理しているので、残りは諦める)
		if (index < 0) { break; }

		used[index] = true;
		Slot& slot = slots[index];

		// 新しく出す板のときだけ、トリオンを使う
		if (!slot.shield->IsAlive()) { UseTrion(BattleParameter::Get("ShieldCost")); }

		slot.dir = cluster.center;
		slot.halfAngle = cluster.halfAngle;

		// 板の表(+Z)を弾の方向へ向ける
		const float yaw = std::atan2(slot.dir.x, slot.dir.z);
		const float pitch = -std::asin(std::clamp(slot.dir.y, -1.0f, 1.0f));

		// 一辺の長さ
		const float side = 2.0f * SHIELD_RADIUS * std::tan(slot.halfAngle);

		slot.shield->Create(
			center + slot.dir * SHIELD_RADIUS,
			Quaternion::FromRotationY(yaw) * Quaternion::FromRotationX(pitch),
			side,
			HOLD_FRAMES);
	}

	// 弾がなくなった板は、残り時間が0になるとShield側で消える

	// 次の判定用にリセット
	clusters.clear();
}

void AutoShield::MergeClusters(void)
{
	// まとめた結果、新しく重なることがあるので、変化がなくなるまで繰り返す
	bool merged = true;
	while (merged)
	{
		merged = false;

		for (size_t i = 0; i < clusters.size(); i++)
		{
			for (size_t j = i + 1; j < clusters.size();)
			{
				if (TryMerge(clusters[i], clusters[j]))
				{
					clusters.erase(clusters.begin() + j);
					merged = true;
				}
				else { j++; }
			}
		}
	}
}

bool AutoShield::TryMerge(Cluster& base, const Cluster& other) const
{
	const float angle = AngleBetween(base.center, other.center);

	// 重なっていない
	if (angle >= base.halfAngle + other.halfAngle) { return false; }

	// まとめた後の向きは、含まれる弾の方向の平均
	Vector3 sum;
	for (const Vector3& d : base.dirs) { sum = sum + d; }
	for (const Vector3& d : other.dirs) { sum = sum + d; }
	if (sum.LengthSq() < 1.0e-6f) { return false; }

	const Vector3 center = sum.Normalized();

	// 広がりは、一番離れた弾まで届く大きさ
	float farthest = 0.0f;
	for (const Vector3& d : base.dirs) { farthest = (std::max)(farthest, AngleBetween(center, d)); }
	for (const Vector3& d : other.dirs) { farthest = (std::max)(farthest, AngleBetween(center, d)); }

	const float halfAngle = farthest + std::atan(BASE_HALF_SIZE / SHIELD_RADIUS);

	// 平らな板は大きくするほど端で弾とずれるので、上限を超えるならまとめない
	if (halfAngle > MAX_HALF_ANGLE_DEG * DX_PI_F / 180.0f) { return false; }

	base.dirs.insert(base.dirs.end(), other.dirs.begin(), other.dirs.end());
	base.center = center;
	base.halfAngle = halfAngle;
	base.distance = (std::min)(base.distance, other.distance);

	return true;
}

int AutoShield::FindSlot(const Cluster& cluster, const std::vector<bool>& used) const
{
	// すでに出ている板と重なるなら、その板を使う(同じ場所に何枚も出さない)
	int best = -1;
	float bestAngle = 1.0e9f;

	for (size_t i = 0; i < slots.size(); i++)
	{
		if (used[i] || !slots[i].shield->IsAlive()) { continue; }

		const float angle = AngleBetween(slots[i].dir, cluster.center);
		if (angle < slots[i].halfAngle + cluster.halfAngle && angle < bestAngle)
		{
			best = static_cast<int>(i);
			bestAngle = angle;
		}
	}

	if (best >= 0) { return best; }

	// 重なる板がなければ、空いている板を使う
	for (size_t i = 0; i < slots.size(); i++)
	{
		if (!used[i] && !slots[i].shield->IsAlive()) { return static_cast<int>(i); }
	}

	return -1;
}

bool AutoShield::IsShielding(void) const
{
	return std::any_of(slots.begin(), slots.end(), [](const Slot& slot) { return slot.shield->IsAlive(); });
}

void AutoShield::HideShields(void)
{
	for (Slot& slot : slots) { slot.shield->Hide(); }
}

Vector3 AutoShield::GetBodyCenter(void) const
{
	return ownerTrans.pos + Vector3::Yonly(CENTER_HEIGHT);
}
