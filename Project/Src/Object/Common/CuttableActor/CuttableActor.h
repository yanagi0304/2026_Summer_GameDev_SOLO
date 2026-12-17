#pragma once

#include <map>
#include <vector>

#include "../ActorBase/ActorBase.h"

#include "../MeshSlicer/CutMesh.h"
#include "../MeshSlicer/MeshCutter.h"

#include "FragmentMotion.h"

class MeshCollider;

// 平面で切断できるアクター
// ・CutMeshを自前で描画する（モデルは持たない）
// ・同じCutMeshからMeshColliderを作る（見た目と当たり判定が一致する）
// ・Cutで2つに分け、片方を自分に残し、もう片方を新しいアクターとして返す
class CuttableActor : public ActorBase
{
public:

	/// <summary>
	/// コンストラクタ
	/// </summary>
	/// <param name="colliderTag">MeshColliderに付けるタグ</param>
	/// <param name="dynamic">true = 動的、false = 静的（動かないマネキンやステージ）</param>
	CuttableActor(COLLIDER_TAG colliderTag, bool dynamic = false);

	/// <summary>
	/// パラメーターファイルを使う派生クラス（Mannequinなど）用のコンストラクタ
	/// </summary>
	/// <param name="parameterPath">ActorBase(const std::string&)に渡すパラメーターのパス</param>
	CuttableActor(COLLIDER_TAG colliderTag, bool dynamic, const std::string& parameterPath);

	~CuttableActor() override = default;

	// MeshColliderを生成して登録する
	void Load(void) override;

	// 初期化
	void Init(void) override;

	/// <summary>
	/// メッシュを設定する
	/// 頂点はアクターのローカル座標で指定する
	/// </summary>
	void SetMesh(CutMesh newMesh);

	// 現在のメッシュ
	const CutMesh& GetMesh(void) const { return mesh; }

	/// <summary>
	/// マテリアル番号にテクスチャを割り当てる
	/// テクスチャの寿命は呼び出し側が管理する
	/// </summary>
	void SetTexture(int materialIndex, int graphHandle);

	/// <summary>
	/// MV1モデルの現在の形とテクスチャをこのアクターへ取り込む
	/// ・モデルは「新しく読み込んだもの」を渡す
	/// ・頂点はモデル自身の座標になるので、位置・向き・大きさはこのアクターのtransで決める
	/// ・テクスチャはモデルが持つものを借りるので、モデルはこのアクターより長く残しておく
	/// </summary>
	/// <param name="modelHandle">MV1モデルのハンドル</param>
	/// <returns>取り込めたらtrue</returns>
	bool SetMeshFromModel(int modelHandle);

	/// <summary>
	/// ワールド座標の平面で切断する
	/// 平面の法線側のメッシュはこのアクターに残り、反対側は新しいアクターとして返る
	/// </summary>
	/// <param name="worldPlane">ワールド座標の切断面</param>
	/// <param name="cutId">一振りごとの斬撃ID（このアクターと断片に記録される。不要なら-1）</param>
	/// <returns>
	/// 新しく生成した断片アクター
	/// 切れなかった場合はnullptr
	/// </returns>
	CuttableActor* Cut(const CutPlane& worldPlane, int cutId = -1, const Vector3& cutDir = Vector3());

	// 最後に切られたときの斬撃ID
	// 同じ一振りで、断片をもう一度切らないために使う
	int GetLastCutId(void) const { return lastCutId; }

	/// <summary>
	/// ワールド座標の平面を、このアクターのローカル座標の平面へ変換する
	/// </summary>
	CutPlane ToLocalPlane(const CutPlane& worldPlane) const;

	/// <summary>
	/// 残っている割合を取得する
	/// ・切るたびに減っていく
	/// ・断片は「元のモデル全体に対する自分の取り分」になる
	/// </summary>
	/// <returns>0.0（何も残っていない）〜 1.0（切られていない）</returns>
	float GetRemainRate(void) const;

