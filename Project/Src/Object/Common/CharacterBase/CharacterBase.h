#pragma once

#include "../ActorBase/ActorBase.h"

#include "StepClimb.h"

#include <map>

class CharacterStateBase;

class MotionControllerBase;

class AnimationController;

class Trion;

class SphereCollider;
class ColliderBase;

class CharacterBase : public ActorBase
{
public:

	CharacterBase();
	CharacterBase(const std::string& parameterPath);

	virtual ~CharacterBase()override = default;

	// 当たり判定の後の更新
	void SendUpdate(void)override;

	// ステートの取得
	int GetState(void)const { return state; }

private:

	// ステート管理用変数
	int state;

	// ステート管理用マップ（キー：ステート番号、値：状態クラスのポインタ）
	std::map<int, CharacterStateBase*> stateMap;

	// ステートの追加
	void AddState(int stateNum, CharacterStateBase* stateIns);

	// 状態番号を指定して自動遷移判定を登録する
	void RegisterStateTransition(int beforeState, int afterState);

	// 指定のステートへ遷移
	void  ChangeState(int nextState);

	// 指定のステートインスタンスをゲットする関数
	CharacterStateBase& GetStateIns(int state);

	// モーションコントローラーのインスタンス
	MotionControllerBase* motionController; // CharacterBaseが所有し、解放する

	// 段差を自動で登る設定
	StepClimbParams stepClimb;
	bool stepClimbEnabled;
	StepClimbDebug stepClimbDebug;
	StepClimbState stepClimbState;

	// 前のフレームの位置(入力した向きに、実際にどれだけ進めたかを求めるため)
	Vector3 stepLastPos;
	bool stepLastPosValid;

	// 攻撃判定(前方に出す球)。CreateAttackCollider で作る。初期は判定オフ
	SphereCollider* attackCollider = nullptr;
	COLLIDER_TAG attackTag = COLLIDER_TAG::None;
	COLLIDER_TAG attackTargetTag = COLLIDER_TAG::None;
	float attackDamage = 0.0f;
	bool attackActive = false;
	bool attackHit = false;

	// 地面にいるか(接地フラグ、または、直下の地面が近い)。ジャンプや移動の加速に使う
	bool groundedLoose;

	// groundedLooseを更新する。状態の更新より前に呼ぶ
	void UpdateGroundedLoose(void);

	// 押しているのに前へ進めていない間、少しずつ持ち上げる(縁石・段差・坂を登る)
	void UpdateStepClimb(void);

	// 速く動く時(ダッシュ切りなど)に、壁や床を通り抜けないよう、移動する前に速度を抑える
	void PreventTunneling(void);

	// キャラクターベース固有の更新処理
	void BaseUpdate(void) override final;
	// キャラクターベース固有の解放処理
	void BaseRelease(void) override final;

protected:

	// アニメーションコントローラーのインスタンス
	AnimationController* anime;

	// トリオンのインスタンス
	Trion* trion;

#pragma region ステート管理関数

	// ステートの追加
	template<typename StateEnum>
	void AddState(StateEnum stateNum, CharacterStateBase* stateIns) {
		AddState(static_cast<int>(stateNum), stateIns);
	}

	// 状態間の自動遷移判定を登録する
	template<typename StateEnum>
	void RegisterStateTransition(StateEnum beforeState, StateEnum afterState) {
		RegisterStateTransition(static_cast<int>(beforeState), static_cast<int>(afterState));
	}

	// 指定のステートへ遷移
	template<typename StateEnum>
	void  ChangeState(StateEnum nextState) { ChangeState(static_cast<int>(nextState)); }

	// 指定のステートインスタンスをゲットする関数
	template<typename StateEnum>
	CharacterStateBase& GetStateIns(StateEnum state) { return GetStateIns(static_cast<int>(state)); }

#pragma endregion

#pragma region モーションコントローラー

	// モーションコントローラーを生成
	void AddMotionController(MotionControllerBase* controller);

	// モーションコントローラー取得
	MotionControllerBase* GetMotionController(void)const { return motionController; }

#pragma endregion

#pragma region 段差の自動登り

	// 段差・斜面を自動で登る設定。初期設定で有効(最大50cm、コライダー半径40cm)
	// 移動の入力をしているのに、前へ進めていない間、少しずつ持ち上げて登る。プレイヤーも敵も同じ処理で登れる
	// ナビゲーションの「乗り越えられる段差(NavGrid::Config::stepHeight)」と、maxHeightをそろえること
	void SetStepClimb(bool enabled, float maxHeight = 50.0f, float radius = 40.0f);

public:

	// 直近の段差判定の結果(なぜ登った/登らなかったか。デバッグ表示用)
	const StepClimbDebug& GetStepClimbDebug(void)const { return stepClimbDebug; }

	// 接地フラグそのものと、直下の地面が近いかを含めた判定(デバッグ表示用)
	bool GetGroundFlag(void)const { return isGround; }
	bool IsGroundedLoose(void)const { return groundedLoose; }

