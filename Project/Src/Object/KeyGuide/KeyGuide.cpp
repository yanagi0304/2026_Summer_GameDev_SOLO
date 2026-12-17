#include "KeyGuide.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <vector>

#include "../../pch.h"

namespace
{
	// 色
	constexpr unsigned int ACCENT = 0x4fe6ff;		// 押しているキー
	constexpr unsigned int KEY_TOP = 0x27323c;		// キーの上の面
	constexpr unsigned int KEY_TOP_PUSH = 0x14596a;	// 押しているキーの上の面
	constexpr unsigned int KEY_SIDE = 0x0b1014;		// キーの厚み
	constexpr unsigned int EDGE = 0xd6e8f2;			// 線
	constexpr unsigned int LABEL = 0xffffff;		// キーの文字
	constexpr unsigned int PAD_BODY = 0x1a2026;		// パッドのボタンの中

	// パッドのA/B/X/Yの色
	constexpr unsigned int PAD_A = 0x6cd04a;
	constexpr unsigned int PAD_B = 0xf0524a;
	constexpr unsigned int PAD_X = 0x4a9cf0;
	constexpr unsigned int PAD_Y = 0xf0c83c;

	// キーの絵の種類
	enum class SHAPE
	{
		Key,			// キーボードのキー
		MouseLeft,		// マウスの左ボタン
		MouseRight,		// マウスの右ボタン
		MouseMiddle,	// マウスのホイール
		Face,			// パッドのA/B/X/Y
		Shoulder,		// パッドのLB/RB、START/BACK
		Trigger,		// パッドのLT/RT
		Stick,			// パッドのスティック
		DPad,			// パッドの十字キー
	};

	// キーの絵1つ分
	struct Icon
	{
		SHAPE shape = SHAPE::Key;
		std::string label;
		unsigned int color = EDGE;
		// 十字キーの向き(0:上 1:下 2:左 3:右)
		int dir = 0;
		// 押しているか
		bool pressed = false;
	};

	// キーの絵の間のすき間・文字との間(高さに対する割合)
	constexpr float ICON_GAP = 0.12f;
	constexpr float TEXT_GAP = 0.25f;

	// 文字の高さに対する、キーの絵の高さ
	constexpr float ICON_SCALE = 1.4f;

#pragma region キーの文字

	// キーの絵の中の文字のフォント(大きさごとに作って使い回す)
	int LabelFont(float h)
	{
		static std::map<int, int> fonts;

		const int size = (std::max)(9, static_cast<int>(h * 0.5f));
		auto it = fonts.find(size);
		if (it != fonts.end() && CheckFontHandleValid(it->second) == TRUE) { return it->second; }

		// 非同期読み込み中でも、すぐ使えるように作る
		const int prevAsync = GetUseASyncLoadFlag();
		SetUseASyncLoadFlag(FALSE);
		const int font = CreateFontToHandle("Meiryo UI", size, 7, DX_FONTTYPE_ANTIALIASING_8X8);
		SetUseASyncLoadFlag(prevAsync);

		fonts[size] = font;
		return font;
	}

	int StringWidth(const std::string& text, int font)
	{
		return GetDrawStringWidthToHandle(text.c_str(), static_cast<int>(text.size()), font);
	}

	// 中心(cx, cy)にそろえて文字を描く
	void DrawLabel(float cx, float cy, const std::string& text, unsigned int color, float h)
	{
		const int font = LabelFont(h);
		const int w = StringWidth(text, font);
		const int fh = GetFontSizeToHandle(font);
		DrawStringToHandle(static_cast<int>(cx) - w / 2, static_cast<int>(cy) - fh / 2 - 1, text.c_str(), color, font);
	}

#pragma endregion

#pragma region 割り当てからキーの絵へ

