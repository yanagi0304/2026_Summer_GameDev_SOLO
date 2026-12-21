#include "TriggerSetScene.h"

#include <algorithm>
#include <set>

#include "../../pch.h"

#include "../../Application/Application.h"

#include "../../Manager/Input/InputManager.h"
#include "../../Manager/Sound/SoundManager.h"

#include "../SceneManager.h"

#include "../../Object/KeyGuide/KeyGuide.h"
#include "../../Object/TriggerUI/TriggerUI.h"

namespace
{
	using SIDE = TriggerLoadout::SIDE;

#pragma region パネルの画像(TriggerUI.png)の中の位置

	constexpr float PANEL_W = 499.0f;
	constexpr float PANEL_H = 325.0f;

	// 名前の板(SelectUI.png と同じ大きさ)
	constexpr float NAME_W = 169.0f;
	constexpr float NAME_H = 38.0f;
	// アイコン
	constexpr float ICON_SIZE = 39.0f;

	// 枠の左上(手描きで少しずつずれているので、1つずつ合わせる。前半がサブ、後半がメイン)
	struct SlotPos { float nameX, nameY, iconX, iconY; };
	constexpr SlotPos SLOT_POS[] = {
		{  11.0f, 118.0f, 191.0f, 120.0f }, {  10.0f, 170.0f, 190.0f, 169.0f },
		{   9.0f, 220.0f, 189.0f, 219.0f }, {   9.0f, 271.0f, 190.0f, 271.0f },
		{ 260.0f, 118.0f, 440.0f, 119.0f }, { 259.0f, 170.0f, 440.0f, 170.0f },
		{ 258.0f, 220.0f, 439.0f, 220.0f }, { 258.0f, 271.0f, 439.0f, 271.0f },
	};

	// 枠の上下のすき間の半分(つかむ範囲を、すき間まで広げる)
	constexpr float SLOT_MARGIN = 6.0f;

#pragma endregion

#pragma region 画面の配置

	// パネルの位置と倍率
	constexpr float PANEL_X = 48.0f;
	constexpr float PANEL_Y = 84.0f;
	constexpr float PANEL_SCALE = 1.75f;

	// 一覧
	constexpr float PALETTE_X = 990.0f;
	constexpr float PALETTE_Y = 144.0f;
	constexpr float PALETTE_STEP = 85.0f;
	constexpr float PALETTE_ICON_GAP = 11.0f;	// 画像の中での、名前の板とアイコンの間

	// 説明の文
	constexpr float INFO_X = PANEL_X;
	constexpr float INFO_Y = 674.0f;

	// 下のボタン
	constexpr float BUTTON_W = 220.0f;
	constexpr float BUTTON_H = 46.0f;
	constexpr float BUTTON_Y = 734.0f;
	constexpr float RESET_X = 936.0f;
	constexpr float BACK_X = 1172.0f;

#pragma endregion

	// 色
	constexpr unsigned int CYAN = 0x6ee0ff;			// SelectUI.png に近い水色
	constexpr unsigned int NAME_COLOR = 0x101418;	// 板の上の文字
	constexpr unsigned int PLATE = 0x989898;		// 一覧の板(パネルの画像と同じ灰色)
	constexpr unsigned int NG_COLOR = 0xff5046;		// 置けない所
	constexpr unsigned int TEXT_COLOR = 0xffffff;
	constexpr unsigned int TEXT_DIM = 0x9fb4c0;

	// パッドのカーソルの速さ(1フレーム)
	constexpr float PAD_SPEED = 16.0f;

	// 光が消える割合(1フレーム)
	constexpr float FLASH_FADE = 0.9f;

	// 文を出しておく長さ(フレーム)
	constexpr int MESSAGE_FRAMES = 150;

	// 一覧に並べるトリガー
	struct PaletteItem { TriggerType type; const char* tag; const char* info; };
	constexpr PaletteItem PALETTE[] = {
		{ TriggerType::KOGETSU, "MAINのみ", "近づいて斬るブレード。ロックオンした敵へ踏み込む。" },
		{ TriggerType::SENKU, "SUBのみ", "斬撃を遠くまで飛ばす。メインで弧月を持っている時だけ使える。" },
		{ TriggerType::ASTEROID, "", "まっすぐ飛ぶ弾。エイムして一点に集中させることもできる。" },
		{ TriggerType::HOUND, "", "ロックオンした敵を、囲むように追いかける弾。" },
		{ TriggerType::GRASS_HOPPER, "", "足元に板を出して、高く跳ぶ。" },
		{ TriggerType::SHIELD, "", "持っている間、敵の弾を自動で防ぐ。" },
	};
	constexpr int PALETTE_NUM = static_cast<int>(std::size(PALETTE));

