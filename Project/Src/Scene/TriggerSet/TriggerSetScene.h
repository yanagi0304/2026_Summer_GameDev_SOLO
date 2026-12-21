#pragma once

#include <array>
#include <map>
#include <string>

#include "../SceneBase.h"

#include "../../Common/Vector2.h"

#include "../../Object/Weapon/TriggerLoadout.h"

// トリガー変更画面
// ・左が「TRIGGER SET」のパネル(サブとメインに4枠ずつ)、右が使えるトリガーの一覧
// ・一覧から枠へドラッグ&ドロップすると入る。枠から枠へで入れ替え、枠の外へ出すと外れる
// ・パッドでは、左スティックでカーソルを動かし、決定ボタンを押している間つかむ
// 変えた構成は TriggerLoadout::Selected() にすぐ入り、本編で使われる
class TriggerSetScene : public SceneBase
{
public:
	TriggerSetScene();
	~TriggerSetScene()override = default;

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

	// 当たり判定管理は使用しない
	bool UseCollisionManager(void)const override { return false; }

	// 四角い範囲
	struct Rect
	{
		float x = 0.0f;
		float y = 0.0f;
		float w = 0.0f;
		float h = 0.0f;

		bool Contains(const Vector2& p) const { return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h; }
	};

	// 枠の数(0〜3がサブ、4〜7がメイン。画像の並びと同じ)
	static constexpr int SLOT_ALL = TriggerLoadout::SLOT_NUM * 2;

#pragma region 枠の番号から求めるもの

	static TriggerLoadout::SIDE SlotSide(int slot);
	static TriggerType GetSlot(int slot);
	static void SetSlot(int slot, TriggerType type);

	// 名前の板の範囲
	static Rect SlotNameRect(int slot);
	// アイコンの範囲
	static Rect SlotIconRect(int slot);
	// つかむ・離すのを受け付ける範囲(すき間も含める)
	static Rect SlotHitRect(int slot);

	// 一覧の1枚の範囲(名前の板とアイコンを合わせたもの)
	static Rect PaletteRect(int index);

#pragma endregion

	// カーソルの下にある枠・一覧の番号(なければ-1)
	int FindSlot(void) const;
	int FindPalette(void) const;

	// カーソルの位置と、押しているかを更新する
	void UpdatePointer(void);

	// つかむ
	void Grab(void);
	// 離す
	void Drop(void);

	// 下に少しの間だけ出す文を設定する
	void ShowMessage(const std::string& text);

#pragma region 描画

	void DrawBackground(void) const;
	void DrawPanel(void) const;
	void DrawPalette(void) const;
	void DrawButtons(void) const;
	void DrawInfo(void) const;
	void DrawDragging(void) const;

	// トリガーの名前とアイコンを描く
	void DrawTrigger(const Rect& name, const Rect& iconRect, TriggerType type, unsigned int color, int alpha) const;

#pragma endregion

	// 画像
	int panelImage;
	int selectImage;
	std::map<TriggerType, int> icons;

	// フォント
	int nameFont;
	int textFont;
	int smallFont;

	// カーソルの位置
	Vector2 pointer;
	bool isPress = false;
	bool isPressDown = false;

	// つかんでいるトリガー(NONEなら何もつかんでいない)と、つかんだ枠(一覧からなら-1)
	TriggerType dragging = TriggerType::NONE;
	int dragFrom = -1;

	// トリガーを入れた枠の光(1.0 = 入れた瞬間)
	std::array<float, SLOT_ALL> flash;

	// 下に出す文と、残りのフレーム数
	std::string message;
	int messageFrame = 0;

	// タイトルへ戻り始めたか
	bool isLeaving = false;
};