	/// <summary>
	/// 損傷率を取得する（1.0 - 残っている割合）
	/// </summary>
	/// <returns>0.0（無傷）〜 1.0（全部切れた）</returns>
	float GetDamageRate(void) const { return 1.0f - GetRemainRate(); }

	/// <summary>
	/// 断片を、床に落ちて残るものとして動かし始める
	/// （小さすぎる断片や、真下に床がない断片は残らず、今までどおり消える）
	/// </summary>
	void StartRemaining(void);

	// 落ちながら縮んで消えるものとして動かし始める（何とも当たらなくなる）
	void StartFall(void);

	// 消えずに残る断片か
	bool IsRemaining(void) const { return remaining; }

	// 飛び終わって消えたか
	bool IsVanished(void) const { return vanished; }

	// 飛ばさずに、その場で縮めて消す
	void StartVanish(void);

	// 影を受けて描くための共有データ(シェーダー・定数バッファ・白いテクスチャ)を作る / 消す
	// 影を使う場面の読み込みと解放で呼ぶ
	static void CreateShadowResources(void);
	static void DeleteShadowResources(void);

	// 影を受けて描くか(シャドウマップを作った場面の、メインの描画の間だけtrue)
	static void SetShadowDrawEnabled(bool enabled) { shadowDrawEnabled = enabled; }

	// 影を受けるか(DXライブラリの影はポリゴンに付かないので、自前のシェーダーで受ける)
	bool ReceivesShadow(void)const override;

protected:

	/// <summary>
	/// 切る前の元の形を設定する
	/// メッシュは自分の中心が原点になるようずらす（その場で回転・縮小できるようにするため）
	/// </summary>
	/// <returns>ずらした量（ローカル座標）。見た目の位置を変えないには、この分だけアクターを動かす</returns>
	Vector3 SetSourceMesh(CutMesh newMesh);

	// モデルが持つテクスチャを、マテリアルごとに割り当てる（モデルはこのアクターより長く残しておく）
	void SetTexturesFromModel(int modelHandle);

	// 飛んでいる間の更新（落下・回転・縮小・消滅）
	void SubUpdate(void) override;

	// 影を落とす形を描く(モデルを持たないので、自分のポリゴンを描く)
	void DrawShadow(void) override;

	// メッシュの描画
	void SubDraw(void) override;

	// 解放
	void SubRelease(void) override;

private:

	// 1マテリアル分の描画データ
	struct DrawBatch
	{
		// 元モデルのマテリアル番号
		int materialIndex;

		// 頂点数が65535以下のとき使う16bitインデックス
		std::vector<unsigned short> indices16;

		// 頂点数が多く16bitで足りないとき、三角形ごとに頂点を展開して持つ
		std::vector<VERTEX3D> expanded;

		// expandedの、影を受けるシェーダー用
		std::vector<VERTEX3DSHADER> shaderExpanded;

		DrawBatch(void) : materialIndex(0), indices16(), expanded(), shaderExpanded() {}
	};

	// 16bitインデックスで指せる最大の頂点数
	static constexpr size_t INDEX16_VERTEX_MAX = 65535;

	// これより残りが少なくなったら消す（元の表面積に対する割合）
	static constexpr float MIN_REMAIN_RATE = 0.05f;

	// MeshColliderに付けるタグ
	COLLIDER_TAG colliderTag;

	// 切断対象のメッシュ（ローカル座標）
	CutMesh mesh;

	// マテリアル番号 -> テクスチャハンドル
	std::map<int, int> textures;

	// 当たり判定（所有はActorBase側）
	MeshCollider* meshCollider;

	// 描画用の頂点配列（インデックス描画で使う）
	std::vector<VERTEX3D> drawVertices;

	// drawVerticesの、影を受けるシェーダー用
	std::vector<VERTEX3DSHADER> shaderVertices;

	// 影を受けるシェーダーに渡す定数バッファと、テクスチャのない面に使う白いテクスチャ(全員で共有)
	static int shadowConstantBuffer;
	static int whiteTexture;
	static int shadowRefCount;

	// 影を受けて描くか
	static bool shadowDrawEnabled;