	const char* TriggerInfo(TriggerType type)
	{
		for (const PaletteItem& item : PALETTE) { if (item.type == type) { return item.info; } }
		return "";
	}

	int StringWidth(const std::string& text, int font)
	{
		return GetDrawStringWidthToHandle(text.c_str(), static_cast<int>(text.size()), font);
	}
}

TriggerSetScene::TriggerSetScene() : SceneBase(),
	panelImage(-1),
	selectImage(-1),
	nameFont(-1),
	textFont(-1),
	smallFont(-1),
	pointer(),
	flash()
{
}

void TriggerSetScene::SubPostLoad(void)
{
	// 音声のシーン切り替え(タイトルと同じものを使う)
	Snd::GetIns().ChangeScene("Title");

	panelImage = LoadGraph("Data/Image/TriggerUI/TriggerUI.png");
	selectImage = LoadGraph("Data/Image/TriggerUI/SelectUI.png");

	// グラスホッパーと旋空は、同じアイコンを使う
	const int optionIcon = LoadGraph("Data/Image/TriggerUI/Option.png");
	icons.emplace(TriggerType::KOGETSU, LoadGraph("Data/Image/TriggerUI/Kogetsu.png"));
	icons.emplace(TriggerType::ASTEROID, LoadGraph("Data/Image/TriggerUI/Asteroid.png"));
	icons.emplace(TriggerType::HOUND, LoadGraph("Data/Image/TriggerUI/Hound.png"));
	icons.emplace(TriggerType::SHIELD, LoadGraph("Data/Image/TriggerUI/Shield.png"));
	icons.emplace(TriggerType::GRASS_HOPPER, optionIcon);
	icons.emplace(TriggerType::SENKU, optionIcon);

	// フォント(非同期読み込み中でも、すぐ使えるように作る)
	const int prevAsync = GetUseASyncLoadFlag();
	SetUseASyncLoadFlag(FALSE);
	nameFont = CreateFontToHandle("Meiryo UI", 30, 8, DX_FONTTYPE_ANTIALIASING_8X8);
	textFont = CreateFontToHandle("Meiryo UI", 22, 6, DX_FONTTYPE_ANTIALIASING_8X8);
	smallFont = CreateFontToHandle("Meiryo UI", 15, 7, DX_FONTTYPE_ANTIALIASING_8X8);
	SetUseASyncLoadFlag(prevAsync);
}

void TriggerSetScene::SubPostInit(void)
{
	// マウスを自由に動かせるようにする
	Input::GetIns().SetPlayerLocked(false);
	Input::GetIns().SetMouseFixed(false);

	pointer = Vector2(static_cast<float>(App::SCREEN_SIZE_X_HALF), static_cast<float>(App::SCREEN_SIZE_Y_HALF));
}

#pragma region 枠の番号から求めるもの

TriggerLoadout::SIDE TriggerSetScene::SlotSide(int slot)
{
	return slot < TriggerLoadout::SLOT_NUM ? SIDE::Sub : SIDE::Main;
}

TriggerType TriggerSetScene::GetSlot(int slot)
{
	return TriggerLoadout::Selected().Get(SlotSide(slot), slot % TriggerLoadout::SLOT_NUM);
}

void TriggerSetScene::SetSlot(int slot, TriggerType type)
{
	TriggerLoadout::Selected().Set(SlotSide(slot), slot % TriggerLoadout::SLOT_NUM, type);
}

TriggerSetScene::Rect TriggerSetScene::SlotNameRect(int slot)
{
	const SlotPos& pos = SLOT_POS[slot];
	return { PANEL_X + pos.nameX * PANEL_SCALE, PANEL_Y + pos.nameY * PANEL_SCALE, NAME_W * PANEL_SCALE, NAME_H * PANEL_SCALE };
}

TriggerSetScene::Rect TriggerSetScene::SlotIconRect(int slot)
{
	const SlotPos& pos = SLOT_POS[slot];
	return { PANEL_X + pos.iconX * PANEL_SCALE, PANEL_Y + pos.iconY * PANEL_SCALE, ICON_SIZE * PANEL_SCALE, ICON_SIZE * PANEL_SCALE };
}

