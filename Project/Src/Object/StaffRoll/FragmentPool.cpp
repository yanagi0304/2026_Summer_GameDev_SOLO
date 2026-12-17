#include "FragmentPool.h"

#include "TexturedCube.h"

void FragmentPool::Init(int maxCount)
{
	list.assign(maxCount, BlockFragment());
}

void FragmentPool::Spawn(const BlockFragment& fragment)
{
	for (BlockFragment& f : list) {
		if (f.active) { continue; }

		f = fragment;
		f.active = true;
		return;
	}
}

void FragmentPool::Update(float gravity, float killY)
{
	for (BlockFragment& f : list) {
		if (!f.active) { continue; }

		// èdóÕÇ≈óéÇ∆ÇµÇ»Ç™ÇÁêiÇﬂÇÈ
		f.vel.y -= gravity;
		f.pos = VAdd(f.pos, f.vel);
		f.angle = VAdd(f.angle, f.angleSpeed);

		f.life--;
		if (f.life <= 0 || f.pos.y < killY) { f.active = false; }
	}
}

void FragmentPool::Draw(int atlasHandle, int fadeFrames) const
{
	for (const BlockFragment& f : list) {
		if (!f.active) { continue; }

		// è¡Ç¶ÇÈíºëOÇÕîñÇ≠Ç∑ÇÈ
		COLOR_U8 color = f.color;
		if (f.life < fadeFrames) { color.a = static_cast<unsigned char>(color.a * f.life / fadeFrames); }

		// X Å® Y Å® Z ÇÃèáÇ…âÒÇ∑
		MATRIX rot = MGetRotX(f.angle.x);
		rot = MMult(rot, MGetRotY(f.angle.y));
		rot = MMult(rot, MGetRotZ(f.angle.z));

		TexturedCube::Draw(f.pos, f.half, rot, f.uv, color, atlasHandle);
	}
}

void FragmentPool::Clear(void)
{
	for (BlockFragment& f : list) { f.active = false; }
}