	const char* KeyboardName(int code)
	{
		struct Name { int code; const char* name; };
		static const Name NAMES[] = {
			{ KEY_INPUT_A, "A" }, { KEY_INPUT_B, "B" }, { KEY_INPUT_C, "C" }, { KEY_INPUT_D, "D" },
			{ KEY_INPUT_E, "E" }, { KEY_INPUT_F, "F" }, { KEY_INPUT_G, "G" }, { KEY_INPUT_H, "H" },
			{ KEY_INPUT_I, "I" }, { KEY_INPUT_J, "J" }, { KEY_INPUT_K, "K" }, { KEY_INPUT_L, "L" },
			{ KEY_INPUT_M, "M" }, { KEY_INPUT_N, "N" }, { KEY_INPUT_O, "O" }, { KEY_INPUT_P, "P" },
			{ KEY_INPUT_Q, "Q" }, { KEY_INPUT_R, "R" }, { KEY_INPUT_S, "S" }, { KEY_INPUT_T, "T" },
			{ KEY_INPUT_U, "U" }, { KEY_INPUT_V, "V" }, { KEY_INPUT_W, "W" }, { KEY_INPUT_X, "X" },
			{ KEY_INPUT_Y, "Y" }, { KEY_INPUT_Z, "Z" },
			{ KEY_INPUT_0, "0" }, { KEY_INPUT_1, "1" }, { KEY_INPUT_2, "2" }, { KEY_INPUT_3, "3" },
			{ KEY_INPUT_4, "4" }, { KEY_INPUT_5, "5" }, { KEY_INPUT_6, "6" }, { KEY_INPUT_7, "7" },
			{ KEY_INPUT_8, "8" }, { KEY_INPUT_9, "9" },
			{ KEY_INPUT_F1, "F1" }, { KEY_INPUT_F2, "F2" }, { KEY_INPUT_F3, "F3" }, { KEY_INPUT_F4, "F4" },
			{ KEY_INPUT_F5, "F5" }, { KEY_INPUT_F6, "F6" }, { KEY_INPUT_F7, "F7" }, { KEY_INPUT_F8, "F8" },
			{ KEY_INPUT_F9, "F9" }, { KEY_INPUT_F10, "F10" }, { KEY_INPUT_F11, "F11" }, { KEY_INPUT_F12, "F12" },
			{ KEY_INPUT_SPACE, "Space" }, { KEY_INPUT_RETURN, "Enter" }, { KEY_INPUT_ESCAPE, "Esc" },
			{ KEY_INPUT_TAB, "Tab" }, { KEY_INPUT_BACK, "BS" },
			{ KEY_INPUT_LSHIFT, "Shift" }, { KEY_INPUT_RSHIFT, "Shift" },
			{ KEY_INPUT_LCONTROL, "Ctrl" }, { KEY_INPUT_RCONTROL, "Ctrl" },
			{ KEY_INPUT_LALT, "Alt" }, { KEY_INPUT_RALT, "Alt" },
			{ KEY_INPUT_UP, "↑" }, { KEY_INPUT_DOWN, "↓" }, { KEY_INPUT_LEFT, "←" }, { KEY_INPUT_RIGHT, "→" },
			{ KEY_INPUT_MINUS, "-" },
		};
		for (const Name& n : NAMES) { if (n.code == code) { return n.name; } }
		return "?";
	}

	Icon KeyboardIcon(int code)
	{
		Icon icon;
		icon.shape = SHAPE::Key;
		icon.label = KeyboardName(code);
		return icon;
	}

	Icon MouseIcon(int code)
	{
		Icon icon;
		icon.shape = (code == MOUSE_INPUT_RIGHT) ? SHAPE::MouseRight
			: (code == MOUSE_INPUT_MIDDLE) ? SHAPE::MouseMiddle : SHAPE::MouseLeft;
		return icon;
	}

