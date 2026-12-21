#include "GameScene.h"

#include <algorithm>
#include <cstring>
#include <fstream>

#include "../../Utility/Utility.h"

#include "../../Application/Application.h"

#include "../../Manager/TimeScale/TimeScale.h"
#include "../../Manager/Input/InputManager.h"
#include "../../Manager/Sound/SoundManager.h"
#include "../../Manager/Font/FontManager.h"

#include "../../Manager/Camera/ShoulderCamera/ShoulderCamera.h"

#include "../SceneManager.h"

#include "../ActorUseDefine.h"

#include "../Common/PostEffect/CRTPostEffect/CRTPostEffect.h"
#include "../Common/PostEffect/FocusLinesPostEffect/FocusLinesPostEffect.h"

#include "../../Object/Common/DebugObject/BoxDebugObject.h"
#include "../../Object/Common/DebugObject/SphereDebugObject.h"
#include "../../Object/Common/DebugObject/CapsuleDebugObject.h"
#include "../../Object/Common/DebugObject/MeshDebugObject.h"

#include "../../Object/Jazz/Jazz.h"
#include "../../Object/MessageWindow/MessageWindow.h"
#include "../../Object/Stage/Building/Building.h"
#include "../../Object/Stage/Stage.h"
#include "../../Object/Enemy/Enemy.h"
#include "../../Object/Radar/Radar.h"
#include "../../Manager/Collision/CurrentCollisionManager.h"

#include "../../Object/Common/CuttableActor/CuttableActor.h"

#include "../../Object/Common/MeshSlicer/CutRequestQueue.h"
#include "../../Object/Mannequin/Mannequin.h"


namespace
{
	// 会話の内容(書き方は Data/Tutorial/Talk.csv と同じ)
	constexpr const char* TALK_PATH = "Data/Game/Talk.csv";

	// グリッド生成にかかった時間(ミリ秒。デバッグ表示用)
	double g_navBuildMs = 0.0;

	// 敵の足元から、ロックオンで狙う点までの高さ(cm)
	constexpr float LOCK_AIM_HEIGHT = 120.0f;

	// 目的の文章
	const char* const OBJECTIVE_TEXT = "敵をすべて倒せ！";
	const char* const BOSS_TEXT = "ボスを倒せ！";

	// 開始時に目的を大きく出すフレーム(出始め / 消え終わり)と、出る時・消える時にかけるフレーム
	constexpr int OBJECTIVE_START = 30;
	constexpr int OBJECTIVE_END = 210;
	constexpr int OBJECTIVE_FADE = 20;

	// 開始時の目的を出す帯の、上端と高さ
	constexpr int OBJECTIVE_BAND_Y = 220;
	constexpr int OBJECTIVE_BAND_H = 180;

	// 横の中央に文字を描く
	void DrawCenterString(int y, const char* text, unsigned int color, int font)
	{
		const int width = GetDrawStringWidthToHandle(text, static_cast<int>(std::strlen(text)), font);
		DrawStringToHandle(App::SCREEN_SIZE_X_HALF - width / 2, y, text, color, font);
	}
}

GameScene::GameScene() : SceneBase()
{
}

