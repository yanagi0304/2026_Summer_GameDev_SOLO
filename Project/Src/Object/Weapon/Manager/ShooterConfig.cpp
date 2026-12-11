#include "ShooterConfig.h"

namespace
{
	// プレイヤーの弾が消えるまでに飛ぶ距離(1 = 1cm)
	constexpr float ASTEROID_RANGE = 5000.0f;
	constexpr float HOUND_RANGE = 6000.0f;

	// プレイヤーの弾1個のダメージ(1回に27個撃つ)
	constexpr float ASTEROID_DAMAGE = 1.5f;
	constexpr float HOUND_DAMAGE = 1.2f;

	// 敵のハウンドの、速さ・弾1個のダメージ・追尾し続けるフレーム数
	// (ずっと追尾するとほぼ避けられないので、途中からまっすぐ飛ばす)
	constexpr float ENEMY_HOUND_SPEED = 35.0f;
	constexpr float ENEMY_HOUND_DAMAGE = 0.4f;
	constexpr float ENEMY_HOUND_HOMING_FRAMES = 90.0f;

	// 何かに引っかかって飛べなくなった弾も、このフレーム数で消す
	// (弾が残っている間は次の弾を出せないので、必ず消えるようにする)
	constexpr float PLAYER_LIFE_FRAMES = 300.0f;
}

ShooterConfig::ShooterConfig(void) :
	parameterPath("Data/Parameter/Weapon/Asteroid/"),
	advanceKey(KEY_TYPE::PlayerMain),
	getLockOnId(nullptr),
	getTargetPos(nullptr),
	bulletTag(COLLIDER_TAG::Asteroid),
	hitTags{ COLLIDER_TAG::Stage, COLLIDER_TAG::Shield, COLLIDER_TAG::Mannequin, COLLIDER_TAG::Fragment, COLLIDER_TAG::Enemy },
	trionCostKey("TrionCost"),
	damage(0.0f),
	speed(0.0f),
	speedSpread(0.0f),
	surround(false),
	homingFrames(0.0f),
	lifeFrames(0.0f),
	range(0.0f),
	contactResponse(true),
	trailColor(0x78ffdc),
	tint(1.0f, 1.0f, 1.0f)
{
}

ShooterConfig ShooterConfig::MakeEnemyAsteroid(float speed, float damage)
{
	ShooterConfig config;

	// プレイヤーに当たる弾にする(敵には当たらない)
	config.bulletTag = COLLIDER_TAG::EnemyAsteroid;
	config.hitTags = { COLLIDER_TAG::Stage, COLLIDER_TAG::PlayerShield, COLLIDER_TAG::Mannequin, COLLIDER_TAG::Fragment, COLLIDER_TAG::Player };

	// 避けられるように一定の速さで飛ばし、当たらなければ消す
	config.speed = speed;
	config.damage = damage;
	config.lifeFrames = 180.0f;

	// 当たったプレイヤーは、押さずに被弾処理(ReceiveAttack)で吹き飛ばす
	config.contactResponse = false;

	// 味方の弾と見分けが付くように赤くする
	config.trailColor = 0xff6040;
	config.tint = Vector3(1.0f, 0.35f, 0.25f);

	return config;
}

ShooterConfig ShooterConfig::MakeEnemyHound(const std::function<std::optional<Vector3>(void)>& getTargetPos)
{
	// 当たる相手などは、敵のアステロイドと同じ
	ShooterConfig config = MakeEnemyAsteroid(ENEMY_HOUND_SPEED, ENEMY_HOUND_DAMAGE);

	// 目標は1人なので、番号は使わない
	config.getLockOnId = []() { return std::optional<int>(0); };
	config.getTargetPos = [getTargetPos](int) { return getTargetPos(); };

	config.surround = true;
	config.homingFrames = ENEMY_HOUND_HOMING_FRAMES;

	return config;
}

ShooterConfig ShooterConfig::MakeAsteroid(void)
{
	// 既定値がアステロイド(直進弾)の設定。速さだけ弾ごとにばらけさせる
	ShooterConfig config;
	config.speedSpread = 0.4f;
	config.range = ASTEROID_RANGE;
	config.damage = ASTEROID_DAMAGE;
	config.lifeFrames = PLAYER_LIFE_FRAMES;

	return config;
}

ShooterConfig ShooterConfig::MakeHound(
	const std::function<std::optional<int>(void)>& getLockOnId,
	const std::function<std::optional<Vector3>(int)>& getTargetPos)
{
	ShooterConfig config;

	// 専用のパラメーター・モデルができるまでは、アステロイドと同じものを使う
	config.parameterPath = "Data/Parameter/Weapon/Asteroid/";

	// トリオン消費はアステロイドと分ける(専用のフォルダができるまでは、同じ Init の別の行)
	config.trionCostKey = "HoundTrionCost";

	// サブ武器用のボタンがまだ無いので、いまはメインと同じボタンにしておく
	config.advanceKey = KEY_TYPE::PlayerSub;

	// ロックオン先を渡すと、追尾弾になる
	config.getLockOnId = getLockOnId;
	config.getTargetPos = getTargetPos;

	// それぞれ別の方向へ飛び出して、目標を囲むように追尾させる
	// (加速し続けると曲がりきれなくなるので、一定の速さで飛ばす)
	config.surround = true;
	config.speed = 45.0f;
	config.range = HOUND_RANGE;
	config.damage = HOUND_DAMAGE;
	config.lifeFrames = PLAYER_LIFE_FRAMES;

	return config;
}
