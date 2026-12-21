#pragma once

#include "../Common/ActorBase/ActorBase.h"

#include "../Weapon/TriggerTypeDefine.h"

#include "../../Manager/Input/InputManager.h"

#include "../../Application/Application.h"

// 画面左下の、トリガーの一覧
// ・左がサブ(左手)、右がメイン(右手)。選んでいるトリガーが光る
// ・画像は使わず、斜めの枠と文字を線と板で描く
class TriggerUI : public ActorBase
{
public:

	TriggerUI(const int& mainCurrentIndex_, const int& subCurrentIndex_);
	~TriggerUI() = default;

	void Load();
	const char* TriggerToString(TriggerType trigger);
	void AddMain(TriggerType trigger) {mainTrig_.push_back(trigger); }
	void AddSub(TriggerType trigger) { subTrig_.push_back(trigger); }
	void Setweapon(const TriggerType trigger) { currentTrig_ = trigger; }
	std::vector<TriggerType> GetMainTrigger(void) const { return mainTrig_; }
	std::vector<TriggerType> GetSubTrigger(void) const { return subTrig_; }

	// 画面に出すトリガーの名前
	static const char* TriggerToName(TriggerType trigger);

	// 一覧全体の左端・上端(見出しを含む)・幅(トリオンのゲージを、この上にそろえて置く)
	static constexpr float PanelLeft(void) { return MARGIN; }
	static constexpr float PanelTop(void) { return Application::SCREEN_SIZE_Y - MARGIN - (HEADER_H + ROW_NUM * SLOT_H + (ROW_NUM - 1) * SLOT_GAP); }
	static constexpr float PanelWidth(void) { return SLOT_W * 2.0f + COLUMN_GAP; }

private:

	// 1列に並べる枠の数
	static constexpr int ROW_NUM = 4;

	// 枠の大きさ・すき間・斜めにずらす量
	static constexpr float SLOT_W = 214.0f;
	static constexpr float SLOT_H = 40.0f;
	static constexpr float SLOT_GAP = 6.0f;
	static constexpr float SLANT = 12.0f;

	// 列のすき間と、見出しの高さ
	static constexpr float COLUMN_GAP = 18.0f;
	static constexpr float HEADER_H = 34.0f;

	// 画面の左端・下端からの距離
	static constexpr float MARGIN = 28.0f;

	// カーソルが目標へ近づく割合(1フレームあたり)と、切り替えたときの光が消える割合
	static constexpr float CURSOR_FOLLOW = 0.3f;
	static constexpr float FLASH_FADE = 0.9f;

	std::vector<TriggerType> mainTrig_;
	std::vector<TriggerType> subTrig_;
	std::map< TriggerType, int> icon;	//武器アイコン
	TriggerType currentTrig_;

	// トリガー名と、見出しのフォント
	int nameFont_;
	int labelFont_;

	// 1列分の表示の状態
	struct Column
	{
		// 滑って動くカーソルの位置(何番目の枠か)
		float cursor = 0.0f;
		// 切り替えた直後の光(1.0 = 切り替えた瞬間)
		float flash = 0.0f;
		// 前のフレームで選んでいた番号
		int prevIndex = -1;
	};
	Column mainColumn_;
	Column subColumn_;

	void SubUpdate()override;
	void SubDraw()override;
	void SubRelease()override;

	// カーソルを動かし、切り替えたら光らせる
	void UpdateColumn(Column& column, int index);

	// 1列を描く
	void DrawColumn(float x, float top, const char* label, KEY_TYPE key,
		const std::vector<TriggerType>& triggers, int index, const Column& column)const;

	// 現在の選択状態の参照（メイントリガー）
	const int& mainCurrentIndex_;
	// 現在の選択状態の参照（サブトリガー）
	const int& subCurrentIndex_;

	ACTOR_DRAW_TYPE DefaultDrawType(void)const override { return ACTOR_DRAW_TYPE::Ui; }
};