	Icon PadButtonIcon(int code)
	{
		Icon icon;
		switch (code)
		{
		case XINPUT_BUTTON_A: icon.shape = SHAPE::Face; icon.label = "A"; icon.color = PAD_A; break;
		case XINPUT_BUTTON_B: icon.shape = SHAPE::Face; icon.label = "B"; icon.color = PAD_B; break;
		case XINPUT_BUTTON_X: icon.shape = SHAPE::Face; icon.label = "X"; icon.color = PAD_X; break;
		case XINPUT_BUTTON_Y: icon.shape = SHAPE::Face; icon.label = "Y"; icon.color = PAD_Y; break;
		case XINPUT_BUTTON_LEFT_SHOULDER: icon.shape = SHAPE::Shoulder; icon.label = "LB"; break;
		case XINPUT_BUTTON_RIGHT_SHOULDER: icon.shape = SHAPE::Shoulder; icon.label = "RB"; break;
		case XINPUT_BUTTON_START: icon.shape = SHAPE::Shoulder; icon.label = "START"; break;
		case XINPUT_BUTTON_BACK: icon.shape = SHAPE::Shoulder; icon.label = "BACK"; break;
		case XINPUT_BUTTON_LEFT_THUMB: icon.shape = SHAPE::Stick; icon.label = "L"; break;
		case XINPUT_BUTTON_RIGHT_THUMB: icon.shape = SHAPE::Stick; icon.label = "R"; break;
		case XINPUT_BUTTON_DPAD_UP: icon.shape = SHAPE::DPad; icon.dir = 0; break;
		case XINPUT_BUTTON_DPAD_DOWN: icon.shape = SHAPE::DPad; icon.dir = 1; break;
		case XINPUT_BUTTON_DPAD_LEFT: icon.shape = SHAPE::DPad; icon.dir = 2; break;
		case XINPUT_BUTTON_DPAD_RIGHT: icon.shape = SHAPE::DPad; icon.dir = 3; break;
		default: icon.shape = SHAPE::Shoulder; icon.label = "?"; break;
		}
		return icon;
	}

	Icon PadOthersIcon(Input::CONTROLLER_OTHERS code)
	{
		using OTHERS = Input::CONTROLLER_OTHERS;

		Icon icon;
		switch (code)
		{
		case OTHERS::LeftTrigger: icon.shape = SHAPE::Trigger; icon.label = "LT"; break;
		case OTHERS::RightTrigger: icon.shape = SHAPE::Trigger; icon.label = "RT"; break;
		case OTHERS::RightstickUp:
		case OTHERS::RightstickDown:
		case OTHERS::RightstickRight:
		case OTHERS::RightstickLeft: icon.shape = SHAPE::Stick; icon.label = "R"; break;
		default: icon.shape = SHAPE::Stick; icon.label = "L"; break;
		}
		return icon;
	}

	/// <summary>
	/// 操作に割り当てたキーのうち、今の遊び方(キーボードかパッドか)で最初のものを絵にする
	/// </summary>
	/// <param name="stickFirst">パッドのとき、十字キーよりスティックを優先するか</param>
	bool MakeIcon(KEY_TYPE key, bool stickFirst, Icon& out)
	{
		const Input& input = Input::GetIns();

		if (KeyGuide::IsPad()) {
			const auto& buttons = input.GetControllerButtonFormat(key);
			const auto& others = input.GetControllerOthersFormat(key);
			if (stickFirst && !others.empty()) { out = PadOthersIcon(others.front()); }
			else if (!buttons.empty()) { out = PadButtonIcon(buttons.front()); }
			else if (!others.empty()) { out = PadOthersIcon(others.front()); }
			else { return false; }
		}
		else {
			const auto& keyboard = input.GetKeyboardFormat(key);
			const auto& mouse = input.GetMouseButtonFormat(key);
			if (!keyboard.empty()) { out = KeyboardIcon(keyboard.front()); }
			else if (!mouse.empty()) { out = MouseIcon(mouse.front()); }
			else { return false; }
		}

		out.pressed = Input::GetIns().GetInfo(key).now;
		return true;
	}