TriggerSetScene::Rect TriggerSetScene::SlotHitRect(int slot)
{
	const Rect name = SlotNameRect(slot);
	const Rect icon = SlotIconRect(slot);
	const float margin = SLOT_MARGIN * PANEL_SCALE;
	return { name.x, name.y - margin, icon.x + icon.w - name.x, name.h + margin * 2.0f };
}

TriggerSetScene::Rect TriggerSetScene::PaletteRect(int index)
{
	return { PALETTE_X, PALETTE_Y + PALETTE_STEP * index, (NAME_W + PALETTE_ICON_GAP + ICON_SIZE) * PANEL_SCALE, ICON_SIZE * PANEL_SCALE };
}

#pragma endregion

int TriggerSetScene::FindSlot(void) const
{
	for (int i = 0; i < SLOT_ALL; i++) { if (SlotHitRect(i).Contains(pointer)) { return i; } }
	return -1;
}

int TriggerSetScene::FindPalette(void) const
{
	for (int i = 0; i < PALETTE_NUM; i++) { if (PaletteRect(i).Contains(pointer)) { return i; } }
	return -1;
}

void TriggerSetScene::SubPostUpdate(void)
{
	for (float& f : flash) { f *= FLASH_FADE; }
	if (messageFrame > 0) { messageFrame--; }

	if (isLeaving) { return; }

	UpdatePointer();

	// つかむ・離す
	if (dragging == TriggerType::NONE)
	{
		if (isPressDown) { Grab(); }
	}
	else if (!isPress) { Drop(); }

	// ボタン
	const Rect resetRect = { RESET_X, BUTTON_Y, BUTTON_W, BUTTON_H };
	const Rect backRect = { BACK_X, BUTTON_Y, BUTTON_W, BUTTON_H };
	if (isPressDown && resetRect.Contains(pointer))
	{
		TriggerLoadout::Selected() = TriggerLoadout();
		flash.fill(1.0f);
		ShowMessage("初期構成に戻した。");
	}

	// タイトルへ戻る
	if ((isPressDown && backRect.Contains(pointer))
		|| Input::GetIns().GetInfo(KEY_TYPE::End).down || Input::GetIns().GetInfo(KEY_TYPE::Cancel).down)
	{
		isLeaving = true;
		dragging = TriggerType::NONE;
		dragFrom = -1;
		SceneManager::GetIns().ChangeSceneFade(SCENE_ID::Title);
	}
}

void TriggerSetScene::UpdatePointer(void)
{
	const bool isPad = KeyGuide::IsPad();

	// マウスを使っている時は、マウスの位置に合わせる
	if (!isPad || Input::GetIns().GetMouseMoveVec().Length() > 0.0f)
	{
		const Vector2I& mouse = Input::GetIns().GetMouseInfo().now;
		pointer = Vector2(static_cast<float>(mouse.x), static_cast<float>(mouse.y));
	}
	// パッドの時は、左スティックで動かす
	else
	{
		const Vector2 stick = Input::GetIns().GetLeftStickVec(false);
		pointer.x = std::clamp(pointer.x + stick.x * PAD_SPEED, 0.0f, static_cast<float>(App::SCREEN_SIZE_X - 1));
		pointer.y = std::clamp(pointer.y + stick.y * PAD_SPEED, 0.0f, static_cast<float>(App::SCREEN_SIZE_Y - 1));
	}

	// 左クリック(パッドは決定ボタン)を押している間つかむ
	const bool prev = isPress;
	isPress = isPad
		? Input::GetIns().GetInfo(KEY_TYPE::Enter).now
		: (GetWindowActiveFlag() && (GetMouseInput() & MOUSE_INPUT_LEFT) != 0);
	isPressDown = isPress && !prev;
}

void TriggerSetScene::Grab(void)
{
	// 前のお知らせは消して、つかんだトリガーの説明を出す
	messageFrame = 0;

	// 一覧からは、いくつでも取り出せる
	const int palette = FindPalette();
	if (palette >= 0)
	{
		dragging = PALETTE[palette].type;
		dragFrom = -1;
		return;
	}

	// 枠に入っているもの
	const int slot = FindSlot();
	if (slot >= 0 && GetSlot(slot) != TriggerType::NONE)
	{
		dragging = GetSlot(slot);
		dragFrom = slot;
	}
}

