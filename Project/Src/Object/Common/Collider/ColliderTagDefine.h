#pragma once

// 挙動タイプ
enum class COLLIDER_MOBILITY { Static, Movable };

// 形状列挙型定義
enum class COLLIDER_SHAPE
{
	None = -1,

	Line,
	Sphere,
	Capsule,
	Box,
	Mesh,
	XzCircle,
};

// コライダータグ列挙型定義
enum class COLLIDER_TAG
{
	None = -1,

	Player,
	PlayerAttack,

	Asteroid,
	EnemyAsteroid,

	Grasshopper,

	Kogetsu,

	Shield,
	AutoShild,

	// 敵のオートシールドの検知範囲
	EnemyAutoShield,

	PlayerShield,

	Senku,

	// 敵の旋空
	EnemySenku,

	Enemy,
	EnemyAttack,

	Stage,

	Mannequin,

	// 斬られて切り離された断片
	Fragment,

	DebugObject,

	CameraLine,
	CameraPoint,

	// タグの数(衝突マトリクスの大きさに使う。必ず最後に置く)
	Max,
};