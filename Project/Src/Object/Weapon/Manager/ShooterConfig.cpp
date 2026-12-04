#include "ShooterConfig.h"

ShooterConfig::ShooterConfig(void) :
	parameterPath("Data/Parameter/Weapon/Asteroid/"),
	advanceKey(KEY_TYPE::PlayerMain),
	getLockOnId(nullptr),
	getTargetPos(nullptr),
	bulletTag(COLLIDER_TAG::Asteroid),
	hitTags{ COLLIDER_TAG::Stage, COLLIDER_TAG::Shield, COLLIDER_TAG::Mannequin, COLLIDER_TAG::Enemy },
	trionCostKey("TrionCost"),
	damage(0.0f),
	speed(0.0f),
	lifeFrames(0.0f),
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
	config.hitTags = { COLLIDER_TAG::Stage, COLLIDER_TAG::PlayerShield, COLLIDER_TAG::Mannequin, COLLIDER_TAG::Player };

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

ShooterConfig ShooterConfig::MakeAsteroid(void)
{
	// 既定値がそのままアステロイド(直進弾)の設定
	return ShooterConfig();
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

	return config;
}
