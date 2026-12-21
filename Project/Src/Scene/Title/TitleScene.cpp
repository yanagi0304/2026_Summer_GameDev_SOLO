#include "TitleScene.h"

#include "../../Object/Common/DataLoad/ParameterLoad.h"

#include "../../Application/Application.h"

#include "../../Manager/Input/InputManager.h"
#include "../../Manager/Sound/SoundManager.h"
#include "../../Manager/Font/FontManager.h"

#include "../SceneManager.h"

#include "../../Object/Common/AnimationController/CharacterAnimeTypeDefine.h"

namespace
{
	// パラメーターのフォルダとファイル名
	constexpr const char* PARAMETER_PATH = "Data/Parameter/Title/";
	constexpr const char* PARAMETER_FILE = "Init";

	// ランダム再生するアニメーション
	constexpr int RANDOM_ANIMES[] = {
		CHARACTER_ANIME::IDLE,
		CHARACTER_ANIME::WALK,
		CHARACTER_ANIME::RUN,
		CHARACTER_ANIME::JUMPING,
		CHARACTER_ANIME::NinjaRun,
	};

	void PlayRandamAnim(AnimationController& anime)
	{
		const int count = static_cast<int>(std::size(RANDOM_ANIMES));
		int next = 0;
		next = RANDOM_ANIMES[GetRand(count - 1)];
		anime.Play(next);
	}
}

TitleScene::TitleScene() : SceneBase(),
	background{},
	titleLogo{},
	anime(nullptr)
{
}

void TitleScene::SubPostLoad(void)
{
	// 音声のシーン切り替え
	Snd::GetIns().ChangeScene("Title");

	// パラメーター(Data/Parameter/Title/Init.csv)
	const ParameterLoad parameter(PARAMETER_PATH);

#pragma region 画像の設定

	// 背景
	background.Load("Data/Image/Title/TitleBackImage.png");
	background.size = { App::SCREEN_SIZE_X,App::SCREEN_SIZE_Y };

	// タイトルロゴ
	titleLogo.Load("Data/Image/Title/TitleLogo.png");
	titleLogo.pos = parameter.GetParameterToVector2I(PARAMETER_FILE, "LogoPos");
	titleLogo.scale = parameter.GetParameter(PARAMETER_FILE, "LogoScale");

	// スタートボタン
	GameStart.Load("Data/Image/Title/Gamestart_normal.png");
	GameStart.LoadSelected("Data/Image/Title/Gamestart_selected.png");
	GameStart.pos = parameter.GetParameterToVector2I(PARAMETER_FILE, "GameStartPos");
	GameStart.scale = parameter.GetParameter(PARAMETER_FILE, "GameStartScale");

	// チュートリアルボタン(位置と大きさは、パラメーターが無ければ上下のボタンに合わせる)
	Tutorial.Load("Data/Image/Title/Tutorial_normal.png");
	Tutorial.LoadSelected("Data/Image/Title/Tutorial_selected.png");
	if (parameter.IsParameterExist(PARAMETER_FILE, "TutorialPos")) {
		Tutorial.pos = parameter.GetParameterToVector2I(PARAMETER_FILE, "TutorialPos");
	}
	else {
		const Vector2I quitPos = parameter.GetParameterToVector2I(PARAMETER_FILE, "QuitPos");
		Tutorial.pos = Vector2I((GameStart.pos.x + quitPos.x) / 2, (GameStart.pos.y + quitPos.y) / 2);
	}
	Tutorial.scale = parameter.IsParameterExist(PARAMETER_FILE, "TutorialScale")
		? parameter.GetParameter(PARAMETER_FILE, "TutorialScale") : GameStart.scale;

	// 終了ボタン
	Quit.Load("Data/Image/Title/Quit_normal.png");
	Quit.LoadSelected("Data/Image/Title/Quit_selected.png");
	Quit.pos = parameter.GetParameterToVector2I(PARAMETER_FILE, "QuitPos");
	Quit.scale = parameter.GetParameter(PARAMETER_FILE, "QuitScale");

	// トリガー変更ボタン
	TriggerSet.Load("Data/Image/Title/TriggerSet_normal.png");
	TriggerSet.LoadSelected("Data/Image/Title/TriggerSet_selected.png");
	TriggerSet.scale = parameter.IsParameterExist(PARAMETER_FILE, "TriggerSetScale")
		? parameter.GetParameter(PARAMETER_FILE, "TriggerSetScale") : GameStart.scale;
	if (parameter.IsParameterExist(PARAMETER_FILE, "TriggerSetPos")) {
		TriggerSet.pos = parameter.GetParameterToVector2I(PARAMETER_FILE, "TriggerSetPos");
	}
	else {
		// パラメーターが無ければ、ゲームスタートの下に入れて、残りのボタンを1つずつ下げる
		const Vector2I start = GameStart.pos;
		const int stepX = (Quit.pos.x - start.x) / 2;
		const int stepY = (Quit.pos.y - start.y) / 2;
		TriggerSet.pos = Vector2I(start.x + stepX, start.y + stepY);
		Tutorial.pos = Vector2I(start.x + stepX * 2, start.y + stepY * 2);
		Quit.pos = Vector2I(start.x + stepX * 3, start.y + stepY * 3);
	}

#pragma endregion

#pragma region モデルの設定

	trans.LoadModel("Character/WoChamolenium/WoChamolenium");
	trans.pos = parameter.GetParameterToVector3(PARAMETER_FILE, "ModelPos");
	trans.scale = parameter.GetParameterToVector3(PARAMETER_FILE, "ModelScale");
	animeSpeed = parameter.GetParameter(PARAMETER_FILE, "AnimeSpeed");
	rotatePower = parameter.GetParameter(PARAMETER_FILE, "RotatePower");

#pragma endregion

#pragma region カメラの設定

	cameraPos = parameter.GetParameterToVector3(PARAMETER_FILE, "CameraPos");
	cameraTarget = parameter.GetParameterToVector3(PARAMETER_FILE, "CameraTarget");
	cameraNear = parameter.GetParameter(PARAMETER_FILE, "CameraNear");
	cameraFar = parameter.GetParameter(PARAMETER_FILE, "CameraFar");

#pragma endregion

	// 背景の窓に映す街(モデルを読み始めるだけ。壊すのは読み込みが終わった後)
	ruinCity.Load();
}