void GameScene::SubPostLoad(void)
{
	Snd::GetIns().ChangeScene("Game");

	//AddActor(new BoxDebugObject(Vector3(20000, 1000, 20000), Vector3::Yonly(-500), false));

	
	Jazz* jazz = new Jazz();
	// トリガー変更画面で選んだ構成で戦う
	jazz->SetLoadout(TriggerLoadout::Selected());
	operatorObject = jazz;
	AddActor(operatorObject);
	AddActor(new Stage("Data/Parameter/Stage/Stage/"));

	// 敵の出現・ウェーブ管理(シーンのActor追加・削除を関数で渡す)
	enemyManager = std::make_unique<EnemyManager>(
		navGrid, navManager, &operatorObject->GetTrans().pos,
		[this](ActorBase* actor) { AddActor(actor); },
		[this](ActorBase* actor) { RemoveActor(actor); });

	// 敵がプレイヤーの隙を狙えるようにする
	enemyManager->SetTargetVulnerable([jazz]() { return jazz->IsVulnerable(); });

	// ハウンドのロックオン対象を渡す(倒れた敵と、生成演出中の敵は除く)
	jazz->SetLockCandidateSource([this](std::vector<LockCandidate>& out) {
		if (!enemyManager) { return; }

		for (const Enemy* enemy : enemyManager->GetEnemies()) {
			if (enemy->IsDefeated() || enemy->IsSpawning()) { continue; }

			// GetPosは足元なので、胴のあたりを狙う
			out.push_back({ enemy->GetId(), enemy->GetPos() + Vector3(0.0f, LOCK_AIM_HEIGHT, 0.0f) });
		}
	});

	// レーダー(倒れた敵と、生成演出中の敵は映さない)
	AddActor(new Radar(&operatorObject->GetTrans().pos, [this](std::vector<RadarTarget>& out) {
		if (!enemyManager) { return; }

		for (const Enemy* enemy : enemyManager->GetEnemies()) {
			if (enemy->IsDefeated() || enemy->IsSpawning()) { continue; }

			out.push_back({ enemy->GetPos(), enemy->GetTrionRate() });
		}
	}));

	//int debugObjNum = 50;
	//float debugObjSpace = 10.0f;
	//for (int i = 0; i < debugObjNum; i++) {
	//	AddActor(new SphereDebugObject(50.0f, Vector3::Xonly(debugObjSpace * (float)(debugObjNum / 2) - ((float)debugObjSpace * i))));
	//	AddActor(new SphereDebugObject(50.0f, Vector3::Zonly(debugObjSpace * (float)(debugObjNum / 2) - ((float)debugObjSpace * i))));
	//}

	// 負けた時は、すぐにゲームオーバー画面へ移らず、会話をはさむ
	jazz->SetOnBailOutEnd([this]() { StartTalk("Defeat", PHASE::Defeat); });

	// 会話(UIの一番手前に出すため、最後に追加する)
	LoadTalk();
	messageWindow = new MessageWindow();
	AddActor(messageWindow);
	if (!talks["Name"].empty()) { messageWindow->SetName(talks["Name"].front()); }
	if (!talks["Face"].empty()) { messageWindow->SetFace(talks["Face"].front()); }

	// 生成演出が終わるまで、プレイヤーは動けない
	Input::GetIns().SetPlayerLocked(true);

	// GameScene::SubPostLoad
	//CutRequestQueue::Clear();
	//auto* box = new CuttableActor(COLLIDER_TAG::Stage, false);
	//box->SetMesh(CutMesh::MakeBox(Vector3(200, 200, 200)));
	//box->SetPos(Vector3(0, 100, 200));      // Jazz の前。位置は調整してください
	//AddActor(box);

}

void GameScene::SubPostInit(void)
{
	// ゲームのBGMを流す(ループ。シーンを離れるとChangeSceneで破棄される)
	Snd::GetIns().Play("BGM_GAME");

	NavDebugInit();

	// ボス戦の煙や火を出す場所を、ステージのビルから決めておく
	bossAtmosphere.Init(ActorSerch<Stage>(actors));

	//AddPostEffect(new FocusLinesPostEffect(1.5f, 18.0f, 100.0f));
	
}

void GameScene::SubPostUpdate(void)
{
	UpdatePhase();

	// ボス戦の煙や火・もや
	bossAtmosphere.Update();

	NavDebugUpdate();

	// 敵が出した探索依頼を処理し(1フレームの件数に上限あり)、敵の出現・撤去を進める
	// (会話の間は、敵を出さない)
	navManager.Update();
	if (enemyManager && phase != PHASE::Wait && phase != PHASE::BossTalk) { enemyManager->Update(); }

	// 判定が終わった後で、切断依頼を実行する
	for (const CutRequest& request : CutRequestQueue::Drain()) {
		CuttableActor* fragment = request.target->Cut(request.plane, request.cutId, request.cutDir);
		if (fragment != nullptr) { AddFragment(fragment); }
	}

	std::vector<ActorBase*> removeList;

	for (ActorBase* a : actors) {
		CuttableActor* c = dynamic_cast<CuttableActor*>(a);
		if (c != nullptr && c->IsVanished()) { removeList.push_back(a); }
	}

	for (ActorBase* a : removeList) {
		RemoveActor(a);
	}

	// ゲーム終了処理
	if (Input::GetIns().GetInfo(KEY_TYPE::End).down) {
		SceneManager::GetIns().ChangeSceneFade(SCENE_ID::Title);
	}

}

