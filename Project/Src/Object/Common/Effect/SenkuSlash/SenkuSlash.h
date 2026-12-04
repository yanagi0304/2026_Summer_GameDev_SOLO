#pragma once

#include <vector>

#include "../../../../pch.h"
#include "../../../../Common/Vector3.h"

#include "../../ActorBase/ActorBase.h"
#include "../../Shader/SenkuSlashShader.h"

// 旋空の斬撃エフェクトのアクター
// 三日月(残像・外側の光・本体・芯)と火花の板ポリを描くだけで、動きはSenkuSlashShader(頂点シェーダー)が計算する
// 使い方: 親アクターが AddChildActor で持ち、Emit(位置, 向き, 寿命) → 毎フレーム Follow(位置) → Stop()
class SenkuSlash : public ActorBase
{
public:

	SenkuSlash();
	~SenkuSlash() override = default;

	// 読み込み処理(頂点データを作る)
	void Load(void) override;

	// 斬撃を出す
	// pos: 斬撃の中心位置 / dir: 進む向き / bladeAxis: 刃が伸びる向き(dirと垂直) / lifeSec: 消えるまでの時間(秒)
	void Emit(const Vector3& pos, const Vector3& dir, const Vector3& bladeAxis, float lifeSec);

	// 斬撃の位置を合わせる(飛んでいる間、毎フレーム呼ぶ)
	void Follow(const Vector3& pos);

	// 敵に当たった演出(火花と光が弾ける)を出す
	void Hit(void) { state.hitAge = 0.0f; }

	// 斬撃をすぐ消す
	void Stop(void);

private:

	// 残像の数(SenkuSlashVS の GHOST_NUM と同じ値にする)
	static constexpr int GHOST_NUM = 7;

	// 三日月の層の数(残像 + 外側の光 + 本体 + 芯)
	static constexpr int LAYER_NUM = GHOST_NUM + 3;

	// 三日月の分割数(左右方向)
	static constexpr int SEGMENT_NUM = 24;

	// 三日月の頂点の行数(前縁・中心・後縁)
	static constexpr int ROW_NUM = 3;

	// 火花の数
	static constexpr int SPARK_NUM = 56;

	// 三日月の頂点の総数
	static constexpr int CRESCENT_VERTEX_NUM = LAYER_NUM * (SEGMENT_NUM + 1) * ROW_NUM;

	// 三日月の三角形の総数(分割1つあたり、帯2本 x 三角形2つ)
	static constexpr int CRESCENT_POLYGON_NUM = LAYER_NUM * SEGMENT_NUM * 4;

	// 火花の頂点の総数(板ポリ1枚あたり4つ)
	static constexpr int SPARK_VERTEX_NUM = SPARK_NUM * 4;

	// 帯に沿って並べるにじみの光の数(SenkuSlashVS の BLOOM_NUM と同じ値にする)
	static constexpr int BLOOM_NUM = 9;

	// にじみの板ポリの数(帯に沿った光 + 中心の光)
	static constexpr int BLOOM_QUAD_NUM = BLOOM_NUM + 1;

	// にじみの頂点の総数
	static constexpr int BLOOM_VERTEX_NUM = BLOOM_QUAD_NUM * 4;

	// 頂点の総数
	static constexpr int VERTEX_NUM = CRESCENT_VERTEX_NUM + SPARK_VERTEX_NUM + BLOOM_VERTEX_NUM;

	// 三角形の総数(火花は板ポリ1枚あたり2つ)
	static constexpr int POLYGON_NUM = CRESCENT_POLYGON_NUM + SPARK_NUM * 2 + BLOOM_QUAD_NUM * 2;

	// 更新(寿命が尽きたら描画を止める)
	void SubUpdate(void) override;

	// 描画(板ポリを描く。シェーダーはActorBaseが適用済み)
	void SubDraw(void) override;

	// 半透明のアクターとして描画する
	ACTOR_DRAW_TYPE DefaultDrawType(void) const override { return ACTOR_DRAW_TYPE::Alpha; }

	// 頂点データを作る
	void CreateVertices(void);

	// 頂点データ(三日月の層 + 火花)
	std::vector<VERTEX3DSHADER> vertices;

	// インデックス
	std::vector<unsigned short> indices;

	// シェーダーに渡す斬撃の状態
	SenkuSlashShader::State state;
};
