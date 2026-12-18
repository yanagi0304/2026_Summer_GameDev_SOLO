#include "GameClearScene.h"

#include <algorithm>
#include <cstring>
#include <fstream>

#include "../../Utility/Utility.h"

#include "../../Application/Application.h"

#include "../../Manager/Input/InputManager.h"
#include "../../Manager/Sound/SoundManager.h"
#include "../../Manager/Font/FontManager.h"

#include "../SceneManager.h"

#include "../../Object/KeyGuide/KeyGuide.h"

namespace
{
	// 流す内容
	constexpr const char* CREDITS_PATH = "Data/GameClear/Credits.csv";

	// 最後の文が、出てから決定キーで戻れるようになるまで / 消えるまで(フレーム)
	constexpr int END_WAIT = 60;
	constexpr int END_FADE = 60;

	// BGM(1曲目はループしないで流し、終わったら2曲目をループで流す)
	constexpr const char* BGM_FIRST = "CREDIT_BGM_1";
	constexpr const char* BGM_SECOND = "CREDIT_BGM_2";

	// 色
	constexpr unsigned int TEXT_COLOR = 0xffffff;

	// 割った数を出す位置
	constexpr int COUNT_X = 30;
	constexpr int COUNT_Y = 24;

	// 横の中央に文字を描く
	void DrawCenterString(int y, const std::string& text, unsigned int color, int font)
	{
		const int width = GetDrawStringWidthToHandle(text.c_str(), static_cast<int>(text.size()), font);
		DrawStringToHandle(App::SCREEN_SIZE_X_HALF - width / 2, y, text.c_str(), color, font);
	}
}

GameClearScene::GameClearScene() : SceneBase()
{
}

void GameClearScene::SubPostLoad(void)
{
	// 音声のシーン切り替え
	Snd::GetIns().ChangeScene("GameClear");

	// モデルの読み込みなど(非同期で読まれる)
	stage.Load(LoadCredits());
}

void GameClearScene::SubPostInit(void)
{
	// 文字テクスチャ・ブロック・キャラの準備(読み込みが終わってから行う)
	stage.Init();

	// 背景のビルは、床の上に立たせる
	background.Init(App::SCREEN_SIZE_Y * stage.GetFloorScreenRate());

	// BGM(1曲目)
	Snd::GetIns().Play(BGM_FIRST);
	isSecondBgm = false;
}

std::vector<StaffRollStage::Line> GameClearScene::LoadCredits(void)
{
	using KIND = StaffRollStage::KIND;

	std::vector<StaffRollStage::Line> lines;
	endText.clear();

	// 1行が「種類,文字」(空行と、#で始まる行は飛ばす)
	std::ifstream file(CREDITS_PATH);
	std::string row;
	while (std::getline(file, row))
	{
		if (!row.empty() && row.back() == '\r') { row.pop_back(); }
		if (row.empty() || row.front() == '#') { continue; }

		const size_t comma = row.find(',');
		const std::string kindText = row.substr(0, comma);
		std::string text = (comma == std::string::npos) ? "" : row.substr(comma + 1);

		// Excelで保存すると付く、後ろの余分なカンマと、囲みの""を取る
		while (!text.empty() && text.back() == ',') { text.pop_back(); }
		if (text.size() >= 2 && text.front() == '"' && text.back() == '"') { text = text.substr(1, text.size() - 2); }

		StaffRollStage::Line line;
		if (kindText == "Title") { line.kind = KIND::Title; }
		else if (kindText == "Role") { line.kind = KIND::Role; }
		else if (kindText == "Name") { line.kind = KIND::Name; }
		else if (kindText == "Space") { line.kind = KIND::Space; }
		else if (kindText == "End") { endText = text; continue; }
		else { continue; }

		line.text = text;
		lines.push_back(line);
	}

	return lines;
}

void GameClearScene::SubPostUpdate(void)
{
	stage.Update();

	// 流れの進み具合に合わせて、夜を明けさせる
	background.Update(stage.GetProgress());

	// 1曲目が終わったら、2曲目につなぐ
	if (!isSecondBgm && !Snd::GetIns().IsPlaying(BGM_FIRST))
	{
		isSecondBgm = true;
		Snd::GetIns().Play(BGM_SECOND);
	}

	const bool finished = stage.IsFinished();
	if (finished) { endFrame++; }

	// 最後の文が出てから決定キーで、Escなら途中でもタイトルへ戻る
	// (決定キーはジャンプと同じボタンなので、流れている間は使わない)
	const bool back = Input::GetIns().GetInfo(KEY_TYPE::End).down
		|| (finished && endFrame >= END_WAIT && Input::GetIns().GetInfo(KEY_TYPE::Enter).down);
	if (back && !isLeaving)
	{
		isLeaving = true;
		SceneManager::GetIns().ChangeSceneFade(SCENE_ID::Title);
	}
}

void GameClearScene::SubUiDraw(void)
{
	// 背景(夜明けの街)
	background.Draw();

	// ブロックとキャラ(3D)
	stage.Draw();

	// 割った数
	const std::string count = "BREAK " + std::to_string(stage.GetBrokenCount()) + " / " + std::to_string(stage.GetBlockCount());
	DrawStringToHandle(COUNT_X, COUNT_Y, count.c_str(), TEXT_COLOR, Font::GetIns().GetFont(FontKinds::Marumiya40));

	// 流し終わったら、最後の文を中央に出す
	if (endFrame > 0 && !endText.empty())
	{
		const float rate = (std::min)(1.0f, static_cast<float>(endFrame) / END_FADE);
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, static_cast<int>(255 * rate));
		DrawCenterString(App::SCREEN_SIZE_Y / 2 - 40, endText, TEXT_COLOR, Font::GetIns().GetFont(FontKinds::Marumiya80));

		if (endFrame >= END_WAIT && (endFrame / 30) % 2 == 0)
		{
			KeyGuide::DrawGuideCenter(static_cast<float>(App::SCREEN_SIZE_X_HALF), App::SCREEN_SIZE_Y - 86.0f, "{Enter} でタイトルへ", TEXT_COLOR, Font::GetIns().GetFont(FontKinds::Default20), static_cast<int>(255 * rate));
		}
		SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	}
}

void GameClearScene::SubPostRelease(void)
{
	stage.Release();
	background.Release();
}
