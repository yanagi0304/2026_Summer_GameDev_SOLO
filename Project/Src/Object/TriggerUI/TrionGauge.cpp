#include "TrionGauge.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "../../pch.h"

#include "../../Application/Application.h"

namespace
{
	// 色(TriggerUIと合わせる)
	constexpr unsigned int CYAN = 0x4fe6ff;
	constexpr unsigned int CYAN_DIM = 0x2b7486;
	constexpr unsigned int PANEL = 0x07141b;
	constexpr unsigned int YELLOW = 0xffcf4a;
	constexpr unsigned int RED = 0xff4a5a;

	// 斜めの枠(平行四辺形)を描く
	void DrawSlant(float x, float y, float w, float h, float slant, unsigned int color, bool fill, float thick = 1.0f)
	{
		DrawQuadrangleAA(x + slant, y, x + w, y, x + w - slant, y + h, x, y + h, color, fill, thick);
	}

	// 2色の間の色
	unsigned int LerpColor(unsigned int a, unsigned int b, float t)
	{
		auto channel = [&](int shift) {
			const int from = (a >> shift) & 0xff;
			const int to = (b >> shift) & 0xff;
			return static_cast<unsigned int>(from + (to - from) * t) << shift;
		};
		return channel(16) | channel(8) | channel(0);
	}
}

TrionGauge::TrionGauge(std::function<float(void)> getRatio) :
	getRatio_(std::move(getRatio)),
	ratio_(1.0f),
	lag_(1.0f),
	lagHold_(0.0f),
	time_(0.0f),
	numberFont_(-1),
	labelFont_(-1),
	percentFont_(-1)
{
}

void TrionGauge::Load(void)
{
	// フォント(非同期読み込み中でも、すぐ使えるように作る)
	const int prevAsync = GetUseASyncLoadFlag();
	SetUseASyncLoadFlag(FALSE);
	numberFont_ = CreateFontToHandle("DelaSuko Gothic One", 26, -1, DX_FONTTYPE_ANTIALIASING_8X8);
	labelFont_ = CreateFontToHandle("DelaSuko Gothic One", 14, -1, DX_FONTTYPE_ANTIALIASING_8X8);
	percentFont_ = CreateFontToHandle("DelaSuko Gothic One", 14, -1, DX_FONTTYPE_ANTIALIASING_8X8);
	SetUseASyncLoadFlag(prevAsync);

	SetDrawType(ACTOR_DRAW_TYPE::Ui);
}

void TrionGauge::SubUpdate(void)
{
	ratio_ = getRatio_ ? std::clamp(getRatio_(), 0.0f, 1.0f) : 1.0f;

	// 増えたときは、すぐに合わせる
	if (ratio_ >= lag_) {
		lag_ = ratio_;
		lagHold_ = 0.0f;
	}
	// 減ったときは、少し待ってから追いかける
	else if (lagHold_ < LAG_HOLD) { lagHold_ += 1.0f; }
	else { lag_ = (std::max)(ratio_, lag_ - LAG_SPEED); }

	time_ += 1.0f / 60.0f;
}

unsigned int TrionGauge::GaugeColor(void) const
{
	// 多い = シアン、半分を切ると黄色、4分の1を切ると赤
	if (ratio_ >= CAUTION_RATIO) { return CYAN; }
	if (ratio_ >= DANGER_RATIO) {
		return LerpColor(YELLOW, CYAN, std::clamp((ratio_ - 0.35f) / (CAUTION_RATIO - 0.35f), 0.0f, 1.0f));
	}
	return LerpColor(RED, YELLOW, std::clamp((ratio_ - 0.1f) / (DANGER_RATIO - 0.1f), 0.0f, 1.0f));
}

