#include "TutorialScene.h"

#include <algorithm>
#include <cfloat>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iterator>
#include <vector>

#include "../../Utility/Utility.h"

#include "../../Application/Application.h"

#include "../../Manager/Input/InputManager.h"
#include "../../Manager/Sound/SoundManager.h"
#include "../../Manager/Font/FontManager.h"

#include "../../Manager/Camera/CurrentCamera.h"
#include "../../Manager/Camera/ShoulderCamera/ShoulderCamera.h"

#include "../SceneManager.h"

#include "../ActorUseDefine.h"

#include "../../Object/Jazz/Jazz.h"
#include "../../Object/MessageWindow/MessageWindow.h"
#include "../../Object/KeyGuide/KeyGuide.h"
#include "../../Object/Stage/StageTutrial/StageTutrial.h"

#include "../../Object/Mannequin/Mannequin.h"
#include "../../Object/Weapon/Asteroid/Asteroid.h"
#include "../../Object/Weapon/Manager/ShooterConfig.h"

#include "../../Object/Common/Collider/ColliderBase.h"
#include "../../Object/Common/DataLoad/ParameterLoad.h"
#include "../../Object/Common/DataLoad/BattleParameter.h"
#include "../../Object/Common/MeshSlicer/CutMeshBuilder.h"

#include "../../Manager/Collision/CollisionManager.h"

#include "../../Object/Common/CuttableActor/CuttableActor.h"
#include "../../Object/Common/MeshSlicer/CutRequestQueue.h"

namespace
{
	bool Down(KEY_TYPE key) { return Input::GetIns().GetInfo(key).down; }
	bool Now(KEY_TYPE key) { return Input::GetIns().GetInfo(key).now; }

	bool IsMoving(void)
	{
		return Now(KEY_TYPE::PlayerMoveFront) || Now(KEY_TYPE::PlayerMoveBack)
			|| Now(KEY_TYPE::PlayerMoveRight) || Now(KEY_TYPE::PlayerMoveLeft);
	}

	// 実際にエイムできているか(アステロイドかハウンドを分割している間しかエイムできないので、キーだけでは判定しない)
	bool IsAiming(void)
	{
		const ShoulderCamera* cam = dynamic_cast<const ShoulderCamera*>(&CurrentCamera::Get());
		return cam != nullptr && cam->IsAiming();
	}

	// 課題の操作をしたかの判定(IDは課題ファイルのIDと対応する)
	struct StepAction
	{
		const char* id;
		// このフレームで課題の操作をしたか(操作で判定しない課題はnullptr)
		bool (*isDone)(void);
		// マネキンを相手にする課題か
		bool useMannequin = false;
	};

	// 使える課題の一覧
	const StepAction STEP_ACTIONS[] = {
		{ "Move", []() { return IsMoving(); } },
		{ "Dash", []() { return IsMoving() && Now(KEY_TYPE::PlayerDash); } },
		{ "Jump", []() { return Down(KEY_TYPE::PlayerJump); } },
		{ "MainAttack", []() { return Down(KEY_TYPE::PlayerMain); } },
		{ "MainSwitch", []() { return Down(KEY_TYPE::PlayerMainSwitch); } },
		{ "SubAttack", []() { return Down(KEY_TYPE::PlayerSub); } },
		{ "SubSwitch", []() { return Down(KEY_TYPE::PlayerSubSwitch); } },
		{ "Aim", []() { return IsAiming(); } },
		{ "Target", nullptr, true },	// ロックオンしたマネキンを撃ち抜く
		{ "Shield", nullptr, true },	// マネキンの弾をシールドで防ぐ
		{ "Senku", nullptr, true },	// マネキンを旋空で斬る
	};

	// 課題をクリアしてから、次の課題へ進むまでのフレーム
	constexpr int CLEAR_WAIT_FRAME = 60;

	// マネキンのモデル / パラメーターのフォルダ(Mannequinクラスと同じもの)
	constexpr const char* MANNEQUIN_MODEL = "Data/Model/Mannequin/mannequin.mv1";
	constexpr const char* MANNEQUIN_PARAMETER = "Data/Parameter/Mannequin/";