void GameScene::UpdatePhase(void)
{
	switch (phase)
	{
	case PHASE::Wait:
		// 生成演出が終わったら、戦い始める
		if (const Jazz* jazz = dynamic_cast<const Jazz*>(operatorObject); jazz == nullptr || !jazz->IsSpawning())
		{
			Input::GetIns().SetPlayerLocked(false);
			phase = PHASE::Battle;
		}
		break;

	case PHASE::Battle:
		if (objectiveFrame <= OBJECTIVE_END + OBJECTIVE_FADE) { objectiveFrame++; }

		// ウェーブの敵を全部倒したら(最後の敵のベイルアウト演出が終わってから)、ボスと戦う前の会話
		if (enemyManager && enemyManager->IsWaitingBoss() && !enemyManager->IsBailOutPlaying()) { StartTalk("Opening", PHASE::BossTalk); }
		break;

	case PHASE::BossTalk:
		// 話し終わったら、ボスを出す
		if (messageWindow->IsOpen()) { break; }
		Input::GetIns().SetPlayerLocked(false);
		enemyManager->ReleaseBoss();
		phase = PHASE::Boss;

		// ボス戦は、プレイヤーのトリオンを満タンにして始める
		if (Jazz* jazz = dynamic_cast<Jazz*>(operatorObject)) { jazz->RecoverTrionIfLow(1.0f); }

		// ボス戦の曲に変える
		Snd::GetIns().Stop("BGM_GAME");
		Snd::GetIns().Play("BOSS_BGM");

		// 街が燃え始める(煙や火・赤い空・もやが、少しずつ濃くなる)
		bossAtmosphere.Start();
		break;

	case PHASE::Boss:
	{
		// ボスを倒したら(ベイルアウト演出が終わってから)、勝った後の会話
		// (右Shiftは確認用の強制クリア)
		const bool allEnemiesDefeated = enemyManager && enemyManager->GetWave().IsFinished() && !enemyManager->IsBailOutPlaying();
		if (CheckHitKey(KEY_INPUT_RSHIFT) == 1 || allEnemiesDefeated) { StartTalk("Victory", PHASE::Victory); }
		break;
	}

	case PHASE::Victory:
		if (!messageWindow->IsOpen() && !isLeaving)
		{
			isLeaving = true;
			SceneManager::GetIns().ChangeSceneFade(SCENE_ID::GameClear);
		}
		break;

	case PHASE::Defeat:
		if (!messageWindow->IsOpen() && !isLeaving)
		{
			isLeaving = true;
			SceneManager::GetIns().ChangeSceneFade(SCENE_ID::GameOver);
		}
		break;
	}
}

void GameScene::StartTalk(const char* id, PHASE next)
{
	Input::GetIns().SetPlayerLocked(true);

	const auto it = talks.find(id);
	if (it != talks.end()) { messageWindow->Open(it->second); }

	phase = next;
}

void GameScene::LoadTalk(void)
{
	talks.clear();

	// 1行が「ID,セリフ」(空行と、#で始まる行は飛ばす)
	std::ifstream file(TALK_PATH);
	std::string line;
	while (std::getline(file, line))
	{
		if (!line.empty() && line.back() == '\r') { line.pop_back(); }
		if (line.empty() || line.front() == '#') { continue; }

		const size_t comma = line.find(',');
		if (comma == std::string::npos) { continue; }

		std::string text = line.substr(comma + 1);

		// Excelで保存すると付く、後ろの余分なカンマと、囲みの""を取る
		while (!text.empty() && text.back() == ',') { text.pop_back(); }
		if (text.size() >= 2 && text.front() == '"' && text.back() == '"') { text = text.substr(1, text.size() - 2); }
		if (text.empty()) { continue; }

		talks[line.substr(0, comma)].push_back(text);
	}
}

void GameScene::SubPreRelease(void)
{
	// 操作の禁止が、次のシーンに残らないようにする
	Input::GetIns().SetPlayerLocked(false);

	// もやの設定を元に戻す
	bossAtmosphere.Release();
}

void GameScene::SubPreDraw(void)
{
	// ボス戦の赤い空(スカイボックスの上に重ねる)
	bossAtmosphere.DrawSky();
}

void GameScene::SubPostDraw(void)
{
	NavDebugDraw();
}

