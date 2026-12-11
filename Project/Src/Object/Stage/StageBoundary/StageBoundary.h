#pragma once

#include <vector>

#include "../../../Common/Vector3.h"

// ステージの端にある、見えない壁
// ・床の外周を調べて、内側へ押し戻す線の集まりとして持つ（コライダーは使わないので軽く、高さに限りがない）
// ・キャラクターだけが対象。弾やカメラは通り抜ける
class StageBoundary
{
public:

	// 床のモデルから壁を作る（モデルの位置と大きさを決めてから呼ぶ）
	static void Build(const void* owner, int modelHandle);

	// 壁をなくす（自分が作った壁のときだけ）
	static void Clear(const void* owner);

	/// <summary>
	/// 壁の外に出ていたら、内側へ戻す
	/// </summary>
	/// <param name="pos">位置</param>
	/// <param name="velocity">速度（外へ向かう分をなくす）</param>
	/// <returns>戻したらtrue</returns>
	static bool Clamp(Vector3& pos, Vector3& velocity);

private:

	StageBoundary(void) = delete;

	// 壁1枚（この線より内側だけ動ける）
	struct Wall
	{
		Vector3 point;

		// 内側の向き（水平）
		Vector3 inward;
	};

	static inline std::vector<Wall> walls;
	static inline const void* owner = nullptr;
};