#pragma once

#include <string>
#include <vector>

#include"../SceneBase.h"

// クリアした後のスタッフロール
// 文字が下から上へ流れ、最後に「Thank you for playing!」が残る
// 決定キーを押している間は速く流れ、流れ終わった後に押すとタイトルへ戻る
// 流す内容は Data/GameClear/Credits.csv に書く
class GameClearScene : public SceneBase
{
public:
	GameClearScene();
	~GameClearScene()override = default;

private:

#pragma region 主要関数再定義

	// 読み込み
	void SubPostLoad(void)override;

	// 更新
	void SubPostUpdate(void)override;

	// UI描画
	void SubUiDraw(void)override;

#pragma endregion

	// 当たり判定管理は使用しない
	bool UseCollisionManager(void)const override { return false; }

	// 1行の種類
	enum class KIND
	{
		Title,	// 大きな見出し
		Role,	// 役割(青い小さめの文字)
		Name,	// 名前
		Space,	// 空白
		End,	// 最後に画面の中央で止まる文
	};

	// 流れる1行
	struct Line
	{
		KIND kind = KIND::Name;
		std::string text;

		// 一番上の行からの位置(ピクセル)
		int y = 0;
	};

	// 流す内容をファイルから読み込み、並べる
	void LoadCredits(void);

	// 種類ごとの文字の大きさ・行の高さ
	static int FontOf(KIND kind);
	static int HeightOf(KIND kind);

	// 流れる行(最後の文は含めない)
	std::vector<Line> lines;

	// 最後に止まる文(なければ空)
	std::string endText;

	// 流れる行の、全体の高さ
	int totalHeight = 0;

	// 流した量(ピクセル)
	float scroll = 0.0f;

	// 最後の文が出てからのフレーム数
	int endFrame = 0;

	// タイトルへ戻り始めたか
	bool isLeaving = false;
};