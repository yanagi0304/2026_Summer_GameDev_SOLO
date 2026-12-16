#include "LetterAtlas.h"

void LetterAtlas::Build(const std::vector<std::string>& lines, int font, int baseImage, int cellSize)
{
    this->font = font;
    this->baseImage = baseImage;
    this->cellSize = cellSize;

    // 重複と空白を除いて、使う文字を集める
    for (const std::string& line : lines) {
        for (const std::string& ch : SplitChars(line)) {
            if (ch == " " || ch == "　") { continue;}
            if (indexMap.count(ch) != 0) { continue;}

            indexMap[ch] = (int)chars.size();
            chars.push_back(ch);

        }
    }

    // 正方形に近い並びにする
    int count = (int)chars.size();
    columns = (int)std::ceil(std::sqrt((double)count));
}

void LetterAtlas::Redraw(void)
{
}

void LetterAtlas::Release(void)
{
}

TexRect LetterAtlas::GetCell(const std::string& ch) const
{
    return TexRect();
}

UVRect LetterAtlas::ToUV(const TexRect& rect) const
{
    return UVRect();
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
}