	// マネキンの身長(cm。モデルの大きさによらず、この高さにそろえる)
	constexpr float MANNEQUIN_HEIGHT = 220.0f;

	// プレイヤーからマネキンまでの距離(cm)と、狭い所での最短距離
	constexpr float MANNEQUIN_DISTANCE = 900.0f;
	constexpr float MANNEQUIN_DISTANCE_MIN = 250.0f;

	// マネキンが撃つ弾の数(使い回す)・間隔(フレーム)・速さ(ダメージは攻撃力・トリオン消費の表)
	constexpr int BULLET_NUM = 8;
	constexpr int SHOT_INTERVAL = 90;
	constexpr float BULLET_SPEED = 30.0f;

	// 弾が狙う、プレイヤーの足元からの高さ / マネキンの中心から弾を出す距離
	constexpr float BULLET_AIM_HEIGHT = 128.0f;
	constexpr float BULLET_MUZZLE = 130.0f;

	// トリオンがこの割合を切ったら回復する(練習中にゲームオーバーにならないように)
	constexpr float TRION_RECOVER_RATIO = 0.3f;

	// マネキンが撃つ弾(シールドに防がれたら知らせる)
	class TutorialBullet : public Asteroid
	{
	public:
		TutorialBullet(const Transform& ownerTrans, const ShooterConfig& config, std::function<void(void)> onBlocked) :
			Asteroid(ownerTrans, config),
			onBlocked(std::move(onBlocked))
		{
		}

		void OnCollision(COLLIDER_TAG ownTag, const ColliderBase& other, const CollisionResult& result) override
		{
			const bool wasFlying = (GetState() == STATE::Flying);

			Asteroid::OnCollision(ownTag, other, result);

			// 飛んでいた弾が、今の衝突で消えた
			if (wasFlying && GetState() == STATE::Dead && other.GetTag() == COLLIDER_TAG::PlayerShield) { onBlocked(); }
		}

	private:
		std::function<void(void)> onBlocked;
	};

	// 説明の枠
	constexpr int WINDOW_W = 860;
	constexpr int WINDOW_H = 170;
	constexpr int WINDOW_X = (App::SCREEN_SIZE_X - WINDOW_W) / 2;
	constexpr int WINDOW_Y = 30;

	// 会話の内容を書いたファイル
	constexpr const char* TALK_PATH = "Data/Tutorial/Talk.csv";

	// 課題の内容を書いたファイル
	constexpr const char* STEP_PATH = "Data/Tutorial/Step.csv";

	// CSVの1行を、カンマで分ける("で囲まれた中のカンマでは分けない)
	std::vector<std::string> SplitCsv(const std::string& line)
	{
		std::vector<std::string> cells(1);
		bool quoted = false;
		for (std::size_t i = 0; i < line.size(); i++) {
			const char c = line[i];
			if (c == '"') {
				// 囲みの中の""は、"そのもの
				if (quoted && i + 1 < line.size() && line[i + 1] == '"') { cells.back() += c; i++; }
				else { quoted = !quoted; }
			}
			else if (c == ',' && !quoted) { cells.emplace_back(); }
			else { cells.back() += c; }
		}
		return cells;
	}

	// CSVを読み込む(空行と、#で始まる行は飛ばす)
	std::vector<std::vector<std::string>> ReadCsv(const char* path)
	{
		std::vector<std::vector<std::string>> rows;
		std::ifstream file(path);
		std::string line;
		while (std::getline(file, line)) {
			if (!line.empty() && line.back() == '\r') { line.pop_back(); }
			if (line.empty() || line.front() == '#') { continue; }

			rows.push_back(SplitCsv(line));
		}
		return rows;
	}

	// 横の中央に文字を描く
	void DrawCenterString(int y, const char* text, unsigned int color, int font)
	{
		const int width = GetDrawStringWidthToHandle(text, static_cast<int>(strlen(text)), font);
		DrawStringToHandle(App::SCREEN_SIZE_X_HALF - width / 2, y, text, color, font);
	}
}

