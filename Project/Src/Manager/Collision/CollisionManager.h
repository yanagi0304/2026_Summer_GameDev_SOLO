#pragma once

#include <map>
#include <algorithm>

#include "ChunkStDefine.h"
#include "ContactSolver.h"

#include "../../Object/Common/Collider/ColliderBase.h"

class ActorBase;
class LineCollider;
class SphereCollider;
class CapsuleCollider;
class BoxCollider;
class MeshCollider;
class XZCircleCollider;

// レイキャストの結果を格納する構造体
struct RaycastHit
{
	ColliderBase* collider = nullptr;

	Vector3 point;
	Vector3 normal;

	float distance = 0.0f;

	bool IsHit() const { return collider != nullptr; }
};

class CollisionManager
{
private:

#pragma region コライダーグループ定義

	// 列挙型定義定義
	enum class COLLIDER_GROUP {

		// 基本種別～～～～～～～～～～～～

		// プレイヤー系
		Player,
		// エネミー系
		Enemy,
		// ステージ系
		Stage,

		// ～～～～～～～～～～～～基本種別


		// 特殊種別～～～～～～～～～～～～

		// プレイヤー系にだけ当たるコライダー
		PlayerOnly,
		// エネミー系にだけ当たるコライダー
		EnemyOnly,
		// ステージ系にだけ当たるコライダー
		StageOnly,

		// ～～～～～～～～～～～～特殊種別

		// その他(例外)
		Other,

		// 種類数
		Max
	};

	/*以下の組み合わせの判定が実行される（順番も以下の通り）
	*
	* ①プレイヤー系 × ステージ系
	* ②エネミー系	 × ステージ系
	* 
	* ③プレイヤー系 × エネミー系
	* 
	* ④プレイヤー系 × プレイヤー系にだけ当たるコライダー
	* ⑤エネミー系	 × エネミー系にだけ当たるコライダー
	* ⑥ステージ系	 × ステージ系にだけ当たるコライダー
	*
	* ⑦その他 × ステージ系
	* ⑧その他 × プレイヤー系
	* ⑨その他 × エネミー系
	* ⑩その他 × その他
	*/

	// 各タグのグループ分け
	const std::map<COLLIDER_TAG, COLLIDER_GROUP>TAG_TO_GROUP_LIST = {

		// プレイヤー系
		{ COLLIDER_TAG::Player,	COLLIDER_GROUP::Player },

		// エネミー系
		{ COLLIDER_TAG::Enemy,	COLLIDER_GROUP::Enemy },

		// ステージ系
		{ COLLIDER_TAG::Stage,	COLLIDER_GROUP::Stage },

		// プレイヤー系にだけ当たるコライダー

		// エネミー系にだけ当たるコライダー

		// ステージ系にだけ当たるコライダー
	};


#pragma endregion

public:
	CollisionManager() : groupColliders() {}
	~CollisionManager() = default;

	// オブジェクト追加
	void Add(ColliderBase* collider);
	// オブジェクト追加
	void Add(std::vector<ColliderBase*> collider);

	// 

	// チャンク分け(初期化時)
	void InitBuildChunks(void);

	// 1フレーム分の衝突判定統計
	struct CheckStats {
		std::size_t pairCandidates = 0;
		std::size_t uniquePairs = 0;
		std::size_t hitPairs = 0;
		double buildChunksMs = 0.0;
		double matchingMs = 0.0;
		double solverMs = 0.0;
	};

	// 判定実行
	void Check(void);

	// 最後に実行した判定の統計を取得
	const CheckStats& GetCheckStats(void)const { return checkStats; }

	/// <summary>
	/// レイキャスト
	/// </summary>
	/// <param name="origin">レイの開始座標</param>
	/// <param name="direction">レイの方向（内部で正規化）</param>
	/// <param name="maxDistance">検索する最大距離</param>
	/// <param name="result">最も近くで命中したコライダーと命中情報</param>
	/// <returns></returns>
	bool Raycast(const Vector3& origin, const Vector3& direction, float maxDistance, RaycastHit& result);
	RaycastHit Raycast(const Vector3& origin, const Vector3& direction, float maxDistance);

	// ステージ(COLLIDER_GROUP::Stage)だけを対象にしたレイキャスト。自分や敵のコライダーに当たらず、床・壁だけを調べたい時に使う
	// メッシュはBVHで絞り込むので、大きなステージでも毎フレーム呼べる
	bool RaycastStage(const Vector3& origin, const Vector3& direction, float maxDistance, RaycastHit& result);

