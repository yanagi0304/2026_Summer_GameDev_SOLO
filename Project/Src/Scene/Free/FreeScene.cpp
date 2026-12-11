#include "FreeScene.h"

#include "../../Manager/Input/InputManager.h"
#include "../../Manager/Sound/SoundManager.h"

#include "../../Manager/Camera/ShoulderCamera/ShoulderCamera.h"

#include "../SceneManager.h"

#include "../../Object/Common/CuttableActor/CuttableActor.h"
#include "../../Object/Common/MeshSlicer/CutRequestQueue.h"

#include "../../Object/Jazz/Jazz.h"
#include "../../Object/Stage/Stage.h"

FreeScene::FreeScene() : SceneBase(),
	player(nullptr)
{
}

void FreeScene::SubPostLoad(void)
{
	// 音声は本編と同じものを使う
	Snd::GetIns().ChangeScene("Game");

	// 前のシーンで残った切断の依頼を捨てる
	CutRequestQueue::Clear();

	player = new Jazz();
	AddActor(player);
	AddActor(new Stage("Data/Parameter/Stage/Stage/"));
}

void FreeScene::SubPostInit(void)
{
	Snd::GetIns().Play("BGM_GAME");
}

void FreeScene::SubPostUpdate(void)
{
	// トリオンは減ってもすぐ満タンに戻す
	player->RecoverTrionIfLow(1.0f);

	UpdateCut();

	// タイトルへ戻る
	if (Input::GetIns().GetInfo(KEY_TYPE::End).down) {
		SceneManager::GetIns().ChangeSceneFade(SCENE_ID::Title);
	}
}

void FreeScene::CreateCamera(void)
{
	camera = new ShoulderCamera(&player->GetTrans().pos);
}

void FreeScene::UpdateCut(void)
{
	// 判定が終わった後で、切断依頼を実行する
	for (const CutRequest& request : CutRequestQueue::Drain()) {
		CuttableActor* fragment = request.target->Cut(request.plane, request.cutId, request.cutDir);
		if (fragment != nullptr) { AddFragment(fragment); }
	}

	// 消えた断片を片付ける
	std::vector<ActorBase*> removeList;
	for (ActorBase* actor : actors) {
		CuttableActor* cuttable = dynamic_cast<CuttableActor*>(actor);
		if (cuttable != nullptr && cuttable->IsVanished()) { removeList.push_back(actor); }
	}
	for (ActorBase* actor : removeList) { RemoveActor(actor); }
}