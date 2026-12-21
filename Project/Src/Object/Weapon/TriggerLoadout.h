#pragma once

#include <array>
#include <vector>

#include "TriggerTypeDefine.h"

// トリガー構成(メインとサブに、4つずつ何を入れるか)
// ・作った直後は初期構成になっている(チュートリアルは、いつもこれを使う)
// ・トリガー変更画面で選んだ構成は Selected() に入れておき、本編で使う(ゲームを閉じるまで覚えている)
class TriggerLoadout
{
public:

	// 片側に入れられる数
	static constexpr int SLOT_NUM = 4;

	// どちら側か(メインは右手、サブは左手)
	enum class SIDE { Main, Sub };

	// 初期構成で作る
	TriggerLoadout(void);

	// 入っているトリガー(空なら NONE)
	TriggerType Get(SIDE side, int index) const { return Slots(side)[index]; }
	// トリガーを入れる(NONE で空にする)
	void Set(SIDE side, int index, TriggerType type) { Slots(side)[index] = type; }

	// 入っているトリガーを、空の枠を飛ばして上から順に並べたもの
	std::vector<TriggerType> GetList(SIDE side) const;

	// 指定のトリガーが入っているか
	bool Has(SIDE side, TriggerType type) const;

	// その側に置けるトリガーか(弧月はメインだけ、旋空はサブだけ。他はどこでも置ける)
	static bool CanEquip(SIDE side, TriggerType type);

	// 本編で使う構成(トリガー変更画面で書き換える)
	static TriggerLoadout& Selected(void);

private:

	using SlotArray = std::array<TriggerType, SLOT_NUM>;

	const SlotArray& Slots(SIDE side) const { return side == SIDE::Main ? main : sub; }
	SlotArray& Slots(SIDE side) { return side == SIDE::Main ? main : sub; }

	SlotArray main;
	SlotArray sub;
};