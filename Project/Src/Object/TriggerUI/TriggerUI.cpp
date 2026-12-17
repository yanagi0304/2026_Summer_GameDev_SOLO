#include "TriggerUI.h"

#include <cstring>

#include "../../pch.h"

#include "../../Application/Application.h"

namespace
{
	// 色
	constexpr unsigned int CYAN = 0x4fe6ff;			// 選んでいる枠・見出し
	constexpr unsigned int CYAN_DIM = 0x2b7486;		// 選んでいない枠の線
	constexpr unsigned int PANEL = 0x07141b;		// 枠の中
	constexpr unsigned int PANEL_SELECT = 0x0f4656;	// 選んでいる枠の中
	constexpr unsigned int TEXT_DIM = 0x86aab5;		// 選んでいないトリガー名
	constexpr unsigned int TEXT_EMPTY = 0x3c5862;	// 空いている枠

	// 斜めの枠(平行四辺形)を描く
	void DrawSlant(float x, float y, float w, float h, float slant, unsigned int color, bool fill, float thick = 1.0f)
	{
		DrawQuadrangleAA(x + slant, y, x + w, y, x + w - slant, y + h, x, y + h, color, fill, thick);
	}
}

TriggerUI::TriggerUI(const int& mainCurrentIndex_, const int& subCurrentIndex_) :

	mainCurrentIndex_(mainCurrentIndex_),
	subCurrentIndex_(subCurrentIndex_),

	nameFont_(-1),
	labelFont_(-1)
{
}

void TriggerUI::Load()
{
	//共通のアイコンは使いまわす
	int optionIcon = LoadGraph("Data/Image/TriggerUI/Option.png");

	//武器アイコンの読み込み
	icon.emplace(TriggerType::KOGETSU, LoadGraph("Data/Image/TriggerUI/Kogetsu.png"));
	icon.emplace(TriggerType::GRASS_HOPPER, optionIcon);
	icon.emplace(TriggerType::SHIELD, LoadGraph("Data/Image/TriggerUI/Shield.png"));
	icon.emplace(TriggerType::ASTEROID, LoadGraph("Data/Image/TriggerUI/Asteroid.png"));
	icon.emplace(TriggerType::HOUND, LoadGraph("Data/Image/TriggerUI/Hound.png"));
	icon.emplace(TriggerType::SENKU, optionIcon);

	// フォント(非同期読み込み中でも、すぐ使えるように作る)
	// トリガー名は小さくてもつぶれないWindows標準のフォント、見出しは同梱のフォント
	const int prevAsync = GetUseASyncLoadFlag();
	SetUseASyncLoadFlag(FALSE);
	nameFont_ = CreateFontToHandle("Meiryo UI", 19, 7, DX_FONTTYPE_ANTIALIASING_8X8);
	labelFont_ = CreateFontToHandle("DelaSuko Gothic One", 14, -1, DX_FONTTYPE_ANTIALIASING_8X8);
	SetUseASyncLoadFlag(prevAsync);

	// このアクターは「UI」として描画する
	SetDrawType(ACTOR_DRAW_TYPE::Ui);
}

void TriggerUI::SubUpdate()
{
	UpdateColumn(mainColumn_, mainCurrentIndex_);
	UpdateColumn(subColumn_, subCurrentIndex_);
}

void TriggerUI::UpdateColumn(Column& column, int index)
{
	// 最初は、いきなり今の位置に置く
	if (column.prevIndex < 0) { column.cursor = static_cast<float>(index); }
	else if (column.prevIndex != index) { column.flash = 1.0f; }
	column.prevIndex = index;

	column.cursor += (static_cast<float>(index) - column.cursor) * CURSOR_FOLLOW;
	column.flash *= FLASH_FADE;
}

void TriggerUI::SubDraw()
{
	// 2列を画面の左下にそろえる
	const float top = Application::SCREEN_SIZE_Y - MARGIN - (HEADER_H + ROW_NUM * SLOT_H + (ROW_NUM - 1) * SLOT_GAP);

	// 左手がサブ、右手がメイン
	DrawColumn(MARGIN, top, "SUB", "Q", subTrig_, subCurrentIndex_, subColumn_);
	DrawColumn(MARGIN + SLOT_W + COLUMN_GAP, top, "MAIN", "E", mainTrig_, mainCurrentIndex_, mainColumn_);

	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void TriggerUI::DrawColumn(float x, float top, const char* label, const char* key,
	const std::vector<TriggerType>& triggers, int index, const Column& column) const
{
// 見出しは切り替えキー・名前・線
#pragma region 見出し

	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 230);
	DrawBoxAA(x, top + 4.0f, x + 22.0f, top + 26.0f, CYAN, FALSE, 1.5f);

	const int keyW = GetDrawStringWidthToHandle(key, static_cast<int>(std::strlen(key)), labelFont_);
	DrawStringToHandle(static_cast<int>(x + 11.0f) - keyW / 2, static_cast<int>(top) + 7, key, CYAN, labelFont_);

	DrawStringToHandle(static_cast<int>(x + 30.0f), static_cast<int>(top) + 5, label, 0xffffff, labelFont_);

	const int labelW = GetDrawStringWidthToHandle(label, static_cast<int>(std::strlen(label)), labelFont_);
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 140);
	DrawLineAA(x + 38.0f + labelW, top + 15.0f, x + SLOT_W, top + 15.0f, CYAN_DIM, 1.0f);