void TriggerSetScene::Drop(void)
{
	const TriggerType type = dragging;
	const int from = dragFrom;
	const int to = FindSlot();

	dragging = TriggerType::NONE;
	dragFrom = -1;

	// 枠の外で離したら、外す(一覧から取り出したものは、何も起きない)
	if (to < 0)
	{
		if (from >= 0) { SetSlot(from, TriggerType::NONE); }
		return;
	}

	// 置けない側なら、元のまま
	if (!TriggerLoadout::CanEquip(SlotSide(to), type))
	{
		ShowMessage(std::string(TriggerUI::TriggerToName(type)) + "は、" + (SlotSide(to) == SIDE::Main ? "SUB" : "MAIN") + "にしか置けない。");
		return;
	}

	// 枠から枠へなら入れ替える(相手が元の側に置けないものなら、元の枠は空になる)
	if (from >= 0 && from != to)
	{
		const TriggerType other = GetSlot(to);
		const bool canSwap = other != TriggerType::NONE && TriggerLoadout::CanEquip(SlotSide(from), other);
		SetSlot(from, canSwap ? other : TriggerType::NONE);
		if (canSwap) { flash[from] = 1.0f; }
	}

	SetSlot(to, type);
	flash[to] = 1.0f;
}

void TriggerSetScene::ShowMessage(const std::string& text)
{
	message = text;
	messageFrame = MESSAGE_FRAMES;
}

#pragma region 描画

void TriggerSetScene::SubUiDraw(void)
{
	const int prevMode = GetDrawMode();
	SetDrawMode(DX_DRAWMODE_BILINEAR);

	DrawBackground();
	DrawPanel();
	DrawPalette();
	DrawButtons();
	DrawInfo();
	DrawDragging();

	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	SetDrawMode(prevMode);
}

void TriggerSetScene::DrawBackground(void) const
{
	// 濃い紺色に、薄い格子
	DrawBox(0, 0, App::SCREEN_SIZE_X, App::SCREEN_SIZE_Y, 0x0a1220, TRUE);

	constexpr int GRID = 45;
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 40);
	for (int x = 0; x < App::SCREEN_SIZE_X; x += GRID) { DrawLine(x, 0, x, App::SCREEN_SIZE_Y, 0x3a78a8); }
	for (int y = 0; y < App::SCREEN_SIZE_Y; y += GRID) { DrawLine(0, y, App::SCREEN_SIZE_X, y, 0x3a78a8); }
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void TriggerSetScene::DrawPanel(void) const
{
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);
	DrawExtendGraphF(PANEL_X, PANEL_Y, PANEL_X + PANEL_W * PANEL_SCALE, PANEL_Y + PANEL_H * PANEL_SCALE, panelImage, TRUE);

	const int hover = FindSlot();
	const bool isDrag = dragging != TriggerType::NONE;

	for (int i = 0; i < SLOT_ALL; i++)
	{
		const Rect name = SlotNameRect(i);
		const Rect icon = SlotIconRect(i);
		const bool canDrop = isDrag && TriggerLoadout::CanEquip(SlotSide(i), dragging);

		// 名前の板を光らせる
		// つかんでいる間は、置ける枠を全部うすく光らせ、カーソルの下は強く光らせる
		int light = 0;
		if (isDrag) { light = canDrop ? (i == hover ? 255 : 90) : 0; }
		else if (i == hover && GetSlot(i) != TriggerType::NONE) { light = 255; }
		if (light > 0)
		{
			SetDrawBlendMode(DX_BLENDMODE_ALPHA, light);
			DrawExtendGraphF(name.x, name.y, name.x + name.w, name.y + name.h, selectImage, TRUE);
		}

		// 置けない枠は暗くし、カーソルが乗ったら赤い線を出す
		if (isDrag && !canDrop)
		{
			SetDrawBlendMode(DX_BLENDMODE_ALPHA, 130);
			DrawBoxAA(name.x, name.y, name.x + name.w, name.y + name.h, 0x000000, TRUE);
		}

		// つかんでいる枠は、うすく残す
		const TriggerType type = GetSlot(i);
		if (type != TriggerType::NONE)
		{
			DrawTrigger(name, icon, type, NAME_COLOR, (isDrag && i == dragFrom) ? 70 : 255);
		}

		if (isDrag && i == hover)
		{
			SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);
			DrawBoxAA(name.x - 3.0f, name.y - 3.0f, icon.x + icon.w + 3.0f, name.y + name.h + 3.0f, canDrop ? CYAN : NG_COLOR, FALSE, 3.0f);
		}

		// 入れた直後の光
		if (flash[i] > 0.02f)
		{
			SetDrawBlendMode(DX_BLENDMODE_ADD, static_cast<int>(200.0f * flash[i]));
			DrawBoxAA(name.x, name.y, icon.x + icon.w, name.y + name.h, CYAN, TRUE);
		}
	}
}