	// ステージと、動かないメッシュ(ビルなど)を対象にしたレイキャスト。通り抜けてはいけない物を調べる時に使う
	// ignoreA・ignoreB に渡したアクターには当たらない
	bool RaycastObstacle(const Vector3& origin, const Vector3& direction, float maxDistance, RaycastHit& result, const ActorBase* ignoreA = nullptr, const ActorBase* ignoreB = nullptr);

	// チャンク描画
	void DrawChunkGrid(const Vector3& cameraPos) const;

	// 当たり判定ログ描画
	void DrawCheckLog(void)const;

	// 解放
	void Clear(void) {
		ContactSolver::Clear();
		checkedPairs.clear();
		checkStats = CheckStats{};
		for (ColliderGroupData& colliders : groupColliders) {
			colliders.dynamicChunks.clear();
			colliders.staticChunks.clear();
			colliders.colliders.clear();
			colliders.staticCache.clear();
			colliders.staticCacheDirty = true;
		}
	}

	// 指定したコライダーを登録から外す（アクターを delete する前に必ず呼ぶ）
	void Remove(const std::vector<ColliderBase*>& targets);

private:

	// グループ別の格納配列
	ColliderGroupData groupColliders[(int)COLLIDER_GROUP::Max];

	// 重複判定防止の判定記録
	std::unordered_set<ColliderPairKey, ColliderPairKeyHash> checkedPairs;

	// 最後の判定実行時の統計
	CheckStats checkStats;

	// MeshCollider内部BVH検索用の作業バッファ
	// clearのみで再利用し、判定ごとのメモリ確保を抑える
	std::vector<unsigned int> meshQueryBufferA;
	std::vector<unsigned int> meshQueryBufferB;

	// レイキャスト用の三角形候補の作業バッファ
	std::vector<unsigned int> raycastTriangleBuffer;

	// レイキャストの実体(stageOnlyがtrueならステージのグループだけ、
	// obstacleOnlyがtrueならステージと動かないメッシュだけを対象にする)
	bool RaycastImpl(const Vector3& origin, const Vector3& direction, float maxDistance, RaycastHit& result, bool stageOnly, bool obstacleOnly = false, const ActorBase* ignoreA = nullptr, const ActorBase* ignoreB = nullptr);


#pragma region 判定の振り分け

	// チャンク分け(更新時)
	void BuildChunks(void);

	// 指定のグループ同士を判定(2グループ指定)
	void Matching(COLLIDER_GROUP groupA, COLLIDER_GROUP groupB);
	// 指定のグループを総当たりで判定(1グループ指定)
	void Matching(COLLIDER_GROUP group);

	// チャンクを振り分けて判定実行
	void MatchingChunks(ChunkMap& aChunks, ChunkMap& bChunks);
	// チャンクを振り分けて判定実行
	void MatchingChunks(ChunkMap& chunks);

	// 重複判定チェック
	void CheckPairOnce(ColliderBase* a, ColliderBase* b);

	// 形状の振り分け
	bool IsHit(ColliderBase* a, ColliderBase* b, CollisionResult& result);

#pragma endregion

#pragma region 各形状の実判定

	// 同形状同士～～～～～～～～～～～～～～～～～～～～～～～～～～～～～～～

	// 線分×線分
	bool LineToLine(LineCollider* a, LineCollider* b, CollisionResult& result);

	// 球体×球体
	bool SphereToSphere(SphereCollider* a, SphereCollider* b, CollisionResult& result);

	// カプセル×カプセル
	bool CapsuleToCapsule(CapsuleCollider* a, CapsuleCollider* b, CollisionResult& result);

	// ボックス×ボックス
	bool BoxToBox(BoxCollider* a, BoxCollider* b, CollisionResult& result);

	// メッシュ×メッシュ
	bool MeshToMesh(MeshCollider* a, MeshCollider* b, CollisionResult& result);

	// XZ平面上の円形×XZ平面上の円形
	bool XZCircleToXZCircle(XZCircleCollider* a, XZCircleCollider* b, CollisionResult& result);

	// ～～～～～～～～～～～～～～～～～～～～～～～～～～～～～～～同形状同士


	// 別形状同士～～～～～～～～～～～～～～～～～～～～～～～～～～～～～～～

	// 線分×球体
	bool LineToSphere(LineCollider* line, SphereCollider* sphere, CollisionResult& result);

	// 線分×カプセル
	bool LineToCapsule(LineCollider* line, CapsuleCollider* capsule, CollisionResult& result);

	// 線分×ボックス
	bool LineToBox(LineCollider* line, BoxCollider* box, CollisionResult& result);

	// 線分×メッシュ
	bool LineToMesh(LineCollider* line, MeshCollider* mesh, CollisionResult& result);

