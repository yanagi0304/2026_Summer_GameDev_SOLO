#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../SceneBase.h"

#include "../../Object/Common/MeshSlicer/CutMesh.h"
#include "../../Object/Common/CuttableActor/CuttableActor.h"
#include "../../Object/Enemy/Navigation/NavGrid.h"
#include "../../Object/Enemy/Navigation/AStar.h"
#include "../../Object/Enemy/Navigation/NavManager.h"
#include "../../Object/Enemy/EnemyManager.h"
#include "../../Object/Stage/BossAtmosphere/BossAtmosphere.h"

class Jazz;
class MessageWindow;

class GameScene : public SceneBase
{
public:
	GameScene();
	~GameScene()override = default;

private:

#pragma region 主要関数再定義

	// 読み込み
	void SubPostLoad(void)override;

	// 初期化
	void SubPostInit(void)override;

	// 更新
	void SubPostUpdate(void)override;

	// 描画(ステージなどを描く前)
	void SubPreDraw(void)override;

	// 描画(メイン処理の後)
	void SubPostDraw(void)override;

	// 半透明の描画
	void SubAlphaDraw(void)override;

	// UI描画
	void SubUiDraw(void)override;

	// 解放(メイン処理の前)
	void SubPreRelease(void)override;

#pragma endregion

	bool UseSkyBox(void)const override { return true; }

	void CreateCamera(void)override;

	// 目的の表示(開始時は中央に大きく、その後は画面の上に小さく出す)
	void DrawObjective(void)const;

	// 戦いの流れ
	enum class PHASE
	{
		Wait,		// プレイヤーの生成演出を待つ
		Battle,		// ウェーブの敵との戦い
		BossTalk,	// ボスと戦う前の会話
		Boss,		// ボスとの戦い
		Victory,	// 勝った後の会話
		Defeat,		// 負けた後の会話
	};

	// 会話の内容をファイルから読み込む
	void LoadTalk(void);

	// 指定したIDのセリフを順につなげて会話を始め、次の段階へ移る(話している間は、プレイヤーを動かせない)
	void StartTalk(const char* id, PHASE next);

	// 戦いの流れの更新
	void UpdatePhase(void);

	// 会話ウィンドウ(所有はシーンのactors)
	MessageWindow* messageWindow = nullptr;

	// 会話の内容(ID -> セリフの一覧)
	std::map<std::string, std::vector<std::string>> talks;

	// 今の段階
	PHASE phase = PHASE::Wait;

	// 次の画面へ移り始めたか
	bool isLeaving = false;

	// ボス戦の時だけ出す、燃える街の煙・火と、赤い空・もや
	BossAtmosphere bossAtmosphere;

	// 敵の残りトリオンの表示
	void DrawEnemyTrion(void)const;

	// ゲームが始まってからのフレーム数(目的の表示に使う)
	int objectiveFrame = 0;

	//操縦オブジェ
	ActorBase* operatorObject;

	//debug
	CutMesh front;
	CutMesh back;

	CuttableActor* box_; 
	bool prevC_;

	// ---- 経路探索デバッグ(F3で表示切り替え) ----
	// グリッドを作り、敵の出現(ウェーブ)を管理する
	void NavDebugInit(void);
	void NavDebugUpdate(void);
	void NavDebugDraw(void) const;

	NavGrid navGrid;
	NavManager navManager{ navGrid };	// 経路探索の窓口(1フレームの探索数を制限する)
	std::unique_ptr<EnemyManager> enemyManager;
	bool navShow = false;
	bool navKeyPrev = false;
	bool defeatKeyPrev = false;


};