TutorialScene::TutorialScene() : SceneBase(),
	player(nullptr),
	messageWindow(nullptr),
	talks(),
	steps(),
	phase(PHASE::Wait),
	step(0),
	progress(0),
	waitFrame(0),
	isReturning(false),
	mannequin(nullptr),
	mannequinId(0),
	mannequinLocked(false),
	mannequinDone(false),
	mannequinModel(-1),
	mannequinMesh(),
	bullets(),
	shotTimer(0)
{
}

void TutorialScene::SubPostLoad(void)
{
	// 音声はゲームシーンと同じものを使う
	Snd::GetIns().ChangeScene("Game");

	CutRequestQueue::Clear();

	player = new Jazz();
	AddActor(player);
	AddActor(new StageTutrial());

	// マネキンをロックオンできるようにする
	player->SetLockCandidateSource([this](std::vector<LockCandidate>& out) {
		if (mannequin != nullptr && !mannequinDone) { out.push_back({ mannequinId, mannequin->GetTrans().pos }); }
	});

	// マネキンが撃つ弾
	for (int i = 0; i < BULLET_NUM; i++) {
		Asteroid* bullet = new TutorialBullet(
			player->GetTrans(),
			ShooterConfig::MakeEnemyAsteroid(BULLET_SPEED, BattleParameter::Get("AsteroidDamage")),
			[this]() { AddProgress("Shield"); });
		AddActor(bullet);
		bullet->Disappear();
		bullets.push_back(bullet);
	}

	// 教官の会話(UIの一番手前に出すため、最後に追加する)
	LoadTalk();
	LoadStep();
	messageWindow = new MessageWindow();
	AddActor(messageWindow);
	if (!talks["Name"].empty()) { messageWindow->SetName(talks["Name"].front()); }
	if (!talks["Face"].empty()) { messageWindow->SetFace(talks["Face"].front()); }
}

void TutorialScene::SubPostInit(void)
{
	Snd::GetIns().Play("BGM_GAME");

	LoadMannequin();

	// 教官の話が終わるまで、プレイヤーは動けない
	Input::GetIns().SetPlayerLocked(true);
}

void TutorialScene::CreateCamera(void)
{
	camera = new ShoulderCamera(&ActorSerch<Jazz>(actors)->GetTrans().pos);
}

void TutorialScene::SubPostUpdate(void)
{
	player->RecoverTrionIfLow(TRION_RECOVER_RATIO);

	UpdateCut();

	UpdateMannequin();

	UpdatePhase();

	// 途中でやめる
	if (Down(KEY_TYPE::End)) { ReturnTitle(); }
}

void TutorialScene::UpdateCut(void)
{
	// 判定が終わった後で、切断依頼を実行する
	for (const CutRequest& request : CutRequestQueue::Drain()) {
		CuttableActor* fragment = request.target->Cut(request.plane, request.cutId, request.cutDir);
		if (fragment == nullptr) { continue; }

		AddFragment(fragment);

		// マネキンが斬られたら、残りの半分も消す
		if (request.target == mannequin && !mannequinDone) {
			AddProgress("Senku");
			mannequinDone = true;
			mannequin->StartVanish();
		}
	}

	// 消えた断片を撤去する
	std::vector<ActorBase*> removeList;
	for (ActorBase* a : actors) {
		CuttableActor* c = dynamic_cast<CuttableActor*>(a);
		if (c != nullptr && c->IsVanished()) { removeList.push_back(a); }
	}
	for (ActorBase* a : removeList) {
		if (a == mannequin) {
			// ロックオンした後に、弾で倒された
			if (!mannequinDone && mannequinLocked) { AddProgress("Target"); }
			mannequin = nullptr;
		}
		RemoveActor(a);
	}
}