	// マテリアルごとの描画データ
	std::vector<DrawBatch> batches;

	// 最後に切られたときの斬撃ID
	int lastCutId;

	// 断片が落ちる重力（1フレームあたり）
	static constexpr float FALL_GRAVITY = 0.5f;

	// 断片の回転速度（ラジアン/フレーム）
	static constexpr float SPIN_SPEED = 0.01f;

	// 切られてから縮み始めるまでの時間（フレーム）
	static constexpr float SHRINK_START_TIME = 60.0f;

	// 切られてから完全に消えるまでの時間（フレーム）
	static constexpr float VANISH_TIME = 180.0f;

	// 飛んでいる最中か
	bool flying;

	// 飛ばしてからの経過時間（フレーム。TimeScale反映）
	float flyTime;

	// 縮み始める前のスケール
	Vector3 launchScale;

	// 回転軸（ワールド）と回転速度
	Vector3 spinAxis;
	float spinSpeed;

	// 落ちる速さと、落ちている途中か（その場で消えるときは落ちない）
	float fallSpeed;
	bool falling;

	// 光る断面の頂点（rateは 1.0 = 断面、0.0 = 光が届く端）
	struct GlowVertex
	{
		Vector3 pos;
		float rate = 0.0f;
	};

	// 断面から光が届く幅（断面から反対の端までの長さに対する割合と、最小・最大）
	static constexpr float GLOW_WIDTH_RATE = 0.08f;
	static constexpr float GLOW_WIDTH_MIN = 6.0f;
	static constexpr float GLOW_WIDTH_MAX = 80.0f;

	// 光を元の面から浮かせる量
	static constexpr float GLOW_LIFT = 1.5f;

	// 断面が冷めるまでの時間（フレーム）
	static constexpr float GLOW_TIME = 150.0f;

	// 光る断面（ローカル。法線は自分の中身の側）と、断面から反対の端までの長さ
	CutPlane glowPlane;
	float glowDepth;

	// 断面の熱さ（1.0 = 切られた直後、0.0 = 冷めた）
	float glowHeat;

	// 光る部分の形と、描画用の頂点
	std::vector<GlowVertex> glow;
	std::vector<VERTEX3D> glowVertices;

	// 断面を光らせ始める
	void StartGlow(const CutPlane& plane);

	// 光る部分の形を作る
	void BuildGlow(const CutMesh& source, const CutPlane& plane);

	// 一番低い頂点の高さ（ワールド）
	float GetLowestHeight(void) const;

	// 光る断面の描画
	void DrawGlow(void);

	// 読み込み時点の表面積（損傷率の基準。フタは含めない）
	float originalArea;

	bool vanished;

	// 床で止まって残る断片か
	bool remaining;

	// 残る断片の動き
	FragmentMotion motion;

	// 支えがなくなっていないか、次に調べるまでの時間（フレーム）
	float supportTimer;

	// 支えを調べる間隔（フレーム）
	static constexpr float SUPPORT_INTERVAL = 20.0f;

	// 残る断片の更新
	void UpdateRemaining(void);

	// 断片を動かす・止める（動いている間は、ほかのものを押さない）
	void SetMoving(bool moving);

	// 止まっていた断片を、もう一度落とす（切られて形が変わったときなど）
	void ResumeFall(void);

	// メッシュを自分の中心が原点になるようずらし、ずらした量（ローカル）を返す
	// （断片が元の箱の中心ではなく、自分の中心で回るようにするため）
	static Vector3 RecenterMesh(CutMesh& target);

	// MeshColliderをmeshから作り直す
	void RebuildCollider(void);

	// 描画用データをsourceから作り直す
	void BuildDrawBatches(const CutMesh& source);

	// 描画用データ(マテリアルごと)を描く
	void DrawBatches(void);

	// 描画用データを、影を受けるシェーダーで描く
	void DrawBatchesWithShadow(void);

	// マテリアル番号のテクスチャを取得（無ければテクスチャなし）
	int GetTexture(int materialIndex) const;
};