void TriggerSetScene::DrawPalette(void) const
{
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);
	DrawStringToHandle(static_cast<int>(PALETTE_X), static_cast<int>(PALETTE_Y) - 44, "使えるトリガー", TEXT_COLOR, textFont);

	const int hover = dragging == TriggerType::NONE ? FindPalette() : -1;

	for (int i = 0; i < PALETTE_NUM; i++)
	{
		const PaletteItem& item = PALETTE[i];
		const Rect rect = PaletteRect(i);
		const Rect name = { rect.x, rect.y, NAME_W * PANEL_SCALE, rect.h };
		const Rect icon = { rect.x + rect.w - rect.h, rect.y, rect.h, rect.h };

		// パネルの画像と同じ見た目の板(黒い影・灰色の板・黒いアイコン枠)
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);
		DrawBoxAA(name.x + 8.0f, name.y + 6.0f, name.x + name.w + 9.0f, name.y + name.h + 6.0f, 0x000000, TRUE);
		DrawBoxAA(name.x, name.y, name.x + name.w, name.y + name.h, PLATE, TRUE);
		DrawBoxAA(icon.x, icon.y, icon.x + icon.w, icon.y + icon.h, 0x000000, TRUE);
		if (i == hover) { DrawExtendGraphF(name.x, name.y, name.x + name.w, name.y + name.h, selectImage, TRUE); }

		DrawTrigger(name, icon, item.type, NAME_COLOR, 255);

		// 置ける側が決まっているもの
		if (item.tag[0] != '\0')
		{
			const int w = StringWidth(item.tag, smallFont);
			const int x = static_cast<int>(name.x + name.w) - w - 14;
			const int y = static_cast<int>(name.y + name.h / 2.0f) - 11;
			DrawBox(x - 6, y - 2, x + w + 6, y + 22, 0x203040, TRUE);
			DrawStringToHandle(x, y + 2, item.tag, CYAN, smallFont);
		}
	}
}

void TriggerSetScene::DrawTrigger(const Rect& name, const Rect& iconRect, TriggerType type, unsigned int color, int alpha) const
{
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);

	// アイコンはドット絵なので、ぼかさずに拡大する
	const auto it = icons.find(type);
	if (it != icons.end())
	{
		SetDrawMode(DX_DRAWMODE_NEAREST);
		DrawExtendGraphF(iconRect.x, iconRect.y, iconRect.x + iconRect.w, iconRect.y + iconRect.h, it->second, TRUE);
		SetDrawMode(DX_DRAWMODE_BILINEAR);
	}

	const int h = GetFontSizeToHandle(nameFont);
	DrawStringToHandle(static_cast<int>(name.x) + 18, static_cast<int>(name.y + (name.h - h) / 2.0f), TriggerUI::TriggerToName(type), color, nameFont);
}

void TriggerSetScene::DrawButtons(void) const
{
	const struct { float x; const char* text; } BUTTONS[] = {
		{ RESET_X, "初期構成に戻す" },
		{ BACK_X, "タイトルへ" },
	};

	for (const auto& button : BUTTONS)
	{
		const Rect rect = { button.x, BUTTON_Y, BUTTON_W, BUTTON_H };
		const bool hover = dragging == TriggerType::NONE && rect.Contains(pointer);

		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);
		DrawBoxAA(rect.x, rect.y, rect.x + rect.w, rect.y + rect.h, hover ? 0x1c4a66 : 0x14202e, TRUE);
		DrawBoxAA(rect.x, rect.y, rect.x + rect.w, rect.y + rect.h, hover ? CYAN : 0x3a78a8, FALSE, 2.0f);
		DrawStringToHandle(static_cast<int>(rect.x + rect.w / 2.0f) - StringWidth(button.text, textFont) / 2,
			static_cast<int>(rect.y + (rect.h - GetFontSizeToHandle(textFont)) / 2.0f), button.text, TEXT_COLOR, textFont);
	}
}

