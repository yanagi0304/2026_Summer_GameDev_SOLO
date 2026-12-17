#include "LetterAtlas.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "../../pch.h"

namespace
{
	// 文字の色と縁の色
	constexpr unsigned int TEXT_COLOR = 0xffffff;
	constexpr unsigned int EDGE_COLOR = 0x0b2a24;

	// 下地をプログラムで描く時の、枠の色・地の色・枠の太さ(区画の一辺に対する割合)
	constexpr unsigned int BASE_FRAME_COLOR = 0x3fd1a5;
	constexpr unsigned int BASE_FILL_COLOR = 0x14453b;
	constexpr float BASE_FRAME_RATE = 0.07f;
}

void LetterAtlas::Build(const std::vector<std::string>& lines, int font, int baseImage, int cellSize)
{
	this->font = font;
	this->baseImage = baseImage;
	this->cellSize = cellSize;

	chars.clear();
	indexMap.clear();

	// 重複と空白を除いて、使う文字を集める
	for (const std::string& line : lines) {
		for (const std::string& ch : SplitChars(line)) {
			if (IsSpace(ch)) { continue; }
			if (indexMap.count(ch) != 0) { continue; }

			indexMap[ch] = (int)chars.size();
			chars.push_back(ch);
		}
	}

	// 正方形に近い並びにする
	int count = (int)chars.size();
	columns = (std::max)(1, (int)std::ceil(std::sqrt((double)count)));

	// 一辺を2の累乗に切り上げる(UVの計算とテクスチャの大きさをずらさないため)
	const int need = columns * cellSize;
	texSize = 1;
	while (texSize < need) { texSize *= 2; }

	// シーンの読み込みは非同期なので、画面を作って描き込む所だけ同期にする
	const int prevAsync = GetUseASyncLoadFlag();
	SetUseASyncLoadFlag(FALSE);

	// ブロックは不透明なので、透明度を持たない画面にする
	// (透明度付きの画面に文字を描くと、縁の透明度が崩れることがあるため)
	screen = MakeScreen(texSize, texSize, FALSE);

	SetUseASyncLoadFlag(prevAsync);

	if (screen < 0) { throw std::runtime_error("LetterAtlasの画面生成に失敗しました"); }

	DrawCells();
}

void LetterAtlas::Redraw(void)
{
	if (screen < 0) { return; }
	DrawCells();
}

void LetterAtlas::Release(void)
{
	if (screen >= 0) {
		DeleteGraph(screen);
		screen = -1;
	}
	chars.clear();
	indexMap.clear();
}

TexRect LetterAtlas::GetCell(const std::string& ch) const
{
	auto it = indexMap.find(ch);

	// 文字はすべて Build で登録しているので、見つからないのは呼び出し側の間違い
	if (it == indexMap.end()) { throw std::out_of_range("LetterAtlasに登録されていない文字です"); }

	const int i = it->second;
	return { (i % columns) * cellSize, (i / columns) * cellSize, cellSize, cellSize };
}

UVRect LetterAtlas::ToUV(const TexRect& rect) const
{
	// 0.5ピクセル内側を指す(隣の区画の色がにじまないように)
	const float s = (float)texSize;
	return {
		(rect.x + 0.5f) / s,
		(rect.y + 0.5f) / s,
		(rect.x + rect.w - 0.5f) / s,
		(rect.y + rect.h - 0.5f) / s,
	};
}

std::vector<std::string> LetterAtlas::SplitChars(const std::string& line)
{
	std::vector<std::string> out;
	for (size_t i = 0; i < line.size();)
	{
		unsigned char c = (unsigned char)line[i];
		bool twoByte = (c >= 0x81 && c <= 0x9F) || (c >= 0xE0 && c <= 0xFC);

		size_t len = twoByte ? 2 : 1;
		out.push_back(line.substr(i, len));
		i += len;
	}
	return out;
}

void LetterAtlas::DrawCells(void)
{
	// 描き込む前の描き込み先を覚えておき、最後に戻す
	const int prevScreen = GetDrawScreen();

	SetDrawScreen(screen);
	ClearDrawScreen();

	const int fontHeight = GetFontSizeToHandle(font);
	const int frame = (std::max)(1, (int)(cellSize * BASE_FRAME_RATE));

	for (int i = 0; i < (int)chars.size(); i++) {
		const int x = (i % columns) * cellSize;
		const int y = (i / columns) * cellSize;

		// 下地
		if (baseImage >= 0) {
			DrawExtendGraph(x, y, x + cellSize, y + cellSize, baseImage, TRUE);
		}
		else {
			DrawBox(x, y, x + cellSize, y + cellSize, BASE_FRAME_COLOR, TRUE);
			DrawBox(x + frame, y + frame, x + cellSize - frame, y + cellSize - frame, BASE_FILL_COLOR, TRUE);
		}

		// 文字を区画の中央に描く(文字ごとに幅が違うので、測ってから寄せる)
		const std::string& ch = chars[i];
		const int w = GetDrawStringWidthToHandle(ch.c_str(), (int)ch.size(), font);
		DrawStringToHandle(
			x + (cellSize - w) / 2,
			y + (cellSize - fontHeight) / 2,
			ch.c_str(), TEXT_COLOR, font, EDGE_COLOR);
	}

	SetDrawScreen(prevScreen);
}
