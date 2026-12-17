#include "MessageWindow.h"

#include <algorithm>

#include "../../pch.h"

#include "../../Application/Application.h"

#include "../../Manager/Input/InputManager.h"
#include "../../Manager/Font/FontManager.h"

#include "../KeyGuide/KeyGuide.h"

namespace
{
	// ウィンドウの範囲
	constexpr int WINDOW_LEFT = 40;
	constexpr int WINDOW_RIGHT = App::SCREEN_SIZE_X - 40;
	constexpr int WINDOW_TOP = 570;
	constexpr int WINDOW_BOTTOM = App::SCREEN_SIZE_Y - 20;

	// 顔の画像の位置(下端はウィンドウに合わせる)と高さ(ウィンドウに収まる大きさ)
	constexpr int FACE_LEFT = 60;
	constexpr int FACE_HEIGHT = 200;

	// 文字の位置
	constexpr int TEXT_LEFT = 290;
	constexpr int TEXT_RIGHT = WINDOW_RIGHT - 40;
	constexpr int NAME_TOP = WINDOW_TOP + 12;
	constexpr int TEXT_TOP = WINDOW_TOP + 66;
	constexpr int ROW_HEIGHT = 48;

	// 1文字出すのにかけるフレーム
	constexpr int CHAR_FRAME = 2;

	// セリフの中の改行
	const std::string NEW_LINE = "<br>";

	// posから始まる1文字のバイト数(Shift-JIS)
	std::size_t CharBytes(const std::string& text, std::size_t pos)
	{
		const unsigned char c = static_cast<unsigned char>(text[pos]);
		const bool isDouble = (c >= 0x81 && c <= 0x9f) || (c >= 0xe0 && c <= 0xfc);
		return (isDouble && pos + 1 < text.size()) ? 2 : 1;
	}

	int TextFont(void) { return Font::GetIns().GetFont(FontKinds::Marumiya40); }

	int TextWidth(const std::string& text)
	{
		return GetDrawStringWidthToHandle(text.c_str(), static_cast<int>(text.size()), TextFont());
	}
}

MessageWindow::MessageWindow(void) :
	name(),
	faceHandle(-1),
	lines(),
	lineIndex(0),
	rows(),
	totalBytes(0),
	shownBytes(0),
	frame(0)
{
	SetDrawType(ACTOR_DRAW_TYPE::Ui);
}

void MessageWindow::SetFace(const std::string& path)
{
	if (faceHandle != -1) { DeleteGraph(faceHandle); }
	faceHandle = LoadGraph(path.c_str());
}

void MessageWindow::Open(const std::vector<std::string>& newLines)
{
	lines = newLines;
	lineIndex = 0;
	SetupLine();
}

void MessageWindow::SetupLine(void)
{
	rows.clear();
	totalBytes = 0;
	shownBytes = 0;
	frame = 0;

	if (!IsOpen()) { return; }

	const std::string& line = lines[lineIndex];

	rows.emplace_back();
	for (std::size_t pos = 0; pos < line.size();) {
		// 改行
		if (line.compare(pos, NEW_LINE.size(), NEW_LINE) == 0) {
			rows.emplace_back();
			pos += NEW_LINE.size();
			continue;
		}

		// 1文字足すとはみ出すなら、次の行へ
		const std::string letter = line.substr(pos, CharBytes(line, pos));
		if (!rows.back().empty() && TextWidth(rows.back() + letter) > TEXT_RIGHT - TEXT_LEFT) { rows.emplace_back(); }

		rows.back() += letter;
		totalBytes += letter.size();
		pos += letter.size();
	}
}

void MessageWindow::SubUpdate(void)
{
	if (!IsOpen()) { return; }

	frame++;

	// 1文字ずつ出す
	if (!IsAllShown() && frame % CHAR_FRAME == 0) {
		std::size_t start = 0;
		for (const std::string& row : rows) {
			if (shownBytes < start + row.size()) {
				shownBytes += CharBytes(row, shownBytes - start);
				break;
			}
			start += row.size();
		}
	}

	if (Input::GetIns().GetInfo(KEY_TYPE::Enter).down) {
		// 途中なら全部出す。出し終わっていたら次のセリフへ
		if (!IsAllShown()) { shownBytes = totalBytes; }
		else {
			lineIndex++;
			SetupLine();
		}
	}
}

void MessageWindow::SubDraw(void)
{
	if (!IsOpen()) { return; }

	// 枠
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 225);
	DrawBox(WINDOW_LEFT, WINDOW_TOP, WINDOW_RIGHT, WINDOW_BOTTOM, 0x10141c, TRUE);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	DrawBox(WINDOW_LEFT, WINDOW_TOP, WINDOW_RIGHT, WINDOW_BOTTOM, 0x0084ff, FALSE);

	// 顔
	int faceW = 0;
	int faceH = 0;
	if (faceHandle != -1 && GetGraphSize(faceHandle, &faceW, &faceH) == 0 && faceH > 0) {
		const int drawMode = GetDrawMode();
		SetDrawMode(DX_DRAWMODE_BILINEAR);
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);
		DrawExtendGraph(FACE_LEFT, WINDOW_BOTTOM - FACE_HEIGHT, FACE_LEFT + FACE_HEIGHT * faceW / faceH, WINDOW_BOTTOM, faceHandle, TRUE);
		SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
		SetDrawMode(drawMode);
	}

	// 名前
	const int font = TextFont();
	DrawStringToHandle(TEXT_LEFT, NAME_TOP, name.c_str(), 0x60b8ff, font);

	// セリフ(表示した文字数まで)
	std::size_t rest = shownBytes;
	int y = TEXT_TOP;
	for (const std::string& row : rows) {
		const std::size_t length = (std::min)(rest, row.size());
		DrawStringToHandle(TEXT_LEFT, y, row.substr(0, length).c_str(), 0xffffff, font);
		rest -= length;
		y += ROW_HEIGHT;
	}

	// 送りの案内(点滅)
	if (IsAllShown() && (frame / 30) % 2 == 0) {
		const int guideFont = Font::GetIns().GetFont(FontKinds::Default20);
		const std::string guide = "{Enter} ▼";
		KeyGuide::DrawGuide(WINDOW_RIGHT - 30.0f - KeyGuide::GuideWidth(guide, guideFont), NAME_TOP + 6.0f, guide, 0xffffff, guideFont);
	}
}

void MessageWindow::SubRelease(void)
{
	if (faceHandle != -1) {
		DeleteGraph(faceHandle);
		faceHandle = -1;
	}
}