void TriggerSetScene::DrawInfo(void) const
{
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);

	// 操作の説明
	DrawStringToHandle(static_cast<int>(INFO_X), static_cast<int>(BUTTON_Y) + 12,
		KeyGuide::IsPad() ? "左スティックで動かし、決定を押している間つかむ。枠の外で離すと外れる" : "ドラッグ&ドロップで入れ替え。枠の外で離すと外れる", TEXT_DIM, textFont);

	// お知らせがあれば、それを優先する
	if (messageFrame > 0)
	{
		DrawStringToHandle(static_cast<int>(INFO_X), static_cast<int>(INFO_Y), message.c_str(), 0xffd25a, textFont);
		return;
	}

	// つかんでいる・カーソルの下にあるトリガーの説明
	TriggerType type = dragging;
	if (type == TriggerType::NONE)
	{
		if (const int palette = FindPalette(); palette >= 0) { type = PALETTE[palette].type; }
		else if (const int slot = FindSlot(); slot >= 0) { type = GetSlot(slot); }
	}
	if (type != TriggerType::NONE)
	{
		const std::string text = std::string(TriggerUI::TriggerToName(type)) + "：" + TriggerInfo(type);
		DrawStringToHandle(static_cast<int>(INFO_X), static_cast<int>(INFO_Y), text.c_str(), TEXT_COLOR, textFont);
		return;
	}

	// このままだと困る構成
	const TriggerLoadout& loadout = TriggerLoadout::Selected();
	const auto hasAny = [&loadout](TriggerType t) { return loadout.Has(SIDE::Main, t) || loadout.Has(SIDE::Sub, t); };
	const char* warning = nullptr;
	if (!hasAny(TriggerType::KOGETSU) && !hasAny(TriggerType::ASTEROID) && !hasAny(TriggerType::HOUND)) { warning = "攻撃できるトリガーが入っていない。"; }
	else if (hasAny(TriggerType::SENKU) && !hasAny(TriggerType::KOGETSU)) { warning = "メインに弧月が無いので、旋空は使えない。"; }
	if (warning != nullptr) { DrawStringToHandle(static_cast<int>(INFO_X), static_cast<int>(INFO_Y), warning, NG_COLOR, textFont); }
}

void TriggerSetScene::DrawDragging(void) const
{
	// つかんでいるトリガーは、カーソルを中心に付いてくる
	if (dragging != TriggerType::NONE)
	{
		const float w = NAME_W * PANEL_SCALE;
		const float h = ICON_SIZE * PANEL_SCALE;
		const Rect name = { pointer.x - (w + h) / 2.0f, pointer.y - h / 2.0f, w, h };
		const Rect icon = { name.x + w, name.y, h, h };

		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 110);
		DrawBoxAA(name.x + 8.0f, name.y + 10.0f, icon.x + h + 8.0f, name.y + h + 10.0f, 0x000000, TRUE);

		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 225);
		DrawExtendGraphF(name.x, name.y, name.x + w, name.y + h, selectImage, TRUE);
		DrawTrigger(name, icon, dragging, NAME_COLOR, 225);
	}

	// パッドの時は、マウスカーソルの代わりを描く
	if (KeyGuide::IsPad())
	{
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);
		DrawCircleAA(pointer.x, pointer.y, 12.0f, 32, 0x000000, FALSE, 5.0f);
		DrawCircleAA(pointer.x, pointer.y, 12.0f, 32, isPress ? CYAN : TEXT_COLOR, FALSE, 2.5f);
		DrawCircleAA(pointer.x, pointer.y, 3.0f, 16, isPress ? CYAN : TEXT_COLOR, TRUE);
	}
}

#pragma endregion

void TriggerSetScene::SubPostRelease(void)
{
	// 同じハンドルを二重に解放しないよう、重複を除いて解放する
	std::set<int> released;
	for (const auto& icon : icons) { if (released.insert(icon.second).second) { DeleteGraph(icon.second); } }
	icons.clear();

	if (panelImage != -1) { DeleteGraph(panelImage); panelImage = -1; }
	if (selectImage != -1) { DeleteGraph(selectImage); selectImage = -1; }

	for (int* font : { &nameFont, &textFont, &smallFont })
	{
		if (*font != -1) { DeleteFontToHandle(*font); *font = -1; }
	}
}