void TutorialScene::UpdatePhase(void)
{
	switch (phase) {

	case PHASE::Wait:
		if (!player->IsSpawning()) { StartTalk({ "Opening", IsAllClear() ? "Ending" : steps[step].id }); }
		break;

	case PHASE::Talk:
		if (messageWindow->IsOpen()) { break; }

		// 話が終わったら、課題を始める(全て終わっていたら、タイトルへ戻る)
		if (IsAllClear()) {
			phase = PHASE::Finish;
			ReturnTitle();
			break;
		}

		Input::GetIns().SetPlayerLocked(false);
		progress = 0;
		phase = PHASE::Task;
		break;

	case PHASE::Task:
		if (steps[step].isDone != nullptr && steps[step].isDone()) { progress++; }

		if (progress >= steps[step].goal) {
			waitFrame = CLEAR_WAIT_FRAME;
			phase = PHASE::Clear;
		}
		break;

	case PHASE::Clear: {
		waitFrame--;
		if (waitFrame > 0) { break; }

		// クリアの感想に続けて、次の課題の説明(最後だったら、締めの話)をする
		const std::string clearId = steps[step].id + "Clear";
		step++;
		StartTalk({ clearId, IsAllClear() ? "Ending" : steps[step].id });
		break;
	}

	case PHASE::Finish:
		// 切り替え中で受け付けられなかった時のため、戻れるまで頼み続ける
		ReturnTitle();
		break;
	}
}

void TutorialScene::LoadTalk(void)
{
	talks.clear();

	for (const std::vector<std::string>& cells : ReadCsv(TALK_PATH)) {
		if (cells.size() < 2 || cells[1].empty()) { continue; }

		talks[cells[0]].push_back(cells[1]);
	}
}

void TutorialScene::LoadStep(void)
{
	steps.clear();

	for (const std::vector<std::string>& cells : ReadCsv(STEP_PATH)) {
		if (cells.size() < 4) { continue; }

		// 判定の用意がないIDの行は飛ばす
		const auto action = std::find_if(std::begin(STEP_ACTIONS), std::end(STEP_ACTIONS),
			[&](const StepAction& a) { return cells[0] == a.id; });
		if (action == std::end(STEP_ACTIONS)) { continue; }

		Step newStep;
		newStep.id = cells[0];
		newStep.text = cells[1];
		newStep.keyText = cells[2];
		newStep.goal = (std::max)(1, std::atoi(cells[3].c_str()));
		newStep.isDone = action->isDone;
		newStep.useMannequin = action->useMannequin;
		steps.push_back(newStep);
	}
}

void TutorialScene::StartTalk(const std::vector<std::string>& ids)
{
	std::vector<std::string> lines;
	for (const std::string& id : ids) {
		const auto it = talks.find(id);
		if (it == talks.end()) { continue; }
		lines.insert(lines.end(), it->second.begin(), it->second.end());
	}

	// 話している間は、プレイヤーを動かせなくする(決定キーとジャンプが同じキーのため)
	Input::GetIns().SetPlayerLocked(true);

	messageWindow->Open(lines);
	phase = PHASE::Talk;
}

bool TutorialScene::IsStep(const char* id)const
{
	return !IsAllClear() && steps[step].id == id;
}

void TutorialScene::AddProgress(const char* id)
{
	if (phase == PHASE::Task && IsStep(id)) { progress++; }
}

void TutorialScene::LoadMannequin(void)
{
	mannequinModel = MV1LoadModel(MANNEQUIN_MODEL);
	if (!CutMeshBuilder::FromModel(mannequinModel, mannequinMesh)) { return; }

	// 足元の中心を原点にして、身長をそろえる
	Vector3 minPos(FLT_MAX);
	Vector3 maxPos(-FLT_MAX);
	for (const CutVertex& v : mannequinMesh.vertices) {
		minPos.x = (std::min)(minPos.x, v.pos.x);
		minPos.y = (std::min)(minPos.y, v.pos.y);
		minPos.z = (std::min)(minPos.z, v.pos.z);
		maxPos.x = (std::max)(maxPos.x, v.pos.x);
		maxPos.y = (std::max)(maxPos.y, v.pos.y);
		maxPos.z = (std::max)(maxPos.z, v.pos.z);
	}

	// Mannequinがパラメーターの拡大率を掛けるので、その分を割っておく
	const float scale = ParameterLoad(MANNEQUIN_PARAMETER).GetParameter("Init", "Scale");
	const float height = (maxPos.y - minPos.y) * scale;
	if (height <= 0.0f) { return; }

	const Vector3 foot((minPos.x + maxPos.x) * 0.5f, minPos.y, (minPos.z + maxPos.z) * 0.5f);
	for (CutVertex& v : mannequinMesh.vertices) { v.pos = (v.pos - foot) * (MANNEQUIN_HEIGHT / height); }
}