void GameScene::SubAlphaDraw(void)
{
	// ボス戦の煙や火
	bossAtmosphere.DrawEffect();
}

void GameScene::DrawObjective(void)const
{
	if (!enemyManager) { return; }

	const WaveController& wave = enemyManager->GetWave();

	// 開始時: 中央に大きく出す
	if (objectiveFrame < OBJECTIVE_END) {
		if (objectiveFrame < OBJECTIVE_START) { return; }

		// 出る時と消える時は、だんだん透明にする
		const int edge = (std::min)(objectiveFrame - OBJECTIVE_START, OBJECTIVE_END - objectiveFrame);
		const float rate = (std::min)(1.0f, static_cast<float>(edge) / OBJECTIVE_FADE);

		SetDrawBlendMode(DX_BLENDMODE_ALPHA, static_cast<int>(160 * rate));
		DrawBox(0, OBJECTIVE_BAND_Y, App::SCREEN_SIZE_X, OBJECTIVE_BAND_Y + OBJECTIVE_BAND_H, 0x000000, TRUE);

		SetDrawBlendMode(DX_BLENDMODE_ALPHA, static_cast<int>(255 * rate));
		DrawCenterString(OBJECTIVE_BAND_Y + 25, OBJECTIVE_TEXT, 0xffffff, Font::GetIns().GetFont(FontKinds::Marumiya80));

		// 最後のボスは数えない
		if (wave.GetWaveTotal() > 1) {
			char text[64];
			snprintf(text, sizeof(text), "全%dウェーブ", wave.GetWaveTotal() - 1);
			DrawCenterString(OBJECTIVE_BAND_Y + 120, text, 0x60b8ff, Font::GetIns().GetFont(FontKinds::Marumiya40));
		}

		SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
		return;
	}

	// 全員倒したら・ボスの前の会話の間は、出さない
	if (wave.IsFinished() || enemyManager->IsWaitingBoss()) { return; }

	const bool boss = enemyManager->IsBossWave();

	// その後: 画面の上に小さく出し続ける
	const float rate = (std::min)(1.0f, static_cast<float>(objectiveFrame - OBJECTIVE_END) / OBJECTIVE_FADE);
	constexpr int WIDTH_HALF = 230;

	SetDrawBlendMode(DX_BLENDMODE_ALPHA, static_cast<int>(130 * rate));
	DrawBox(App::SCREEN_SIZE_X_HALF - WIDTH_HALF, 15, App::SCREEN_SIZE_X_HALF + WIDTH_HALF, 95, 0x000000, TRUE);

	SetDrawBlendMode(DX_BLENDMODE_ALPHA, static_cast<int>(255 * rate));
	DrawCenterString(20, boss ? BOSS_TEXT : OBJECTIVE_TEXT, 0xffffff, Font::GetIns().GetFont(FontKinds::Marumiya40));

	// ボス戦では、残りの数の代わりにボスのトリオンを出す(DrawEnemyTrion)
	if (!boss) {
		char text[64];
		if (wave.GetPhase() == WaveController::Phase::Resting) { snprintf(text, sizeof(text), "まもなく次の敵が来る"); }
		else {
			// 残りの数は、これから出てくる敵も含める
			snprintf(text, sizeof(text), "ウェーブ %d / %d　残り %d体",
				wave.GetWaveNumber(), wave.GetWaveTotal() - 1, enemyManager->GetAliveCount() + wave.GetRemainingToSpawn());
		}
		DrawCenterString(67, text, 0x60b8ff, Font::GetIns().GetFont(FontKinds::Default20));
	}

	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void GameScene::DrawEnemyTrion(void)const
{
	// ボス戦の時だけ出す
	if (!enemyManager || !enemyManager->IsBossWave() || enemyManager->GetEnemies().size() != 1) { return; }

	const Enemy* enemy = enemyManager->GetEnemies().front();
	const float rate = (std::max)(0.0f, (std::min)(1.0f, enemy->GetTrionRate()));

	constexpr int WIDTH = 460;
	constexpr int HEIGHT = 14;
	constexpr int Y = 106;
	const int x = App::SCREEN_SIZE_X_HALF - WIDTH / 2;

	DrawBox(x - 3, Y - 3, x + WIDTH + 3, Y + HEIGHT + 3, 0x000000, TRUE);
	DrawBox(x, Y, x + static_cast<int>(WIDTH * rate), Y + HEIGHT, 0xff4040, TRUE);
	DrawBox(x - 3, Y - 3, x + WIDTH + 3, Y + HEIGHT + 3, 0xffffff, FALSE);
}

void GameScene::SubUiDraw(void)
{
	DrawObjective();
	DrawEnemyTrion();

	if (navShow)
	{
		DrawFormatString(0, 60, 0xffffff, "[F3] NavDebug: red=blocked cell / cyan=enemy path / green line=enemy sees you");
		DrawFormatString(0, 80, 0xffffff, "[F4] defeat all enemies (debug)");

		if (enemyManager)
		{
			const WaveController& wave = enemyManager->GetWave();
			if (wave.IsFinished())
			{
				DrawString(0, 100, "ALL WAVES CLEARED", 0xffff00);
			}
			else
			{
				DrawFormatString(0, 100, 0xffffff, "WAVE %d/%d  alive:%d  to-spawn:%d  rest:%.1fs",
					wave.GetWaveNumber(), wave.GetWaveTotal(), enemyManager->GetAliveCount(), wave.GetRemainingToSpawn(),
					(wave.GetPhase() == WaveController::Phase::Resting) ? wave.GetRestRemainingFrames() / 60.0f : 0.0f);
			}
		}

		DrawFormatString(0, 120, 0xffffff, "NavQueue: pending=%d processed=%d/frame search=%.3fms",
			navManager.GetPendingCount(), navManager.GetLastProcessedCount(), navManager.GetLastUpdateMs());

		// 重さの切り分け用(出現1回にかかった時間と、その中のモデル準備の時間)
		DrawFormatString(0, 140, 0xffffff, "FPS:%.0f  lastSpawn=%.1fms (model=%.1fms)  grid walkable=%d/%d (build %.0fms)",
			GetFPS(), enemyManager ? enemyManager->GetLastSpawnMs() : 0.0, Enemy::GetLastModelLoadMs(),
			navGrid.CountWalkable(), navGrid.GetWidth() * navGrid.GetHeight(), g_navBuildMs);


		// グリッドの細かさと、対象の範囲(m)
		DrawFormatString(0, 160, 0xffffff, "grid %dx%d  cell=%.0fcm  area=%.0fm x %.0fm",
			navGrid.GetWidth(), navGrid.GetHeight(), navGrid.GetCellSize(),
			(navGrid.GetConfig().maxPos.x - navGrid.GetConfig().minPos.x) / 100.0f, (navGrid.GetConfig().maxPos.z - navGrid.GetConfig().minPos.z) / 100.0f);

		// グリッド生成の内訳(ミリ秒)
		const NavGrid::BuildTimings& bt = navGrid.GetBuildTimings();
		DrawFormatString(0, 180, 0xffffff, "build detail: floors=%.0f walls=%.0f reachable=%.0f nearest=%.0f", bt.floorsMs, bt.obstaclesMs, bt.reachableMs, bt.nearestMs);

		// プレイヤーの段差判定の結果(なぜ登れた/登れないか)
		if (const CharacterBase* player = dynamic_cast<const CharacterBase*>(operatorObject))
		{
			static const char* const NAMES[] = { "Disabled", "NotPressing", "Progressing", "NotBlockedYet", "NotGrounded", "NoStageObstacle", "WallTooTall", "LimitReached", "Lifting" };
			static StepClimbDebug lastEvent;
			const StepClimbDebug& sd = player->GetStepClimbDebug();

			// 押していない・進めている・まだ数フレーム・空中は、入れ替わりが速いので、それ以外の結果だけ残す
			if (sd.result != StepClimbResult::NotPressing && sd.result != StepClimbResult::Progressing && sd.result != StepClimbResult::NotBlockedYet && sd.result != StepClimbResult::NotGrounded) { lastEvent = sd; }

			DrawFormatString(0, 200, 0xffffff, "Step now : %s  wallDist=%.0f  lifted=%.0f  progress=%.1f  y=%.1f  clearance=%.1f", NAMES[static_cast<int>(sd.result)], sd.wallDistance, sd.lifted, sd.progress, player->GetTrans().pos.y, sd.groundClearance);
			DrawFormatString(0, 220, 0xffff00, "Step last: %s  wallDist=%.0f  lifted=%.0f", NAMES[static_cast<int>(lastEvent.result)], lastEvent.wallDistance, lastEvent.lifted);
			DrawFormatString(0, 280, 0xffffff, "Grounded: flag=%d  nearGround(used for jump)=%d", player->GetGroundFlag() ? 1 : 0, player->IsGroundedLoose() ? 1 : 0);
			// 速度(1フレームあたり)。滑り落ちているかを見るため: 入力なしで地面にいるのに、水平の速度が0にならなければ滑っている
			if (const PhysicsBody* body = player->GetPhysicsBody())
			{
				const Vector3 v = body->GetVelocity();
				DrawFormatString(0, 300, 0xffffff, "Vel: horizontal=%.2f  vertical=%.2f", std::sqrt(v.x * v.x + v.z * v.z), v.y);
			}
		}

		// ステージへのレイの実測値(段差の高さと、レイが機能しているかを調べるため)
		if (operatorObject != nullptr && CurrentCollisionManager::Exists())
		{
			CollisionManager& cm = CurrentCollisionManager::Get();
			const Vector3 pp = operatorObject->GetTrans().pos;
			Vector3 fwd = operatorObject->GetTrans().rotation.Rotate(Vector3(0.0f, 0.0f, 1.0f));
			fwd.y = 0.0f;
			fwd = fwd.LengthSq() > 1.0e-6f ? fwd.Normalized() : Vector3(0.0f, 0.0f, 1.0f);

			RaycastHit hit;
			const bool down = cm.RaycastStage(pp + Vector3(0.0f, 50.0f, 0.0f), Vector3(0.0f, -1.0f, 0.0f), 250.0f, hit);
			DrawFormatString(0, 240, 0xffffff, "RayDown(stage): %s  groundY=%.1f  playerY=%.1f", down ? "HIT" : "MISS", down ? hit.point.y : 0.0f, pp.y);

			// 進行(正面)方向へ、足元から指定の高さで飛ばした時の、壁までの距離(cm)。当たらなければ--
			// 地面(真下のレイが当たった高さ)を基準にする。当たらなければ足元の高さ
			const float groundY = down ? hit.point.y : pp.y;
			const float heights[5] = { 2.0f, 5.0f, 10.0f, 20.0f, 40.0f };
			char buffer[160];
			int length = snprintf(buffer, sizeof(buffer), "RayFwd(150cm) above GROUND:");
			for (float h : heights)
			{
				const bool ok = cm.RaycastStage(Vector3(pp.x, groundY + h, pp.z), fwd, 150.0f, hit);
				length += snprintf(buffer + length, sizeof(buffer) - length, "  +%.0f:", h);
				length += ok ? snprintf(buffer + length, sizeof(buffer) - length, "%.0f", hit.distance) : snprintf(buffer + length, sizeof(buffer) - length, "--");
			}
			DrawString(0, 260, buffer, 0xffffff);
		}	}
}

void GameScene::CreateCamera(void)
{
	camera = new ShoulderCamera(&ActorSerch<Jazz>(actors)->GetTrans().pos);
}

// ---- 経路探索デバッグ ----

void GameScene::NavDebugInit(void)
{
	const LONGLONG buildStart = GetNowHiPerformanceCount();

	// ステージの範囲をグリッドの対象にする
	Stage* stage = ActorSerch<Stage>(actors);
	if (stage == nullptr || operatorObject == nullptr) { return; }

	const MV1_REF_POLYGONLIST ref = MV1GetReferenceMesh(stage->GetTrans().model, -1, TRUE, TRUE);
	if (ref.PolygonNum <= 0) { return; }

	const Vector3 minPos(ref.MinPosition);
	const Vector3 maxPos(ref.MaxPosition);
	const Vector3 playerPos = operatorObject->GetTrans().pos;
	const float sizeX = maxPos.x - minPos.x;
	const float sizeZ = maxPos.z - minPos.z;

	// 単位はcm。プレイヤーのコライダー(半径40、全高220)に合わせる
	NavGrid::Config cfg;
	cfg.minPos = minPos;
	cfg.maxPos = maxPos;
	cfg.floorY = playerPos.y;   // 床は平らな前提で、プレイヤーの足元の高さを床とする
	// セルは100cm。壁の余白がセルの半分強なので、幅2m以上の通路は通れる
	// ステージが極端に大きい場合だけ、セルを大きくして最大400x400セルに収める
	cfg.cellSize = (std::max)((std::max)(sizeX, sizeZ) / 400.0f, 100.0f);
	cfg.agentRadius = 45.0f;
	cfg.agentHeight = 220.0f;
	// 縁石や段差: この高さまでの障害物は乗り越えられるものとして無視する(壁にしない)
	// maxFloorStep(隣のセルとの床の高さの差の上限。初期値60)がこれ以上であること
	cfg.stepHeight = 50.0f;
	cfg.maxFloorStep = 60.0f;

	// プレイヤーのいる場所から歩いて行けないセル(建物の内部など)は、歩行不可にする
	cfg.keepOnlyReachable = true;
	cfg.reachableSeed = playerPos;

	// ステージのメッシュを障害物として登録する(壁・ビルの側面だけがBuildで使われる)
	for (int i = 0; i < ref.PolygonNum; ++i)
	{
		const MV1_REF_POLYGON& polygon = ref.Polygons[i];
		navGrid.AddObstacleTriangle(
			Vector3(ref.Vertexs[polygon.VIndex[0]].Position),
			Vector3(ref.Vertexs[polygon.VIndex[1]].Position),
			Vector3(ref.Vertexs[polygon.VIndex[2]].Position));
	}

	// ビル(ステージの子アクター)も障害物として登録する
	for (const ActorBase* child : stage->GetChildActors())
	{
		const Building* building = dynamic_cast<const Building*>(child);
		if (building == nullptr) { continue; }

		const CutMesh& mesh = building->GetMesh();
		const MATRIX mat = building->GetTrans().GetWorldMatrix();
		const auto toWorld = [&](unsigned int index) {
			return Vector3(VTransform(mesh.vertices[index].pos.ToVECTOR(), mat));
		};

		for (const CutSubMesh& sub : mesh.subMeshes)
		{
			for (size_t i = 0; i + 2 < sub.indices.size(); i += 3)
			{
				navGrid.AddObstacleTriangle(toWorld(sub.indices[i]), toWorld(sub.indices[i + 1]), toWorld(sub.indices[i + 2]));
			}
		}
	}

	// メッシュに無い障害物を手で足したい時は、CSVにボックスを書く(無ければ何もしない)
	// CSVの書式: centerX,centerY,centerZ,halfX,halfY,halfZ,rotYDeg (#でコメント)
	navGrid.LoadObstaclesCsv("Data/Navigation/TutrialStage_Obstacles.csv");

	navGrid.Build(cfg);

	g_navBuildMs = (GetNowHiPerformanceCount() - buildStart) / 1000.0;
}
void GameScene::NavDebugUpdate(void)
{
	// F3で表示切り替え
	const bool keyNow = (CheckHitKey(KEY_INPUT_F3) == 1);
	if (keyNow && !navKeyPrev) { navShow = !navShow; }
	navKeyPrev = keyNow;

	// F4で、いる敵を全員倒した状態にする(ウェーブの進行確認用)
	const bool defeatKeyNow = (CheckHitKey(KEY_INPUT_F4) == 1);
	if (defeatKeyNow && !defeatKeyPrev && enemyManager) { enemyManager->DefeatAll(); }
	defeatKeyPrev = defeatKeyNow;
}

void GameScene::NavDebugDraw(void) const
{
	if (!navShow || !navGrid.IsBuilt()) { return; }

	navGrid.DrawDebug(false);

	if (enemyManager) { enemyManager->DrawDebug(); }

	// プレイヤーの段差判定のレイ(直下の地面=黄、前方の障害物=水色、背の高い壁の判定=青。当たった点は赤)
	if (const CharacterBase* player = dynamic_cast<const CharacterBase*>(operatorObject))
	{
		static const unsigned int COLORS[5] = { 0xffff00, 0x00ffff, 0x4060ff, 0x00ff00, 0xff00ff };
		const auto& probes = player->GetStepClimbDebug().probes;
		for (size_t i = 0; i < probes.size(); ++i)
		{
			DrawLine3D(probes[i].from.ToVECTOR(), probes[i].to.ToVECTOR(), COLORS[probes[i].kind % 5]);
			if (probes[i].hit) { DrawSphere3D(probes[i].to.ToVECTOR(), 4.0f, 6, 0xff0000, 0xff0000, TRUE); }
		}
	}}