#pragma once

#include <string>
#include <vector>

#include"../SceneBase.h"

#include "../../Object/StaffRoll/StaffRollStage.h"
#include "../../Object/StaffRoll/DawnBackground.h"

// クリアした後のスタッフロール
// 名前の1文字ずつがブロックになって下から上がってくる。キャラで乗ったり、下から叩いて割ったりして遊べる
// 流れ終わると「Thank you for playing!」と割った数が出て、決定キーでタイトルへ戻る(Escなら途中でも戻れる)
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

	// 初期化
	void SubPostInit(void)override;

	// 更新
	void SubPostUpdate(void)override;

	// UI描画
	void SubUiDraw(void)override;

	// 解放
	void SubPostRelease(void)override;

#pragma endregion

	// 当たり判定管理は使用しない(ブロックとの当たりは StaffRollStage が自分で調べる)
	bool UseCollisionManager(void)const override { return false; }

	// 流す内容をファイルから読み込む(最後に止まる文は endText に入れる)
	std::vector<StaffRollStage::Line> LoadCredits(void);

	// 遊べるスタッフロール本体
	StaffRollStage stage;

	// 背景(戦いが終わった街の夜明け。流れが進むにつれて夜が明ける)
	DawnBackground background;

	// 最後に止まる文(なければ空)
	std::string endText;

	// 流し終わってからのフレーム数
	int endFrame = 0;

	// タイトルへ戻り始めたか
	bool isLeaving = false;

	// BGMを2曲目に切り替えたか
	bool isSecondBgm = false;
};
