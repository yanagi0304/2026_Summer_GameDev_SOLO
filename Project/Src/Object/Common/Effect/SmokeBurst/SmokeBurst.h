#pragma once

#include "../../../../pch.h"
#include "../../../../Common/Vector3.h"

#include "../../ActorBase/ActorBase.h"

// 煙がぶわっと弾ける演出のアクター
// 球のポリゴンを描くだけで、動きとでこぼこはSmokeBurstShader(頂点シェーダー)が計算する
// 使い方: 親アクターが AddChildActor で持ち、Emit(位置, 向き) を呼ぶ
class SmokeBurst : public ActorBase
{
public:

	SmokeBurst();
	~SmokeBurst() override = default;

	// 読み込み処理(煙の球を用意する)
	void Load(void) override;

	// 煙を発生させる
	// pos: 発生位置 / normal: 煙が広がる側の向き(盾の正面など)
	void Emit(const Vector3& pos, const Vector3& normal);

private:

	// 1回の煙を作る球の数 / 球の細かさ(分割回数)
	static constexpr int PUFF_NUM = 20;
	static constexpr int SPHERE_SUBDIVIDE = 2;

	// 更新(煙が消える時間になったら描画を止める)
	void SubUpdate(void) override;

	// 描画(球を描く。シェーダーはActorBaseが適用済み)
	void SubDraw(void) override;

	void SubRelease(void) override;

	// 不透明な地形やキャラの後に描く
	ACTOR_DRAW_TYPE DefaultDrawType(void) const override { return ACTOR_DRAW_TYPE::Alpha; }

	// 球をまとめたポリゴンを作る(全インスタンスで共有する)
	static void CreateMesh(void);

	static int vertexBuffer;
	static int indexBuffer;
	static int sharedRefCount;

	// 発生してからの経過時間(秒)
	float elapsed;

	// 発生させた回数(乱数のばらつきに使う)
	int emitCount;
};