	// {名前} の操作のキーの絵の一覧(名前がなければ空)
	std::vector<Icon> MakeIcons(const std::string& name)
	{
		std::vector<Icon> icons;

		// 移動は、キーボードなら4つのキー、パッドならスティック1つ
		if (name == "Move") {
			const KEY_TYPE MOVES[] = { KEY_TYPE::PlayerMoveFront, KEY_TYPE::PlayerMoveLeft, KEY_TYPE::PlayerMoveBack, KEY_TYPE::PlayerMoveRight };
			Icon icon;
			if (KeyGuide::IsPad()) {
				if (MakeIcon(KEY_TYPE::PlayerMoveFront, true, icon)) {
					for (KEY_TYPE k : MOVES) { icon.pressed = icon.pressed || Input::GetIns().GetInfo(k).now; }
					icons.push_back(icon);
				}
			}
			else {
				for (KEY_TYPE k : MOVES) { if (MakeIcon(k, false, icon)) { icons.push_back(icon); } }
			}
			return icons;
		}

		struct Name { const char* name; KEY_TYPE key; };
		static const Name NAMES[] = {
			{ "Dash", KEY_TYPE::PlayerDash },
			{ "Jump", KEY_TYPE::PlayerJump },
			{ "Main", KEY_TYPE::PlayerMain },
			{ "Sub", KEY_TYPE::PlayerSub },
			{ "MainSwitch", KEY_TYPE::PlayerMainSwitch },
			{ "SubSwitch", KEY_TYPE::PlayerSubSwitch },
			{ "Zoom", KEY_TYPE::CameraZoomIn },
			{ "Enter", KEY_TYPE::Enter },
			{ "Cancel", KEY_TYPE::Cancel },
			{ "Pause", KEY_TYPE::Pause },
			{ "End", KEY_TYPE::End },
			{ "Up", KEY_TYPE::Up },
			{ "Down", KEY_TYPE::Down },
			{ "Left", KEY_TYPE::Left },
			{ "Right", KEY_TYPE::Right },
		};
		for (const Name& n : NAMES) {
			if (name != n.name) { continue; }
			Icon icon;
			if (MakeIcon(n.key, false, icon)) { icons.push_back(icon); }
			break;
		}
		return icons;
	}

	std::vector<Icon> MakeIcons(KEY_TYPE key)
	{
		std::vector<Icon> icons;
		Icon icon;
		if (MakeIcon(key, false, icon)) { icons.push_back(icon); }
		return icons;
	}

#pragma endregion

#pragma region キーの絵を描く

	float IconWidth(const Icon& icon, float h)
	{
		const float textW = icon.label.empty() ? 0.0f : static_cast<float>(StringWidth(icon.label, LabelFont(h)));

		switch (icon.shape)
		{
		case SHAPE::Key:		return (std::max)(h, textW + h * 0.6f);
		case SHAPE::MouseLeft:
		case SHAPE::MouseRight:
		case SHAPE::MouseMiddle:	return h * 0.72f;
		case SHAPE::Shoulder:	return (std::max)(h * 1.4f, textW + h * 0.7f);
		case SHAPE::Trigger:	return (std::max)(h * 1.1f, textW + h * 0.5f);
		default:				return h;
		}
	}

	float IconsWidth(const std::vector<Icon>& icons, float h)
	{
		float w = 0.0f;
		for (const Icon& icon : icons) { w += IconWidth(icon, h); }
		if (icons.size() > 1) { w += h * ICON_GAP * static_cast<float>(icons.size() - 1); }
		return w;
	}

