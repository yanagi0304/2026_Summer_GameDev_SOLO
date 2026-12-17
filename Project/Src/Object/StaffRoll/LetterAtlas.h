#pragma once
#include <string>
#include <vector>
#include <unordered_map>

// アトラス上のピクセル範囲
struct TexRect { int x, y, w, h; };

// ポリゴンに貼る時のuv範囲
struct UVRect { float u0, v0, u1, v1; };

// スタッフロールで使う文字を、1枚の画面にマス目状に描いておく
// 文字ブロックも破片も、この画面の一部を切り出して貼る
class LetterAtlas
{
public:

	// 使う文字を集めて、画面を作る
	// baseImage が -1 なら、下地(ブロックの枠と地の色)をプログラムで描く
	void Build(const std::vector<std::string>& lines, int font, int baseImage, int cellSize);

	// 中身だけ描き直す(画面の中身が消えた時用)
	void Redraw(void);
	void Release(void);

	TexRect GetCell(const std::string& ch)const;
	UVRect ToUV(const TexRect& rect)const;
	int GetHandle(void)const { return screen; }

	// 文字列を1文字ずつに分ける(Shift-JIS の2バイト文字を壊さない)
	static std::vector<std::string> SplitChars(const std::string& line);

	// 空白か(空白はブロックにしない)
	static bool IsSpace(const std::string& ch) { return ch == " " || ch == "　"; }

private:

	void DrawCells(void);

	// 作った画面(自分で消す)
	int screen = -1;
	// フォント(FontManagerから借りたもの。消さない)
	int font = -1;
	// 文字なしの下地画像(借りるだけ。-1ならプログラムで描く)
	int baseImage = -1;

	int cellSize = 0;
	int columns = 0;
	// 画面の一辺(2の累乗)
	int texSize = 0;
	// 描いた順の文字(描き直し用に残しておく)
	std::vector<std::string> chars;
	// 文字 → 何番目に描いたか
	std::unordered_map<std::string, int> indexMap;

};