	// 攻撃を受ける(トリオンが減り、攻撃者から離れる向きへ少し吹き飛ぶ)
	void ReceiveAttack(float damage, const Vector3& attackerPos);

	// 攻撃判定が当たったことにして、そのダメージを返す(1回の攻撃につき1回だけtrue)
	// 当たられた側が OnCollision で呼び、返ったダメージを ReceiveAttack に渡す
	bool ConsumeAttackHit(float& outDamage);

	// 残りのトリオンをすべて失わせる(即死。死亡の処理は OnDeath が行う)
	void Kill(void);

protected:

	// トリオンが0になった瞬間に、1回だけ呼ばれる(死亡時の動きは、継承先が決める)
	virtual void OnDeath(void) {}

	// 移動制御(GroundMotionController)の接地判定の参照先として渡す。
	// 接地フラグは、縁石の角などに押し上げられると、地面のすぐ近くにいても外れてジャンプできなくなるので、
	// 直下の地面が近い場合も「地面にいる」とみなす判定を渡す
	const bool* GroundedFlag(void)const { return &groundedLoose; }

#pragma endregion

#pragma region アニメーションコントローラー

	// アニメーションコントローラーの作成
	void CreateAnimationController(void);
	
	/// <summary>
	/// モデルにくっついてるFBXアニメーションを全部登録する
	/// </summary>
	/// <param name="inFbxMaxIndex">くっついてるアニメーションの数</param>
	/// <param name="speed">再生速度</param>
	/// <param name="loop">ループ再生フラグ配列（指定なしで全てループ再生有効で登録）</param>
	void AddInFbxAnimation(int inFbxMaxIndex, const float speed, const bool* const loop = nullptr);

	/// <summary>
	/// モデルにくっついてるFBXアニメーションを全部登録する
	/// </summary>
	/// <param name="inFbxMaxIndex">くっついてるアニメーションの数</param>
	/// <param name="speed">再生速度配列</param>
	/// <param name="loop">ループ再生フラグ配列（指定なしで全てループ再生有効で登録）</param>
	void AddInFbxAnimation(int inFbxMaxIndex, const float* const speed, const bool* const loop = nullptr);

	/// <summary>
	/// 別ファイルに保存されているFBXアニメーションを登録する
	/// </summary>
	/// <param name="index">参照番号</param>
	/// <param name="speed">再生速度</param>
	/// <param name="loop">ループ再生フラグ</param>
	/// <param name="filePath">パス</param>
	void AddAnimation(int index, float speed, bool loop, const char* filePath);

	/// <summary>
	/// アニメーション再生
	/// </summary>
	/// <param name="type">参照番号</param>
	/// <param name="loop">ループ再生フラグ（指定なしで登録された情報で再生）</param>
	virtual void AnimePlay(int type, signed char loop = -1);
	
	/// <summary>
	/// アニメーション再生
	/// </summary>
	/// <param name="type">参照番号</param>
	/// <param name="loop">ループ再生フラグ（指定なしで登録された情報で再生）</param>
	template<typename AnimeEnum>
	void AnimePlay(AnimeEnum type, signed char loop = -1) { AnimePlay(static_cast<int>(type), loop); }

	// アニメーション終了チェック（true = 最後まで再生し終わっている、false = まだ再生中）
	bool IsAnimeEnd(void)const;

	// アニメーションの再生比率を取得（0.0f～1.0f）
	float GetAnimeRatio(void)const;

	// アニメーションの再生時間を取得
	float GetAnimeTotalTime(void)const;

	// アニメーションの再生タイプを取得（0 = ループ、1 = 1回再生）
	int GetAnimePlayType(void)const;

	// アニメーションの再生時間を取得（0.0f～再生時間）
	float GetAnimeStep(void)const;

	// アニメーションの再生時間を設定（0.0f～再生時間）
	void SetAnimeStep(float step);

	// 指定フレームのXYZ移動をモデル空間で打ち消す
	bool SetPositionCorrectionFrame(const std::string& frameName);

	void SetPositionCorrection(bool enabled);

#pragma endregion

#pragma region 攻撃判定

	// キャラの前方に出す攻撃判定(球)を作る。初期は判定オフ。
	// tag: この判定のタグ / targetTag: 当てる相手のタグ / localPos: キャラから見た中心(体の回転が掛かる)
	void CreateAttackCollider(COLLIDER_TAG tag, COLLIDER_TAG targetTag, float radius, const Vector3& localPos, float damage);

	// 判定を出す(1振りで当たるのは1回だけ。出すたびに、まだ当たっていない状態に戻す)
	void AttackOn(void);

	// 判定を消す
	void AttackOff(void);

#pragma endregion

#pragma region トリオン

	// トリオンの最大値を設定
	void SetTrionMax(float max);

	// ダメージ・トリオン消費
	void DecreaseTrion(const float decrease);

	// 残りのトリオンの割合
	float GetTrionRatio(void)const;

	// 死亡判定
	bool IsDeadCharacter(void)const;


#pragma endregion

};