void TutorialScene::UpdateMannequin(void)
{
	const bool active = (phase == PHASE::Talk || phase == PHASE::Task);
	const bool use = !IsAllClear() && steps[step].useMannequin;

	// 撃つのは、シールドの課題の間だけ
	const bool shooting = (phase == PHASE::Task && IsStep("Shield"));
	if (!shooting) {
		ClearBullets();
		shotTimer = SHOT_INTERVAL;
	}

	if (!use) {
		// もう使わないので消す
		if (mannequin != nullptr && !mannequinDone) {
			mannequinDone = true;
			mannequin->StartVanish();
		}
		return;
	}

	// いなければ出す(倒されて消えた後も、課題が終わるまで出し直す)
	if (mannequin == nullptr) {
		if (active) { SpawnMannequin(); }
		return;
	}

	if (mannequinDone) { return; }

	if (player->GetLockTargetId() == mannequinId) { mannequinLocked = true; }

	if (shooting && --shotTimer <= 0) {
		shotTimer = SHOT_INTERVAL;
		FireBullet();
	}
}

void TutorialScene::SpawnMannequin(void)
{
	if (mannequinMesh.IsEmpty()) { return; }

	mannequin = new Mannequin(FindMannequinPos(), false, player->GetTrans().pos, mannequinMesh, mannequinModel);
	AddActor(mannequin);

	mannequinId++;
	mannequinLocked = false;
	mannequinDone = false;
}

Vector3 TutorialScene::FindMannequinPos(void)const
{
	const Vector3 origin = player->GetTrans().pos;

	// カメラの正面(水平)
	Vector3 forward = camera->GetRotation().Rotate(Vector3(0.0f, 0.0f, 1.0f));
	forward.y = 0.0f;
	forward = (forward.LengthSq() > 1.0e-6f) ? forward.Normalized() : Vector3(0.0f, 0.0f, 1.0f);

	// 正面から順に、壁に当たらない向きを探す。なければ一番遠くまで空いている向きにする
	Vector3 best = origin + forward * MANNEQUIN_DISTANCE_MIN;
	float bestDistance = 0.0f;

	for (const float deg : { 0.0f, 30.0f, -30.0f, 60.0f, -60.0f, 90.0f, -90.0f, 135.0f, -135.0f, 180.0f }) {
		const Vector3 dir = Quaternion::FromRotationY(deg * DX_PI_F / 180.0f).Rotate(forward);

		RaycastHit hit;
		float distance = MANNEQUIN_DISTANCE;
		if (GetCollisionManager()->RaycastStage(origin + Vector3(0.0f, 100.0f, 0.0f), dir, MANNEQUIN_DISTANCE + 100.0f, hit)) {
			distance = (std::min)(distance, hit.distance - 100.0f);
		}
		if (distance < MANNEQUIN_DISTANCE_MIN || distance <= bestDistance) { continue; }

		// 床のない所には出さない
		Vector3 pos = origin + dir * distance;
		if (!GetCollisionManager()->RaycastStage(pos + Vector3(0.0f, 150.0f, 0.0f), Vector3(0.0f, -1.0f, 0.0f), 500.0f, hit)) { continue; }
		pos.y = hit.point.y;

		best = pos;
		bestDistance = distance;
		if (distance >= MANNEQUIN_DISTANCE) { break; }
	}

	return best;
}

