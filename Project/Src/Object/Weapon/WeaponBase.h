#pragma once

#include "../Common/ActorBase/ActorBase.h"

#include <functional>
#include <map>
#include <memory>
#include <optional>

class AnimationController;

class WeaponBase : public ActorBase
{
public:

	// トリオンを消費する関数(引数: 消費量)
	using DecreaseTrionFunc = std::function<void(float)>;

	// デフォルトコンストラクタ
	WeaponBase(const Transform& ownerTrans, const DecreaseTrionFunc& decreaseTrion = nullptr);
	// パラメーターを外部から読み込む場合に使うコンストラクタ
	WeaponBase(const Transform& ownerTrans, const std::string& parameterPath, const DecreaseTrionFunc& decreaseTrion = nullptr);

	~WeaponBase() override = default;

	//所持武器専用アニメーション
	virtual int GetIdleAnimeID(void) const = 0;
	virtual int GetAttackAnimeID(void) const = 0;

	void Update(void)override {
		if (!isActive) { return; }
		ActorBase::Update();
	}

	virtual void OnEquip(void) = 0;   // 選ばれた時
	virtual void OnUnequip(void) = 0; // 外れた時

	void SetIsActive(bool Active) {
		isActive = Active;
		//SetJudgeFlg(Active);
		//SetIsDraw(Active);
		Active ? OnEquip() : OnUnequip();

	
	}

	//当たり判定のオンオフ
	// 武器を持つ手(メインスロットは右、サブスロットは左。Jazz が登録時に決める)
	enum class HAND { Right, Left };
	void SetHand(HAND h) { hand = h; }
	HAND GetHand(void) const { return hand; }

	virtual void On(void) {};
	virtual void Off(void) {};

private:

	//更新
	void BaseUpdate(void) override;
	//解放
	void BaseRelease(void) override;

	//アニメーションコントローラーのインスタンス
	AnimationController* anime;

	// 武器がアクティブかどうかのフラグ（true = アクティブ、false = 非アクティブ）
	bool isActive;

	// 武器を持つ手
	HAND hand = HAND::Right;

protected:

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

#pragma endregion

#pragma region セッター関連

	//武器を持たせる場所を指定
	void SetHavePos(const Vector3& pos) { trans.pos = pos; }

#pragma endregion

	// 持ち主の、武器を持つ手のボーン名(手首)
	const char* GetHandBoneName(void) const;

	// 持ち主の手の位置(手首)。弾などを出す位置の基準にする
	Vector3 GetHandPos(void) const;

	// 持ち主の指先の位置。弾を撃つときの出口に使う
	Vector3 GetMuzzlePos(void) const;

	// 手の左右で向きが変わるオフセット用の符号(右手 +1 / 左手 -1)
	float HandSide(void) const { return hand == HAND::Left ? -1.0f : 1.0f; }

	// 持ち主のモデルから、指定のボーンの位置を取る。見つからなければ false
	bool GetOwnerBonePos(const char* boneName, Vector3& out) const;

	// トリオンを消費する(持ち主が消費しない武器(敵の弾など)では何もしない)
	void UseTrion(float cost) const { if (decreaseTrion && cost > 0.0f) { decreaseTrion(cost); } }

	// この武器のトリオン消費量(パラメーター Init の key)。無ければ fallback を使う
	// パラメーターは Init の最後に解放されるので、Load(または Init より前)で読んで覚えておくこと
	float GetTrionCostParameter(const std::string& key, float fallback) const {
		return IsParameterExist("Init", key) ? GetParameter("Init", key) : fallback;
	}

	const Transform& ownerTrans;

	// トリオンを消費する関数(持ち主から渡される。未設定ならnullptr)
	const DecreaseTrionFunc decreaseTrion;
};

