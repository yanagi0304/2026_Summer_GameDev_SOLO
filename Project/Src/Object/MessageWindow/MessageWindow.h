#pragma once
#include "../Common/ActorBase/ActorBase.h"

#include <string>
#include <vector>

// 顔の画像つきの会話ウィンドウ(画面の下に出る)
// Openでセリフを渡すと開き、決定キーで送る。最後まで送ると閉じる
class MessageWindow : public ActorBase
{
public:

	MessageWindow(void);
	~MessageWindow(void)override = default;

	void Load(void)override {}

	// 話す人の名前を設定する
	void SetName(const std::string& newName) { name = newName; }

	// 話す人の顔の画像を設定する
	void SetFace(const std::string& path);

	/// <summary>
	/// 会話を始める
	/// </summary>
	/// <param name="newLines">セリフ(1つが1画面分。改行は"<br>"。空なら開かない)</param>
	void Open(const std::vector<std::string>& newLines);

	// 会話の最中か
	bool IsOpen(void)const { return lineIndex < lines.size(); }

private:

	// 派生先追加更新
	void SubUpdate(void)override;
	// 派生先追加描画
	void SubDraw(void)override;
	// 派生先追加解放
	void SubRelease(void)override;

	ACTOR_DRAW_TYPE DefaultDrawType(void)const override { return ACTOR_DRAW_TYPE::Ui; }

	// 今のセリフを、ウィンドウの幅で折り返して表示の準備をする
	void SetupLine(void);

	// 今のセリフを全部表示し終わったか
	bool IsAllShown(void)const { return shownBytes >= totalBytes; }

	// 話す人の名前と、顔の画像
	std::string name;
	int faceHandle;

	// セリフの一覧と、今のセリフの番号
	std::vector<std::string> lines;
	std::size_t lineIndex;

	// 今のセリフを折り返したもの
	std::vector<std::string> rows;

	// 今のセリフの長さと、表示した長さ(バイト数)
	std::size_t totalBytes;
	std::size_t shownBytes;

	// 経過フレーム
	int frame;
};