	void DrawKeyboard(float x, float y, float w, float h, const Icon& icon)
	{
		const float r = h * 0.18f;
		const float face = h * 0.86f;
		// 押しているときは、キーが沈む
		const float sink = icon.pressed ? h * 0.1f : 0.0f;

		// 厚み
		DrawRoundRectAA(x, y + h - face, x + w, y + h, r, r, 8, KEY_SIDE, TRUE);
		DrawRoundRectAA(x, y + h - face, x + w, y + h, r, r, 8, EDGE, FALSE, 1.0f);

		// 上の面
		DrawRoundRectAA(x, y + sink, x + w, y + sink + face, r, r, 8, icon.pressed ? KEY_TOP_PUSH : KEY_TOP, TRUE);
		DrawRoundRectAA(x, y + sink, x + w, y + sink + face, r, r, 8, icon.pressed ? ACCENT : EDGE, FALSE, 1.5f);

		DrawLabel(x + w * 0.5f, y + sink + face * 0.5f, icon.label, LABEL, h);
	}

	void DrawMouse(float x, float y, float w, float h, const Icon& icon)
	{
		const float r = w * 0.5f;
		const float splitY = y + h * 0.44f;
		const float cx = x + w * 0.5f;

		DrawRoundRectAA(x, y, x + w, y + h, r, r, 16, KEY_TOP, TRUE);

		// 使うボタンを塗る
		const unsigned int fill = icon.pressed ? 0xffffff : ACCENT;
		if (icon.shape == SHAPE::MouseMiddle) {
			DrawRoundRectAA(cx - w * 0.12f, y + h * 0.12f, cx + w * 0.12f, y + h * 0.34f, w * 0.1f, w * 0.1f, 8, fill, TRUE);
		}
		else {
			// 左右のボタンは、上の丸み(4分の1の円)と、その下の四角
			const float side = (icon.shape == SHAPE::MouseLeft) ? -1.0f : 1.0f;
			const float arcY = y + r;
			constexpr int DIV = 8;
			for (int i = 0; i < DIV; i++) {
				const float a0 = DX_PI_F * 0.5f * static_cast<float>(i) / DIV;
				const float a1 = DX_PI_F * 0.5f * static_cast<float>(i + 1) / DIV;
				DrawTriangleAA(cx, arcY,
					cx + side * r * std::sin(a0), arcY - r * std::cos(a0),
					cx + side * r * std::sin(a1), arcY - r * std::cos(a1), fill, TRUE);
			}
			DrawBoxAA((std::min)(cx, cx + side * r), arcY, (std::max)(cx, cx + side * r), splitY, fill, TRUE);
		}

		// 線
		DrawRoundRectAA(x, y, x + w, y + h, r, r, 16, EDGE, FALSE, 1.5f);
		DrawLineAA(x, splitY, x + w, splitY, EDGE, 1.5f);
		DrawLineAA(cx, y, cx, splitY, EDGE, 1.5f);
	}

	void DrawFace(float x, float y, float h, const Icon& icon)
	{
		const float cx = x + h * 0.5f;
		const float cy = y + h * 0.5f;
		const float r = h * 0.47f;

		DrawCircleAA(cx, cy, r, 32, icon.pressed ? icon.color : PAD_BODY, TRUE);
		DrawCircleAA(cx, cy, r, 32, icon.color, FALSE, 2.0f);
		DrawLabel(cx, cy, icon.label, icon.pressed ? PAD_BODY : icon.color, h);
	}

	void DrawShoulder(float x, float y, float w, float h, const Icon& icon, float rx, float ry)
	{
		DrawRoundRectAA(x, y, x + w, y + h, rx, ry, 12, icon.pressed ? KEY_TOP_PUSH : PAD_BODY, TRUE);
		DrawRoundRectAA(x, y, x + w, y + h, rx, ry, 12, icon.pressed ? ACCENT : EDGE, FALSE, 1.5f);
		DrawLabel(x + w * 0.5f, y + h * 0.5f, icon.label, LABEL, h);
	}