#pragma endregion

	const float rowsTop = top + HEADER_H;

#pragma region 枠

	for (int i = 0; i < ROW_NUM; i++) {
		const float y = rowsTop + i * (SLOT_H + SLOT_GAP);

		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 170);
		DrawSlant(x, y, SLOT_W, SLOT_H, SLANT, PANEL, true);

		// 空いている枠は、線も薄くする
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, (i < static_cast<int>(triggers.size())) ? 150 : 70);
		DrawSlant(x, y, SLOT_W, SLOT_H, SLANT, CYAN_DIM, false);
	}

#pragma endregion

// 選んでいる枠は滑って動き、切り替えた直後は強く光る
#pragma region 選んでいる枠

	if (!triggers.empty()) {
		const float y = rowsTop + column.cursor * (SLOT_H + SLOT_GAP);

		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 200);
		DrawSlant(x, y, SLOT_W, SLOT_H, SLANT, PANEL_SELECT, true);

		SetDrawBlendMode(DX_BLENDMODE_ADD, static_cast<int>(50.0f + 150.0f * column.flash));
		DrawSlant(x - 3.0f, y - 3.0f, SLOT_W + 6.0f, SLOT_H + 6.0f, SLANT, CYAN, false, 3.0f);

		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);
		DrawSlant(x, y, SLOT_W, SLOT_H, SLANT, CYAN, false, 1.5f);

		// 左端の印
		DrawSlant(x + 1.0f, y + 1.0f, SLANT + 5.0f, SLOT_H - 2.0f, SLANT, CYAN, true);
	}

#pragma endregion

#pragma region アイコンとトリガー名

	const int nameH = GetFontSizeToHandle(nameFont_);

	for (int i = 0; i < ROW_NUM; i++) {
		const float y = rowsTop + i * (SLOT_H + SLOT_GAP);

		if (i >= static_cast<int>(triggers.size())) {
			SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);
			DrawStringToHandle(static_cast<int>(x + 54.0f), static_cast<int>(y + SLOT_H / 2.0f) - 9, "---", TEXT_EMPTY, labelFont_);
			continue;
		}

		const bool selected = (i == index);

		// アイコンは黒い地が消えるよう、加算で描く
		const auto it = icon.find(triggers[i]);
		if (it != icon.end() && it->second != -1) {
			SetDrawBlendMode(DX_BLENDMODE_ADD, selected ? 255 : 120);
			DrawRotaGraphF(x + 38.0f, y + SLOT_H / 2.0f, 0.8, 0.0, it->second, TRUE);
		}

		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);
		DrawStringToHandle(static_cast<int>(x + 64.0f), static_cast<int>(y + (SLOT_H - nameH) / 2.0f) - 1,
			TriggerToName(triggers[i]), selected ? 0xffffff : TEXT_DIM, nameFont_);
	}

#pragma endregion
}

void TriggerUI::SubRelease()
{
	// 同じハンドルを二重に解放しないよう、重複を除いて解放する
	std::set<int> released;
	for (auto& pair : icon) {
		if (released.insert(pair.second).second) {
			DeleteGraph(pair.second);
		}
	}
	icon.clear();

	if (nameFont_ >= 0) { DeleteFontToHandle(nameFont_); nameFont_ = -1; }
	if (labelFont_ >= 0) { DeleteFontToHandle(labelFont_); labelFont_ = -1; }
}

const char* TriggerUI::TriggerToName(TriggerType trigger)
{
	switch (trigger)
	{
	case TriggerType::ASTEROID:		return "アステロイド";
	case TriggerType::KOGETSU:		return "弧月";
	case TriggerType::GRASS_HOPPER:	return "グラスホッパー";
	case TriggerType::HOUND:		return "ハウンド";
	case TriggerType::VIPER:		return "バイパー";
	case TriggerType::SHIELD:		return "シールド";
	case TriggerType::SENKU:		return "旋空";
	default:						return "---";
	}
}

const char* TriggerUI::TriggerToString(TriggerType trigger)
{
	switch (trigger)
	{
	case TriggerType::ASTEROID:
		return "Asteroid";

	case TriggerType::KOGETSU:
		return "Kogetsu";

	case TriggerType::GRASS_HOPPER:
		return "GrassHopper";

	case TriggerType::HOUND:
		return "Hound";

	case TriggerType::VIPER:
		return "Viper";

	case TriggerType::SHIELD:
		return "Shield";

	case TriggerType::SENKU:
		return "Senku";

	default:
		return "None";
	}
}