#pragma once

#include <string>

#include "../../Manager/Input/InputManager.h"

// 操作のキーを、キーの形の絵で画面に出す
// ・キーボードとマウスで遊んでいるときはキーボードのキー/マウスを、パッドで遊んでいるときはパッドのボタンを出す
//   (最後に触った方に、自動で切り替わる)
// ・出すキーは InputManager に割り当てたものから取るので、割り当てを変えれば表示も変わる
// ・押している間は、そのキーが光る
// ・文の中に {Jump} のように書くと、その操作のキーの絵になる
//   使える名前: Move Dash Jump Main Sub MainSwitch SubSwitch Zoom Enter Cancel Pause End Up Down Left Right
namespace KeyGuide
{
	// 今パッドで遊んでいるか(パッドがつながっていて、最後に触ったのがパッドならtrue)
	bool IsPad(void);

	/// <summary>
	/// 1つの操作のキーを描く
	/// </summary>
	/// <param name="x">左端</param>
	/// <param name="y">上端</param>
	/// <param name="key">操作</param>
	/// <param name="h">高さ</param>
	/// <param name="alpha">濃さ(0〜255)</param>
	/// <returns>描いた幅</returns>
	float DrawKey(float x, float y, KEY_TYPE key, float h, int alpha = 255);

	// 1つの操作のキーの幅
	float KeyWidth(KEY_TYPE key, float h);

	/// <summary>
	/// {名前} をキーの絵にして、文を1行描く
	/// </summary>
	/// <param name="x">左端</param>
	/// <param name="y">上端</param>
	/// <param name="text">文(例: "{Enter} でタイトルへ")</param>
	/// <param name="color">文字の色</param>
	/// <param name="font">文字のフォント(キーの絵の大きさも、これに合わせる)</param>
	/// <param name="alpha">濃さ(0〜255)</param>
	/// <returns>描いた幅</returns>
	float DrawGuide(float x, float y, const std::string& text, unsigned int color, int font, int alpha = 255);

	// 横の中央を centerX にそろえて、文を1行描く
	void DrawGuideCenter(float centerX, float y, const std::string& text, unsigned int color, int font, int alpha = 255);

	// 文の幅
	float GuideWidth(const std::string& text, int font);

	// 文の高さ(キーの絵を含む)
	float GuideHeight(int font);
}
