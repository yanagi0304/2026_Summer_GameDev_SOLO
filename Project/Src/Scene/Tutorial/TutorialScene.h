#pragma once

#include <map>
#include <string>
#include <vector>

#include "../SceneBase.h"

#include "../../Object/Common/MeshSlicer/CutMesh.h"

class Jazz;
class MessageWindow;
class Mannequin;
class Asteroid;

// 教官に教わりながら、操作を1つずつ練習するシーン(敵の役はマネキンがする)
// 会話の内容は Data/Tutorial/Talk.csv、課題の内容は Data/Tutorial/Step.csv に書く
class TutorialScene : public SceneBase
{
public:
	TutorialScene();
	~TutorialScene()override = default;

private:

#pragma region 主要関数再定義

	// 読み込み
	void SubPostLoad(void)override;

	// 初期化
	void SubPostInit(void)override;

	// 更新
	void SubPostUpdate(void)override;

	// UI描画
	void SubUiDraw(void)override;

	// 解放
	void SubPreRelease(void)override;
	void SubPostRelease(void)override;

#pragma endregion

	bool UseSkyBox(void)const override { return true; }

	void CreateCamera(void)override;

	// 切断依頼の実行と、消えた断片の撤去
	void UpdateCut(void);

	// 進行の段階
	enum class PHASE
	{
		Wait,	// プレイヤーの生成演出を待つ
		Talk,	// 教官が話している
		Task,	// 課題を練習している
		Clear,	// 課題をクリアした(「OK!」の表示)
		Finish,	// 終了(タイトルへ戻る)
	};

	// 課題1つぶん
	struct Step
	{
		// 課題のID(会話ファイルのIDも兼ねる)
		std::string id;
		// 課題の文章
		std::string text;
		// 操作の説明
		std::string keyText;
		// クリアに必要な回数(押し続ける課題は、フレーム数)
		int goal = 1;
		// このフレームで課題の操作をしたか(操作で判定しない課題はnullptr。AddProgressで進める)
		bool (*isDone)(void) = nullptr;
		// マネキンを相手にする課題か
		bool useMannequin = false;
	};

	// 進行の更新
	void UpdatePhase(void);

	// 今の課題が、指定したIDか
	bool IsStep(const char* id)const;

	// 指定したIDの課題を練習中なら、1回分進める
	void AddProgress(const char* id);

#pragma region マネキン

	// マネキンの形を読み込む
	void LoadMannequin(void);

	// マネキンの出し入れと、弾を撃つ処理
	void UpdateMannequin(void);

	// マネキンを1体出す
	void SpawnMannequin(void);

	// マネキンを出す場所(プレイヤーの前の、開けた所)を選ぶ
	Vector3 FindMannequinPos(void)const;

	// マネキンからプレイヤーへ、弾を1発撃つ
	void FireBullet(void);

	// 飛んでいる弾を全部消す
	void ClearBullets(void);

#pragma endregion

	// 会話の内容をファイルから読み込む
	void LoadTalk(void);

	// 課題の内容をファイルから読み込む
	void LoadStep(void);

	// 指定したIDのセリフを順につなげて、会話を始める
	void StartTalk(const std::vector<std::string>& ids);

	// 全ての課題が終わったか
	bool IsAllClear(void)const;

	// タイトルへ戻る(2回目以降の呼び出しは無視する)
	void ReturnTitle(void);

	// 操縦するプレイヤー(所有はシーンのactors)
	Jazz* player;

	// 会話ウィンドウ(所有はシーンのactors)
	MessageWindow* messageWindow;

	// 会話の内容(ID -> セリフの一覧)
	std::map<std::string, std::vector<std::string>> talks;

	// 課題の一覧(上から順に行う)
	std::vector<Step> steps;

	// 今の段階
	PHASE phase;

	// 今の課題の番号
	int step;

	// 今の課題の進み具合(回数、または押し続けたフレーム数)
	int progress;

	// 「OK!」を表示している残りフレーム
	int waitFrame;

	// タイトルへの遷移を始めたか
	bool isReturning;

#pragma region マネキン

	// 出ているマネキン(所有はシーンのactors。いなければnullptr)
	Mannequin* mannequin;

	// 今のマネキンの番号(ロックオンの対象を見分けるため、出すたびに増やす)
	int mannequinId;

	// 今のマネキンを、一度でもロックオンしたか
	bool mannequinLocked;

	// 今のマネキンの役目が終わったか(消えるのを待っている)
	bool mannequinDone;

	// マネキンのモデル(テクスチャを貸すので、読み込んだまま残す)と形
	int mannequinModel;
	CutMesh mannequinMesh;

	// マネキンが撃つ弾(所有はシーンのactors。使い回す)
	std::vector<Asteroid*> bullets;

	// 次の弾を撃つまでの残りフレーム
	int shotTimer;

#pragma endregion
};