void TutorialScene::FireBullet(void)
{
	const Vector3 target = player->GetTrans().pos + Vector3(0.0f, BULLET_AIM_HEIGHT, 0.0f);
	const Vector3 toTarget = target - mannequin->GetTrans().pos;
	if (toTarget.LengthSq() < 1.0e-6f) { return; }
	const Vector3 dir = toTarget.Normalized();

	for (Asteroid* bullet : bullets) {
		if (bullet->GetState() == Asteroid::STATE::Flying) { continue; }

		// マネキン自身に当たらないよう、少し前から撃つ
		bullet->Appear();
		bullet->Place(mannequin->GetTrans().pos + dir * BULLET_MUZZLE, Vector3(bullet->GetBaseScale()));
		bullet->Fire(dir);
		break;
	}
}

void TutorialScene::ClearBullets(void)
{
	for (Asteroid* bullet : bullets) {
		if (bullet->GetState() == Asteroid::STATE::Flying) { bullet->Disappear(); }
	}
}

bool TutorialScene::IsAllClear(void)const
{
	return step >= static_cast<int>(steps.size());
}

void TutorialScene::ReturnTitle(void)
{
	if (isReturning) { return; }

	// フェードの途中などは、頼んでも受け付けられずに捨てられる。
	// そのまま戻る途中の扱いにすると、もうEscが効かなくなるので、次に押された時にやり直す
	if (SceneManager::GetIns().IsTransition()) { return; }

	isReturning = true;
	SceneManager::GetIns().ChangeSceneFade(SCENE_ID::Title);
}

void TutorialScene::SubPreRelease(void)
{
	// 操作の禁止が、次のシーンに残らないようにする
	Input::GetIns().SetPlayerLocked(false);
}

void TutorialScene::SubPostRelease(void)
{
	// actorsはもう解放されている
	mannequin = nullptr;
	bullets.clear();

	if (mannequinModel != -1) {
		MV1DeleteModel(mannequinModel);
		mannequinModel = -1;
	}
}

void TutorialScene::SubUiDraw(void)
{
	// 課題の表示は、教官に言われてからクリアするまで
	if (phase != PHASE::Task && phase != PHASE::Clear) { return; }

	// 枠
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 160);
	DrawBox(WINDOW_X, WINDOW_Y, WINDOW_X + WINDOW_W, WINDOW_Y + WINDOW_H, 0x000000, TRUE);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

	const int bigFont = Font::GetIns().GetFont(FontKinds::Marumiya40);
	const int smallFont = Font::GetIns().GetFont(FontKinds::Default20);

	const Step& current = steps[step];

	// 課題の番号 / 戻り方
	DrawFormatStringToHandle(WINDOW_X + 15, WINDOW_Y + 12, 0xffffff, smallFont, "%d / %d", step + 1, static_cast<int>(steps.size()));
	const std::string quit = "{End} やめる";
	KeyGuide::DrawGuide(WINDOW_X + WINDOW_W - 20.0f - KeyGuide::GuideWidth(quit, smallFont), WINDOW_Y + 6.0f, quit, 0xffffff, smallFont);

	// 課題の文章と操作の説明(説明の {Jump} などは、キーの絵になる)
	const bool cleared = (phase == PHASE::Clear);
	DrawCenterString(WINDOW_Y + 45, cleared ? "OK!" : current.text.c_str(), cleared ? 0xffff00 : 0xffffff, bigFont);
	KeyGuide::DrawGuideCenter(static_cast<float>(App::SCREEN_SIZE_X_HALF), WINDOW_Y + 99.0f, current.keyText, 0x80d8ff, smallFont);

	// 進み具合
	constexpr int BAR_MARGIN = 30;
	const int barLeft = WINDOW_X + BAR_MARGIN;
	const int barRight = WINDOW_X + WINDOW_W - BAR_MARGIN;
	const float rate = (std::min)(1.0f, static_cast<float>(progress) / static_cast<float>(current.goal));
	DrawBox(barLeft, WINDOW_Y + 142, barRight, WINDOW_Y + 154, 0x404040, TRUE);
	DrawBox(barLeft, WINDOW_Y + 142, barLeft + static_cast<int>((barRight - barLeft) * rate), WINDOW_Y + 154, 0x48e0ff, TRUE);
}