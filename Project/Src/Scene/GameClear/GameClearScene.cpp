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

namespace
{
	// 流す内容
	constexpr const char* CREDITS_PATH = "Data/GameClear/Credits.csv";

	// 流れる速さ(ピクセル/フレーム)と、決定キーを押している間の倍率
	constexpr float SCROLL_SPEED = 1.2f;
	constexpr float FAST_RATE = 5.0f;

	// 最後の文が、出てから決定キーで戻れるようになるまで / 消えるまで(フレーム)
	constexpr int END_WAIT = 60;
	constexpr int END_FADE = 60;

	// 色
	constexpr unsigned int TITLE_COLOR = 0xffffff;
	constexpr unsigned int ROLE_COLOR = 0x60b8ff;
	constexpr unsigned int NAME_COLOR = 0xffffff;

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

	LoadCredits();
}

void GameClearScene::LoadCredits(void)
{
	lines.clear();
	endText.clear();

	// 1行が「種類,文字」(空行と、#で始まる行は飛ばす)
	std::ifstream file(CREDITS_PATH);
	std::string row;
	int y = 0;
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

		Line line;
		if (kindText == "Title") { line.kind = KIND::Title; }
		else if (kindText == "Role") { line.kind = KIND::Role; }
		else if (kindText == "Name") { line.kind = KIND::Name; }
		else if (kindText == "Space") { line.kind = KIND::Space; }
		else if (kindText == "End") { endText = text; continue; }
		else { continue; }

		line.text = text;
		line.y = y;
		y += HeightOf(line.kind);
		lines.push_back(line);
	}

	totalHeight = y;
}

int GameClearScene::FontOf(KIND kind)
{
	switch (kind)
	{
	case KIND::Title:	return Font::GetIns().GetFont(FontKinds::Marumiya80);
	case KIND::Role:	return Font::GetIns().GetFont(FontKinds::Marumiya40);
	default:			return Font::GetIns().GetFont(FontKinds::Marumiya50);
	}
}

int GameClearScene::HeightOf(KIND kind)
{
	switch (kind)
	{
	case KIND::Title:	return 140;
	case KIND::Role:	return 60;
	case KIND::Space:	return 120;
	default:			return 70;
	}
}

void GameClearScene::SubPostUpdate(void)
{
	const bool enter = Input::GetIns().GetInfo(KEY_TYPE::Enter).now;
	const bool finished = scroll >= static_cast<float>(App::SCREEN_SIZE_Y + totalHeight);

	// 流し終わるまでは、決定キーで速く流す
	if (!finished) { scroll += SCROLL_SPEED * (enter ? FAST_RATE : 1.0f); }
	else { endFrame++; }

	// 最後の文が出てから、決定キーかEscでタイトルへ戻る(途中でもEscなら戻れる)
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
	DrawBox(0, 0, App::SCREEN_SIZE_X, App::SCREEN_SIZE_Y, 0x000000, TRUE);

	// 下から上へ流す(画面の下端から入って、上端から出ていく)
	const int top = App::SCREEN_SIZE_Y - static_cast<int>(scroll);
	for (const Line& line : lines)
	{
		const int y = top + line.y;
		if (y < -HeightOf(line.kind) || y > App::SCREEN_SIZE_Y) { continue; }
		if (line.kind == KIND::Space) { continue; }

		const unsigned int color = line.kind == KIND::Role ? ROLE_COLOR : (line.kind == KIND::Title ? TITLE_COLOR : NAME_COLOR);
		DrawCenterString(y, line.text, color, FontOf(line.kind));
	}

	// 流し終わったら、最後の文を中央に出す
	if (endFrame > 0 && !endText.empty())
	{
		const float rate = (std::min)(1.0f, static_cast<float>(endFrame) / END_FADE);
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, static_cast<int>(255 * rate));
		DrawCenterString(App::SCREEN_SIZE_Y / 2 - 40, endText, TITLE_COLOR, FontOf(KIND::Title));

		if (endFrame >= END_WAIT && (endFrame / 30) % 2 == 0)
		{
			DrawCenterString(App::SCREEN_SIZE_Y - 80, "Space / Bボタン でタイトルへ", NAME_COLOR, Font::GetIns().GetFont(FontKinds::Default20));
		}
		SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	}
}