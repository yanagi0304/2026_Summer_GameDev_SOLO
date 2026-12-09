#pragma once

#include <array>

#include "../../ActorBase/ActorBase.h"

// ベイルアウト(撃破された時の脱出)の演出
// 体が白く光る → 閃光と一緒に弾ける → 光の柱が空へ飛んでいき、足元に煙が残る
// 煙は球のポリゴンを頂点シェーダー(BailOutSmokeVS)でふくらませた立体
// 光の画像は起動時にプログラムで作るので、画像ファイルは使わない
// 使い方: Play(足元の座標) を呼ぶ。CHARGE_FRAMES が経ったら、持ち主はモデルを消すこと
class BailOut : public ActorBase
{
public:

	// 体が光ってから弾けるまでの時間(フレーム)
	static constexpr float CHARGE_FRAMES = 20.0f;

	// 演出全体の時間(フレーム)
	static constexpr float TOTAL_FRAMES = 160.0f;

	BailOut();
	~BailOut() override = default;

	void Load(void)override;

	// 演出を始める(footPos: 撃破されたキャラの足元)
	void Play(const Vector3& footPos);

	bool IsPlaying(void)const { return GetIsDraw(); }

	// 弾ける前の体を白く光らせる(rate: 0=通常、1=真っ白)
	static void SetBodyGlow(int model, float rate);

private:

	// 弾ける瞬間のトゲの数
	static constexpr int SPIKE_NUM = 22;

	// トゲ
	struct Spike
	{
		Vector3 dir;
		float length;
		float width;
	};

	ACTOR_DRAW_TYPE DefaultDrawType(void)const override { return ACTOR_DRAW_TYPE::Alpha; }

	void SubUpdate(void)override;
	void SubDraw(void)override;
	void SubRelease(void)override;

	void DrawSmoke(float frame)const;
	void DrawSpikes(float frame)const;
	void DrawBeam(float frame)const;
	void DrawFlash(float frame)const;

	std::array<Spike, SPIKE_NUM> spikes;

	// 足元の座標
	Vector3 origin;

	// 経過フレーム
	float elapsed;

	// 画像・煙のポリゴン・シェーダーは全インスタンスで共有する
	static void CreateSharedResources(void);
	static void CreateSmokeMesh(void);
	static void DeleteSharedResources(void);

	static int glowGraph;
	static int smokeVertexBuffer;
	static int smokeIndexBuffer;
	static int smokeConstantBuffer;
	static int sharedRefCount;
};