void TitleScene::SubPostInit(void)
{
	// シェーダーの初期化
	hologramShader.Init();
	logoShader.Init();

	// 街のビルを壊して、煙や火を出し始める
	ruinCity.Init();

	// 待機アニメーションをループ再生
	anime = new AnimationController(trans.model);
	anime->AddInFbx(CHARACTER_ANIME::IDLE, animeSpeed, true, CHARACTER_ANIME::IDLE);
	anime->AddInFbx(CHARACTER_ANIME::WALK, animeSpeed, true, CHARACTER_ANIME::WALK);
	anime->AddInFbx(CHARACTER_ANIME::RUN, animeSpeed, true, CHARACTER_ANIME::RUN);
	anime->AddInFbx(CHARACTER_ANIME::NinjaRun, animeSpeed, true, CHARACTER_ANIME::NinjaRun);
	anime->AddInFbx(CHARACTER_ANIME::JUMPING, animeSpeed, true, CHARACTER_ANIME::JUMPING);
	PlayRandamAnim(*anime);
}

void TitleScene::SubPostUpdate(void)
{
	// ゲーム終了処理
	if (Input::GetIns().GetInfo(KEY_TYPE::End).down) {
		App::GetIns().GameEnd();
	}

	// ボタンの選択(端まで行ったら反対側へ回る)
	const int selectMax = static_cast<int>(SELECT::Max);
	int move = 0;
	if (Input::GetIns().GetInfo(KEY_TYPE::Up).down) { move--; }
	if (Input::GetIns().GetInfo(KEY_TYPE::Down).down) { move++; }
	select = static_cast<SELECT>((static_cast<int>(select) + move + selectMax) % selectMax);

	// 決定
	if (Input::GetIns().GetInfo(KEY_TYPE::Enter).down) {
		if (select == SELECT::GameStart) { SceneManager::GetIns().ChangeSceneFade(SCENE_ID::Game); }
		else if (select == SELECT::TriggerSet) { SceneManager::GetIns().ChangeSceneFade(SCENE_ID::TriggerSet); }
		else if (select == SELECT::Tutorial) { SceneManager::GetIns().ChangeSceneFade(SCENE_ID::Tutorial); }
		else { App::GetIns().GameEnd(); }
	}

	//if (Input::GetIns().GetInfo(Input::KEY_TYPE::PlayerMoveFront).now) { titleLogo.pos.y -= MOVE_POWER; }
	//if (Input::GetIns().GetInfo(Input::KEY_TYPE::PlayerMoveBack).now) { titleLogo.pos.y += MOVE_POWER; }
	if (Input::GetIns().GetInfo(KEY_TYPE::PlayerMoveLeft).now) { trans.AddAngleYDeg(rotatePower); }
	if (Input::GetIns().GetInfo(KEY_TYPE::PlayerMoveRight).now) { trans.AddAngleYDeg(-rotatePower); }


	// アニメーションの更新
	anime->Update();

	// シェーダーの更新
	hologramShader.Update();
	logoShader.Update();

	// 街の煙や火を動かす
	ruinCity.Update();

}

void TitleScene::SubUiDraw(void)
{

	// 背景の窓に映る街(背景画像の透けている所からだけ見える)
	ruinCity.Draw();

	// 背景画像の描画
	background.Draw();
	// タイトルロゴの描画(ノイズをかける)
	logoShader.DrawRota(titleLogo.pos.x, titleLogo.pos.y, titleLogo.scale, titleLogo.rotate, titleLogo.handle);
	// 選択ボタンの描画
	GameStart.DrawRota(select == SELECT::GameStart);
	TriggerSet.DrawRota(select == SELECT::TriggerSet);
	Tutorial.DrawRota(select == SELECT::Tutorial);
	Quit.DrawRota(select == SELECT::Quit);

	SetCameraNearFar(cameraNear, cameraFar);
	SetCameraPositionAndTarget_UpVecY(cameraPos.ToVECTOR(), cameraTarget.ToVECTOR());

	// モデルをホログラムで描画
	hologramShader.DrawModel(trans);

	//DrawStringToHandle(0, 0, "タイトル", 0xffffff, Font::GetIns().GetFont(FontKinds::Marumiya40));


}

void TitleScene::SubPostRelease(void)
{
	// 画像の解放
	background.Release();
	titleLogo.Release();
	GameStart.Release();
	TriggerSet.Release();
	Tutorial.Release();
	Quit.Release();

	// アニメーションの解放(モデルより先に行う)
	if (anime != nullptr) {
		anime->Release();
		delete anime;
		anime = nullptr;
	}

	// モデルの解放
	trans.Release();

	// シェーダーの解放
	hologramShader.Release();
	logoShader.Release();

	// 街の解放
	ruinCity.Release();
}