	// 球体×カプセル
	bool SphereToCapsule(SphereCollider* sphere, CapsuleCollider* capsule, CollisionResult& result);

	// 球体×ボックス
	bool SphereToBox(SphereCollider* sphere, BoxCollider* box, CollisionResult& result);

	// 球体×メッシュ
	bool SphereToMesh(SphereCollider* sphere, MeshCollider* mesh, CollisionResult& result);

	// 球体×XZ平面上の円形
	bool SphereToXZCircle(SphereCollider* sphere, XZCircleCollider* xzcircle, CollisionResult& result);

	// カプセル×ボックス
	bool CapsuleToBox(CapsuleCollider* capsule, BoxCollider* box, CollisionResult& result);

	// カプセル×メッシュ
	bool CapsuleToMesh(CapsuleCollider* capsule, MeshCollider* mesh, CollisionResult& result);

	// カプセル×XZ平面上の円形
	bool CapsuleToXZCircle(CapsuleCollider* capsule, XZCircleCollider* xzcircle, CollisionResult& result);

	// ボックス×メッシュ
	bool BoxToMesh(BoxCollider* box, MeshCollider* mesh, CollisionResult& result);

	// ～～～～～～～～～～～～～～～～～～～～～～～～～～～～～～～別形状同士

#pragma endregion

#pragma region ユーティリティ

	// 指定のチャンクマップにコライダーを1つ登録
	void RegisterToChunks(ChunkMap& chunks, ColliderBase* collider)const {
		// コライダーが存在しない場合は終了
		if (!collider) { return; }

		// コライダーのAABBを取得
		ColliderBase::AABB bounds = collider->GetAABB();

		// Movableは移動前の位置も含めた範囲を登録
		// 高速移動時に壁のチャンクを飛び越さないようにする
		if (collider->GetMobility() == COLLIDER_MOBILITY::Movable) {
			const Vector3 delta = collider->GetPos() - collider->GetPrevPos();
			const Vector3 previousMin = bounds.min - delta;
			const Vector3 previousMax = bounds.max - delta;

			bounds.min.x = (std::min)(bounds.min.x, previousMin.x);
			bounds.min.y = (std::min)(bounds.min.y, previousMin.y);
			bounds.min.z = (std::min)(bounds.min.z, previousMin.z);
			bounds.max.x = (std::max)(bounds.max.x, previousMax.x);
			bounds.max.y = (std::max)(bounds.max.y, previousMax.y);
			bounds.max.z = (std::max)(bounds.max.z, previousMax.z);
		}

		// AABBと重なるチャンクの最小・最大インデックスを取得
		const ChunkIndex minIndex(
			ToChunkIndex(bounds.min.x, CHUNK_SIZE),
			ToChunkIndex(bounds.min.y, CHUNK_SIZE),
			ToChunkIndex(bounds.min.z, CHUNK_SIZE));

		const ChunkIndex maxIndex(
			ToChunkIndex(bounds.max.x, CHUNK_SIZE),
			ToChunkIndex(bounds.max.y, CHUNK_SIZE),
			ToChunkIndex(bounds.max.z, CHUNK_SIZE));

		// 一時的な配列を作らず、重なるチャンクへ直接登録
		for (int z = minIndex.z; z <= maxIndex.z; z++) {
			for (int y = minIndex.y; y <= maxIndex.y; y++) {
				for (int x = minIndex.x; x <= maxIndex.x; x++) {
					chunks[ChunkIndex(x, y, z)].colliders.emplace_back(collider);
				}
			}
		}
	}

	/// <summary>
	/// 指定した2つのコライダー同士に押し出し処理が必要かどうか
	/// </summary>
	/// <param name="a">コライダー１</param>
	/// <param name="b">コライダー２</param>
	/// <returns></returns>
	// 共通ソルバーへ接触を登録するか判定
	bool NeedContactResponse(ColliderBase* a, ColliderBase* b)const;


	/// <summary>
	/// Line・XZCircleの位置補正を法線とめり込み量から登録する
	/// </summary>
	void QueuePositionCorrection(ColliderBase* a, ColliderBase* b, const Vector3& normal, float overlap)const;

	/// <summary>
	/// Line・XZCircleの位置補正をベクトルで登録する
	/// </summary>
	void QueuePositionCorrection(ColliderBase* a, ColliderBase* b, const Vector3& overlapVec)const;

	/// <summary>
	/// 片方のコライダーに対する位置補正を登録する
	/// </summary>
	void QueueOneSidePositionCorrection(ColliderBase* dynamicColl, ColliderBase* staticColl, const Vector3& overlapVec)const;

	
#pragma endregion

};