void TrionGauge::SubDraw(void)
{
	const unsigned int color = GaugeColor();

	// 少ないときは点滅させる
	const bool danger = ratio_ < DANGER_RATIO;
	const float pulse = danger ? 0.5f + 0.5f * std::sin(time_ * 8.0f) : 0.0f;

	// 画面の下の真ん中に置く
	const float w = WIDTH;
	const float x = (Application::SCREEN_SIZE_X - w) / 2.0f;
	const float y = Application::SCREEN_SIZE_Y - HEIGHT;
	const float right = x + w;

	// 見出しの行は、TRION・横の線・数字・%を一列に並べる
#pragma region 見出しの行

	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);
	DrawStringToHandle(static_cast<int>(x), static_cast<int>(y) + 8, "TRION", color, labelFont_);

	char number[16];
	sprintf_s(number, "%d", static_cast<int>(std::ceil(ratio_ * 100.0f - 0.001f)));
	const int numberW = GetDrawStringWidthToHandle(number, static_cast<int>(std::strlen(number)), numberFont_);
	const int percentW = GetDrawStringWidthToHandle("%", 1, percentFont_);
	DrawStringToHandle(static_cast<int>(right) - percentW - numberW - 2, static_cast<int>(y) - 2, number, 0xffffff, numberFont_);
	DrawStringToHandle(static_cast<int>(right) - percentW, static_cast<int>(y) + 8, "%", color, percentFont_);

	const int labelW = GetDrawStringWidthToHandle("TRION", 5, labelFont_);
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 120);
	DrawLineAA(x + labelW + 10.0f, y + 17.0f, right - percentW - numberW - 12.0f, y + 17.0f, CYAN_DIM, 1.0f);

#pragma endregion

	const float barY = y + 34.0f;

#pragma region 地と枠

	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 190);
	DrawSlant(x, barY, w, BAR_H, SLANT, PANEL, true);
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 170);
	DrawSlant(x, barY, w, BAR_H, SLANT, danger ? LerpColor(CYAN_DIM, RED, pulse) : CYAN_DIM, false);

#pragma endregion

	// 左から割合の所まで塗る(右端も斜めにする)
	auto fill = [&](float rate, unsigned int fillColor) {
		if (rate <= 0.0f) { return; }
		const float end = x + (w - SLANT) * rate + SLANT;
		DrawQuadrangleAA(x + SLANT, barY, end, barY, end - SLANT, barY + BAR_H, x, barY + BAR_H, fillColor, TRUE);
	};

	// 減ったばかりの分、残り、の順に重ねる
#pragma region 残り

	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 170);
	fill(lag_, 0xffffff);

	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);
	fill(ratio_, color);

	if (ratio_ > 0.0f) {
		const float end = x + (w - SLANT) * ratio_ + SLANT;

		// 上の方を明るくして、つやを出す
		SetDrawBlendMode(DX_BLENDMODE_ADD, 90);
		DrawQuadrangleAA(x + SLANT, barY, end, barY, end - SLANT * 0.35f, barY + BAR_H * 0.35f, x + SLANT * 0.65f, barY + BAR_H * 0.35f, 0xffffff, TRUE);

		// 先端の光
		const float tipX = end - SLANT * 0.5f;
		SetDrawBlendMode(DX_BLENDMODE_ADD, 200);
		DrawLineAA(tipX + SLANT * 0.5f, barY - 3.0f, tipX - SLANT * 0.5f, barY + BAR_H + 3.0f, 0xffffff, 2.0f);
		SetDrawBlendMode(DX_BLENDMODE_ADD, 70);
		DrawCircleAA(tipX, barY + BAR_H / 2.0f, 12.0f, 24, color, TRUE);
	}

#pragma endregion

	// 25%ごとの目盛り
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 200);
	for (int i = 1; i < 4; i++) {
		const float tickX = x + (w - SLANT) * i / 4.0f + SLANT * 0.5f;
		DrawLineAA(tickX, barY + BAR_H + 3.0f, tickX, barY + BAR_H + 7.0f, CYAN_DIM, 1.0f);
	}

	// 外側の光(少ないときは点滅する)
	SetDrawBlendMode(DX_BLENDMODE_ADD, static_cast<int>(45.0f + 80.0f * pulse));
	DrawSlant(x - 2.0f, barY - 2.0f, w + 4.0f, BAR_H + 4.0f, SLANT, color, false, 3.0f);

	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void TrionGauge::SubRelease(void)
{
	if (numberFont_ >= 0) { DeleteFontToHandle(numberFont_); numberFont_ = -1; }
	if (labelFont_ >= 0) { DeleteFontToHandle(labelFont_); labelFont_ = -1; }
	if (percentFont_ >= 0) { DeleteFontToHandle(percentFont_); percentFont_ = -1; }
}