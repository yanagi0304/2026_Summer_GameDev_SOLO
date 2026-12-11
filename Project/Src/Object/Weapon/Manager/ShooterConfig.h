#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "../../../Common/Vector3.h"
#include "../../../Manager/Input/InputManager.h"
#include "../../Common/Collider/ColliderTagDefine.h"

struct ShooterConfig
{
	// 弾のパラメーターフォルダのパス
	std::string parameterPath;

	// 次の状態へ進めるボタン
	KEY_TYPE advanceKey;

	// ロックオン中の目標の番号を返す関数(発射した瞬間に1回だけ呼ぶ)
	// 空なら追尾しない
	// 目標がいないときは std::nulloptを返す
	std::function<std::optional<int>(void)> getLockOnId;

	// 番号から目標の座標を返す関数(飛んでいる間、毎フレーム呼ぶ)
	// 目標が倒れたときは std::nulloptを返す
	std::function<std::optional<Vector3>(int)> getTargetPos;

	// 弾の当たり判定のタグ
	COLLIDER_TAG bulletTag;

	// 当たると弾が消える相手のタグ
	std::vector<COLLIDER_TAG> hitTags;

	// 当てた相手(キャラ)に与えるトリオンダメージ。0なら与えない(当たった側で処理する)
	float damage;

	// 撃つ1回ごとのトリオン消費量の、パラメーター名(parameterPath の Init から読む)
	std::string trionCostKey;

	// 一定の速さ(1フレームの移動量)。0なら加速しながら飛ぶ
	float speed;

	// 弾ごとの速さのばらつき。0.4なら0.6～1.4倍の間でばらける。0ならそろえる
	float speedSpread;

	// 撃った直後に弾ごとに別の方向へ広がり、目標を囲むように追尾するか
	bool surround;

	// 囲む弾が追尾し続けるフレーム数。過ぎたらまっすぐ飛ぶ。0ならずっと追尾する
	float homingFrames;

	// 何にも当たらなかった弾が消えるまでのフレーム数。0なら消えない
	float lifeFrames;

	// 弾が消えるまでに飛ぶ距離。0なら距離では消えない
	float range;

	// 当たった時に相手を押すか
	bool contactResponse;

	// 軌跡の色(0xRRGGBB)
	unsigned int trailColor;

	// モデルに掛ける色(1,1,1ならそのまま)
	Vector3 tint;

	// 既定値
	ShooterConfig(void);

	// アステロイド用の設定
	static ShooterConfig MakeAsteroid(void);

	// ハウンド用の設定
	// getLockOnId: ロックオン中の目標の番号を返す関数
	// getTargetPos: 番号から目標の座標を返す関数
	static ShooterConfig MakeHound(
		const std::function<std::optional<int>(void)>& getLockOnId = nullptr,
		const std::function<std::optional<Vector3>(int)>& getTargetPos = nullptr);

	// 敵が撃つアステロイド用の設定
	// speed: 弾の速さ(1フレームの移動量) / damage: 弾1個が当たった時のトリオンダメージ
	static ShooterConfig MakeEnemyAsteroid(float speed, float damage);

	// 敵が撃つハウンド用の設定
	// getTargetPos: 追尾する目標の座標を返す関数
	static ShooterConfig MakeEnemyHound(const std::function<std::optional<Vector3>(void)>& getTargetPos);
};
