#pragma once

#include "../../pch.h"

#include "LetterAtlas.h"

// 文字テクスチャを貼った箱を描く
// 文字ブロックと破片の両方がこれを使う(描き方を変える時は、ここだけ直せばよい)
namespace TexturedCube
{
	/// <summary>
	/// 箱を描く。正面(カメラ側 = -Z の面)に uv の範囲を貼り、ほかの面は uv の左上の色で塗って暗くする
	/// ライティングは使わないので、呼ぶ前に SetUseLighting(FALSE) にしておく
	/// </summary>
	/// <param name="center">箱の中心</param>
	/// <param name="half">箱の大きさの半分(x:横 y:縦 z:奥行き)</param>
	/// <param name="rot">箱の回転</param>
	/// <param name="uv">正面に貼る範囲</param>
	/// <param name="color">色(a は透明度。透明にする時は、呼ぶ前にアルファブレンドにしておく)</param>
	/// <param name="handle">文字テクスチャ</param>
	void Draw(const VECTOR& center, const VECTOR& half, const MATRIX& rot, const UVRect& uv, COLOR_U8 color, int handle);
}
