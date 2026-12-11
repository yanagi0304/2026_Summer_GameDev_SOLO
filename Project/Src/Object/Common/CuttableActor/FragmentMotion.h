#pragma once

#include <vector>

#include "../../../Common/Vector3.h"

#include "../MeshSlicer/CutMesh.h"
#include "../MeshSlicer/MeshCutter.h"

class ActorBase;
struct Transform;

// 斬られて残る断片の動き
// 切り口を滑る -> 落ちる -> 床の上で倒れて安定する、の順に進む
// （メッシュ同士の判定は重いので使わず、床や壁はレイで調べる）
class FragmentMotion
{
public:

	FragmentMotion(void);

	/// <summary>
	/// 切られたときの情報を設定する
	/// </summary>
	/// <param name="plane">ワールドの切断面（法線の反対側がこの断片）</param>
	/// <param name="cutDir">刃が進んだ方向</param>
	/// <param name="stumpEdge">切り株の切り口にある頂点（ワールド）</param>
	/// <param name="stump">切り株（床や壁とみなさない）</param>
	void SetCut(const CutPlane& plane, const Vector3& cutDir, std::vector<Vector3> stumpEdge, const ActorBase* stump);

	// 切られた直後の動きを始める。真下に床がなければfalse
	bool Start(const Transform& trans, const CutMesh& mesh);

	// その場から落とし直す
	void StartFall(const Transform& trans, const CutMesh& mesh);

	// 更新。止まったらtrue
	bool Update(Transform& trans, const CutMesh& mesh);

	// 止まっている断片の、支えがなくなったか
	bool IsSupportLost(const Transform& trans, const ActorBase* self) const;

private:

	enum class STATE { Slide, Fall, Settle };

	STATE state;

	// 切断の情報
	CutPlane cutPlane;
	Vector3 cutDir;
	std::vector<Vector3> stumpEdge;
	const ActorBase* stump;

	// 重心（ローカル）
	Vector3 localCenter;

	// 大きさ（箱の対角線）
	float size;

	// 速度
	Vector3 velocity;

	// 切り株から離れる水平方向
	Vector3 outDir;

	// 切り口を滑る方向と速さ
	Vector3 slideDir;
	float slideSpeed;

	// 切り株の端（outDir方向の位置）
	float edgeLimit;

	// 床の高さと、その上限（最初から床に埋まっている断片を押し上げないため）
	float floorHeight;
	float floorLimit;

	// 外側へ倒している途中か
	bool forceTopple;

	// 倒れる速さ（ラジアン/フレーム）と、前回の向き
	float toppleSpeed;
	Vector3 toppleDir;

	// 今の状態になってからの時間（フレーム）
	float stateTime;

	void Reset(const Transform& trans, const CutMesh& mesh);
	void ChangeState(STATE next);

	void UpdateSlide(Transform& trans, const CutMesh& mesh, float timeScale);
	void UpdateFall(Transform& trans, const CutMesh& mesh, float timeScale);
	bool UpdateSettle(Transform& trans, const CutMesh& mesh, float timeScale);

	// 真下の床を調べる。床があればtrue
	bool UpdateFloor(const Vector3& center);

	// 進む先に壁があるか
	bool IsWallAhead(const std::vector<Vector3>& points, const Vector3& center, const Vector3& move) const;

	// 床に着くなら、床の上に置いてtrueを返す
	bool TryLand(Transform& trans, const std::vector<Vector3>& points, float moveY);

	static std::vector<Vector3> WorldPoints(const Transform& trans, const CutMesh& mesh);
	static Vector3 ToWorld(const Transform& trans, const Vector3& local);
	static Vector3 CalcCenter(const CutMesh& mesh);
	static float LowestOf(const std::vector<Vector3>& points);

	// 支点の周りに、dirの方向へ倒す
	static void Rotate(Transform& trans, const Vector3& pivot, const Vector3& dir, float angle);

	// 接地点で囲まれた範囲のうち、重心に一番近い点（水平）。重心が範囲の中ならtrue
	static bool ClosestSupport(const std::vector<Vector3>& contacts, const Vector3& center, Vector3& closest);
};