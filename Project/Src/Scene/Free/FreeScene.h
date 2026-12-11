#pragma once

#include "../SceneBase.h"

class Jazz;

// 敵も目的もない町を、自由に探索するシーン
class FreeScene : public SceneBase
{
public:
	FreeScene();
	~FreeScene()override = default;

private:

	// 読み込み
	void SubPostLoad(void)override;

	// 初期化
	void SubPostInit(void)override;

	// 更新
	void SubPostUpdate(void)override;

	bool UseSkyBox(void)const override { return true; }

	// 切った断片は、消えずに残る
	bool IsFragmentRemain(void)const override { return true; }

	void CreateCamera(void)override;

	// 切断の依頼を実行し、消えた断片を片付ける
	void UpdateCut(void);

	// プレイヤー
	Jazz* player;
};