	void DrawStick(float x, float y, float h, const Icon& icon)
	{
		const float cx = x + h * 0.5f;
		const float cy = y + h * 0.5f;

		DrawCircleAA(cx, cy, h * 0.48f, 32, PAD_BODY, TRUE);
		DrawCircleAA(cx, cy, h * 0.48f, 32, icon.pressed ? ACCENT : EDGE, FALSE, 1.5f);
		DrawCircleAA(cx, cy, h * 0.32f, 32, icon.pressed ? KEY_TOP_PUSH : KEY_TOP, TRUE);
		DrawCircleAA(cx, cy, h * 0.32f, 32, icon.pressed ? ACCENT : EDGE, FALSE, 1.0f);
		DrawLabel(cx, cy, icon.label, LABEL, h);
	}

	void DrawDPad(float x, float y, float h, const Icon& icon)
	{
		const float t = h / 3.0f;
		const float l = x;
		const float m1 = x + t;
		const float m2 = x + t * 2.0f;
		const float r = x + h;
		const float top = y;
		const float n1 = y + t;
		const float n2 = y + t * 2.0f;
		const float bottom = y + h;

		// 十字
		DrawBoxAA(m1, top, m2, bottom, PAD_BODY, TRUE);
		DrawBoxAA(l, n1, r, n2, PAD_BODY, TRUE);

		// 使う向きを塗る
		const unsigned int fill = icon.pressed ? 0xffffff : ACCENT;
		switch (icon.dir)
		{
		case 0: DrawBoxAA(m1, top, m2, n1, fill, TRUE); break;
		case 1: DrawBoxAA(m1, n2, m2, bottom, fill, TRUE); break;
		case 2: DrawBoxAA(l, n1, m1, n2, fill, TRUE); break;
		default: DrawBoxAA(m2, n1, r, n2, fill, TRUE); break;
		}

		// 外の線
		const float points[][2] = {
			{ m1, top }, { m2, top }, { m2, n1 }, { r, n1 }, { r, n2 }, { m2, n2 },
			{ m2, bottom }, { m1, bottom }, { m1, n2 }, { l, n2 }, { l, n1 }, { m1, n1 },
		};
		constexpr int NUM = sizeof(points) / sizeof(points[0]);
		for (int i = 0; i < NUM; i++) {
			const int j = (i + 1) % NUM;
			DrawLineAA(points[i][0], points[i][1], points[j][0], points[j][1], EDGE, 1.5f);
		}
	}

	float DrawIcon(float x, float y, float h, const Icon& icon)
	{
		const float w = IconWidth(icon, h);

		switch (icon.shape)
		{
		case SHAPE::Key:		DrawKeyboard(x, y, w, h, icon); break;
		case SHAPE::MouseLeft:
		case SHAPE::MouseRight:
		case SHAPE::MouseMiddle:	DrawMouse(x, y, w, h, icon); break;
		case SHAPE::Face:		DrawFace(x, y, h, icon); break;
		case SHAPE::Shoulder:	DrawShoulder(x, y, w, h, icon, h * 0.3f, h * 0.3f); break;
		case SHAPE::Trigger:	DrawShoulder(x, y, w, h, icon, w * 0.4f, h * 0.45f); break;
		case SHAPE::Stick:		DrawStick(x, y, h, icon); break;
		case SHAPE::DPad:		DrawDPad(x, y, h, icon); break;
		}

		return w;
	}

	float DrawIcons(float x, float y, float h, const std::vector<Icon>& icons)
	{
		float cx = x;
		for (std::size_t i = 0; i < icons.size(); i++) {
			if (i > 0) { cx += h * ICON_GAP; }
			cx += DrawIcon(cx, y, h, icons[i]);
		}
		return cx - x;
	}

#pragma endregion

#pragma region 文を分ける

	// 文の一部分(文字か、キーの絵)
	struct Part
	{
		std::string text;
		std::vector<Icon> icons;
	};

