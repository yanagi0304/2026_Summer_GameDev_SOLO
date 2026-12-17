#include "LetterBlock.h"

#include <cmath>

#include "TexturedCube.h"

LetterBlock::LetterBlock(const UVRect& uv, float x, float baseY, float size, float depth, COLOR_U8 color) :
	state(STATE::Idle),
	uv(uv),
	x(x),
	baseY(baseY),
	size(size),
	depth(depth),
	color(color),
	timer(0),
	bounceY(0.0f)
{
}

void LetterBlock::Hit(void)
{
	// 跳ね上がり中や割れた後に叩いても、何も起きない(1回叩けば十分)
	if (state != STATE::Idle) { return; }

	state = STATE::Bounce;
	timer = 0;
}

bool LetterBlock::Update(int bounceTime, float bounceHeight)
{
	if (state != STATE::Bounce) { return false; }

	timer++;

	// 0 → 最高点 → 0 と山なりに動かす(sin の半周期)
	const float t = static_cast<float>(timer) / static_cast<float>(bounceTime);
	bounceY = std::sin(t * DX_PI_F) * bounceHeight;

	if (timer < bounceTime) { return false; }

	state = STATE::Broken;
	bounceY = 0.0f;
	return true;
}

void LetterBlock::Draw(float scroll, int atlasHandle) const
{
	if (state == STATE::Broken) { return; }

	const VECTOR center = VGet(x, baseY + scroll + bounceY, 0.0f);
	const VECTOR half = VGet(size * 0.5f, size * 0.5f, depth * 0.5f);

	TexturedCube::Draw(center, half, MGetIdent(), uv, color, atlasHandle);
}
