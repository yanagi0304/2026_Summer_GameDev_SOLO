#pragma once

#include "ShaderBase.h"

#include "../../../Common/Vector3.h"

// 旋空の斬撃エフェクトのシェーダー
// 三日月と火花の動きは頂点シェーダー(SenkuSlashVS)で計算し、このクラスは位置と時間を渡す
// 使い方: アクターで CreateShader(new SenkuSlashShader(状態へのポインタ)) を呼ぶ
class SenkuSlashShader : public ShaderBase
{
public:

	// 斬撃の状態(アクターが毎フレーム更新し、シェーダーが読み取る)
	struct State
	{
		// 斬撃の中心位置
		Vector3 pos;
		// 進む向き(正規化済み)
		Vector3 forward;
		// 左右方向(正規化済み)
		Vector3 right;

		// 発生してからの経過時間(秒)
		float age;
		// 消えるまでの時間(秒)
		float life;
		// 斬撃の速さ(1秒あたりの移動量。残像の位置に使う)
		float speed;
		// 敵に当たってからの経過時間(秒)。当たっていない間は大きな値
		float hitAge;
	};

	// state: 斬撃の状態(アクターが持ち、このシェーダーより長く生きること)
	explicit SenkuSlashShader(const State* state);
	~SenkuSlashShader() override = default;

	// シェーダーの初期化
	void Init(void) override;

	// シェーダーを描画に適用
	void Apply(void) override;

	// シェーダーの設定リセット
	void ResetApply(void) override;

	// このシェーダーの終了判定(寿命が尽きたらtrue)
	bool IsEnd(void) const override;

	// シェーダー固有リソースの解放
	void Release(void) override;

private:

	// 頂点シェーダー用の定数バッファ(SenkuSlashVSのb4と同じ並び)
	struct alignas(16) VertexParam
	{
		// 斬撃の中心位置
		float origin[3];
		// 経過時間(秒)
		float age;

		// 進む向き
		float forward[3];
		// 消えるまでの時間(秒)
		float life;

		// 左右方向
		float right[3];
		// 三日月の半幅
		float halfWidth;

		// 三日月の厚み
		float thick;
		// 斬撃の速さ
		float speed;
		// 出現して大きくなるまでの時間(秒)
		float popTime;
		// 消える前に薄くなっていく時間(秒)
		float fadeTime;

		// 残像1枚ごとの時間の間隔(秒)
		float ghostSpacing;
		// 敵に当たってからの経過時間(秒)
		float hitAge;
		float padding[2];
	};

	// 斬撃の状態
	const State* state;

	// 頂点シェーダー用の定数バッファハンドル
	int vertexConstantBuffer;
};