	// "{名前}" をキーの絵に分ける(Shift-JISの2バイト目に'{'が来ることがあるので、1文字ずつ進める)
	std::vector<Part> Split(const std::string& text)
	{
		std::vector<Part> parts(1);

		for (std::size_t pos = 0; pos < text.size();) {
			const unsigned char c = static_cast<unsigned char>(text[pos]);
			const bool isDouble = (c >= 0x81 && c <= 0x9f) || (c >= 0xe0 && c <= 0xfc);

			if (!isDouble && c == '{') {
				const std::size_t close = text.find('}', pos + 1);
				if (close != std::string::npos) {
					std::vector<Icon> icons = MakeIcons(text.substr(pos + 1, close - pos - 1));
					if (!icons.empty()) {
						parts.push_back({ "", icons });
						parts.emplace_back();
						pos = close + 1;
						continue;
					}
				}
			}

			const std::size_t bytes = (isDouble && pos + 1 < text.size()) ? 2 : 1;
			parts.back().text += text.substr(pos, bytes);
			pos += bytes;
		}

		return parts;
	}

	float IconHeight(int font)
	{
		return static_cast<float>(GetFontSizeToHandle(font)) * ICON_SCALE;
	}

	float PartsWidth(const std::vector<Part>& parts, int font)
	{
		const float h = IconHeight(font);
		float w = 0.0f;
		for (const Part& part : parts) {
			if (part.icons.empty()) { w += static_cast<float>(StringWidth(part.text, font)); }
			else { w += IconsWidth(part.icons, h) + h * TEXT_GAP * 2.0f; }
		}
		return w;
	}

	// 描画の濃さを変え、終わったら元に戻す
	class BlendScope
	{
	public:
		explicit BlendScope(int alpha)
		{
			GetDrawBlendMode(&mode, &param);
			SetDrawBlendMode(DX_BLENDMODE_ALPHA, (std::max)(0, (std::min)(255, alpha)));
		}
		~BlendScope() { SetDrawBlendMode(mode, param); }
	private:
		int mode = DX_BLENDMODE_NOBLEND;
		int param = 0;
	};

#pragma endregion
}

bool KeyGuide::IsPad(void)
{
	const Input& input = Input::GetIns();
	return input.LastInputKinds() && input.GetControllerConnect();
}

float KeyGuide::DrawKey(float x, float y, KEY_TYPE key, float h, int alpha)
{
	BlendScope blend(alpha);
	return DrawIcons(x, y, h, MakeIcons(key));
}

float KeyGuide::KeyWidth(KEY_TYPE key, float h)
{
	return IconsWidth(MakeIcons(key), h);
}

float KeyGuide::DrawGuide(float x, float y, const std::string& text, unsigned int color, int font, int alpha)
{
	BlendScope blend(alpha);

	const float iconH = IconHeight(font);
	const float lineH = GuideHeight(font);
	const float fontH = static_cast<float>(GetFontSizeToHandle(font));
	const int textY = static_cast<int>(y + (lineH - fontH) * 0.5f);
	const float iconY = y + (lineH - iconH) * 0.5f;

	float cx = x;
	for (const Part& part : Split(text)) {
		if (part.icons.empty()) {
			if (part.text.empty()) { continue; }
			DrawStringToHandle(static_cast<int>(cx), textY, part.text.c_str(), color, font);
			cx += static_cast<float>(StringWidth(part.text, font));
		}
		else {
			cx += iconH * TEXT_GAP;
			cx += DrawIcons(cx, iconY, iconH, part.icons);
			cx += iconH * TEXT_GAP;
		}
	}
	return cx - x;
}

void KeyGuide::DrawGuideCenter(float centerX, float y, const std::string& text, unsigned int color, int font, int alpha)
{
	DrawGuide(centerX - GuideWidth(text, font) * 0.5f, y, text, color, font, alpha);
}

float KeyGuide::GuideWidth(const std::string& text, int font)
{
	return PartsWidth(Split(text), font);
}

float KeyGuide::GuideHeight(int font)
{
	return (std::max)(IconHeight(font), static_cast<float>(GetFontSizeToHandle(font)));
}
