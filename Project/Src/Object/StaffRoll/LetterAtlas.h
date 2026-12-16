#pragma once
#include <string>
#include <vector>
#include <unordered_map>

// アトラス上のピクセル範囲
struct TexRect { int x, y, w, h; };

// ポリゴンに貼る時のuv範囲
struct UVRect { float u0, v0, u1, v1; };

class LetterAtlas
{
public:

	// 使う文字を集めて、画面を作る
	void Build(const std::vector<std::string>& lines, int font, int baseImage, int cellSize);

	void Redraw(void);
	void Release(void);

	TexRect GetCell(const std::string& ch)const;
	UVRect ToUV(const TexRect& rect)const;
	int GetHandle(void)const { return screen; }

	// 文字列を分ける
	static std::vector<std::string> SplitChars(const std::string& line);

private:

	void DrawCells(void);

	// 作った画面
	int screen;
	// フォント
	int font;
	// 文字なしの下地画像
	int baseImage;

	int cellSize;
	int columns;
	int texSize;
	std::vector<std::string> chars;
	std::unordered_map<std::string, int> indexMap;

};

