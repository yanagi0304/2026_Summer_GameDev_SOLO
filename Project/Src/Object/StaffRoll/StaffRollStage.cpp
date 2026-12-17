#include "StaffRollStage.h"

#include <algorithm>
#include <cfloat>
#include <cmath>

#include "../../pch.h"

#include "../../Utility/Utility.h"

#include "../../Application/Application.h"

#include "../../Manager/Font/FontManager.h"
#include "../../Manager/Input/InputManager.h"

namespace
{
	// 行の種類ごとのブロックの色
	const COLOR_U8 TITLE_COLOR = { 255, 255, 255, 255 };
	const COLOR_U8 ROLE_COLOR = { 255, 200, 140, 255 };	// COLOR_U8 は b,g,r,a の順(青っぽい色)
	const COLOR_U8 NAME_COLOR = { 255, 255, 255, 255 };

	// 床の色
	constexpr unsigned int FLOOR_COLOR = 0x1c3a34;

	// 文字テクスチャに使うフォント
	constexpr FontKinds ATLAS_FONT = FontKinds::Marumiya80;

	// 最初の行を置く位置(画面の下端から、さらにこれだけ下)
	constexpr float START_BELOW = 20.0f;

	// 1行が画面の横幅に対してこれより長ければ、ブロックを小さくして収める
	constexpr float MAX_LINE_WIDTH_RATE = 0.95f;

	// 押し上げの判定に足す余裕
	constexpr float LIFT_MARGIN = 1.0f;

	// 行と行の間に、キャラの背に加えて空ける余裕
	constexpr float ROOM_MARGIN = 10.0f;

	// 重なりの判定で、触れているだけを外すための小さな値
	constexpr float OVERLAP_EPS = 0.01f;

	// 足元とブロックの上端の差がこれ以下なら、上に立っているとみなす
	constexpr float STAND_EPS = 0.5f;

	// アステロイドを撃ち出す高さ(キャラの背に対する割合。胸のあたり)
	constexpr float ASTEROID_MUZZLE_HEIGHT = 0.6f;

	// 破片が消える高さ(画面の下端から、さらにこれだけ下)
	constexpr float FRAGMENT_KILL_BELOW = 300.0f;

	// カメラの近い方の描画範囲
	constexpr float CAMERA_NEAR = 10.0f;

	// min ～ max のランダムな小数
	float RandF(float min, float max)
	{
		constexpr int RESOLUTION = 10000;
		return min + (max - min) * static_cast<float>(GetRand(RESOLUTION)) / RESOLUTION;
	}

	// ランダムに +1 か -1
	float RandSign(void) { return GetRand(1) == 0 ? 1.0f : -1.0f; }
}

StaffRollStage::StaffRollStage(void) :
	viewHalfW(0.0f),
	viewHalfH(0.0f),
	floorY(0.0f),
	scroll(0.0f),
	lastBottom(0.0f),
	brokenCount(0),
	shakeTimer(0),
	shakeX(0.0f),
	shakeY(0.0f)
{
}

void StaffRollStage::Load(const std::vector<Line>& lines)
{
	this->lines = lines;

	param.Load();
	player.Load();
	asteroid.Load(param);
}

void StaffRollStage::Init(void)
{
	// Z = 0 の面で画面に映る範囲(縦の視野角と距離から求める)
	viewHalfH = param.cameraDistance * std::tan(Deg2Rad(param.cameraFov) * 0.5f);
	viewHalfW = viewHalfH * App::SCREEN_SIZE_X / App::SCREEN_SIZE_Y;

	floorY = -viewHalfH + param.floorMargin;

	// 文字テクスチャを作る(空白の行は文字が無いので、そのまま渡してよい)
	std::vector<std::string> texts;
	for (const Line& line : lines) { texts.push_back(line.text); }
	atlas.Build(texts, Font::GetIns().GetFont(ATLAS_FONT), -1, param.cellSize);

	Layout();

	fragments.Init(param.fragmentMax);
	asteroid.Init(param.asteroidMax);

	// キャラは床の左寄りに置く
	player.Init(param, -viewHalfW * 0.5f, floorY);

	scroll = 0.0f;
	brokenCount = 0;
	shakeTimer = 0;
}

void StaffRollStage::Layout(void)
{
	blocks.clear();

	// 画面の下端より下に、上から順に並べていく(流れると、上の行から画面に入ってくる)
	float cursor = -viewHalfH - START_BELOW;

	for (const Line& line : lines) {
		if (line.kind == KIND::Space) {
			cursor -= param.spaceHeight;
			continue;
		}

		// 種類ごとの大きさ・行の高さ・色
		float size = param.nameBlockSize;
		float lineHeight = param.nameLineHeight;
		COLOR_U8 color = NAME_COLOR;
		if (line.kind == KIND::Title) {
			size = param.titleBlockSize;
			lineHeight = param.titleLineHeight;
			color = TITLE_COLOR;
		}
		else if (line.kind == KIND::Role) {
			size = param.roleBlockSize;
			lineHeight = param.roleLineHeight;
			color = ROLE_COLOR;
		}

		const std::vector<std::string> chars = LetterAtlas::SplitChars(line.text);
		const int count = static_cast<int>(chars.size());

		// 文字の無い行は、高さだけ空ける
		if (count == 0) {
			cursor -= lineHeight;
			continue;
		}

		// 画面からはみ出す長い行は、ブロックと間隔を小さくする
		float gap = param.blockGap;
		const float maxWidth = viewHalfW * 2.0f * MAX_LINE_WIDTH_RATE;
		const float width = count * size + (count - 1) * gap;
		if (width > maxWidth) {
			const float rate = maxWidth / width;
			size *= rate;
			gap *= rate;
		}

		// 行と行の間に、キャラが立てるだけの高さを必ず空ける
		// (狭いと、下の行に乗って持ち上げられた時に、頭が上の行にめり込むため)
		lineHeight = (std::max)(lineHeight, size + param.playerHeight + ROOM_MARGIN);

		// 横の中央にそろえる
		const float rowWidth = count * size + (count - 1) * gap;
		const float startX = -rowWidth * 0.5f + size * 0.5f;
		const float centerY = cursor - lineHeight * 0.5f;

		for (int i = 0; i < count; i++) {
			// 空白はブロックを置かずに、すき間にする
			if (LetterAtlas::IsSpace(chars[i])) { continue; }

			const UVRect uv = atlas.ToUV(atlas.GetCell(chars[i]));
			blocks.emplace_back(uv, startX + i * (size + gap), centerY, size, size * param.blockDepthRate, color);
		}

		cursor -= lineHeight;
	}

	lastBottom = cursor;
}

void StaffRollStage::Update(void)
{
	// 文字を上へ流す
	const float prevScroll = scroll;
	if (!IsFinished()) { scroll += param.scrollSpeed; }
	const float scrollDelta = scroll - prevScroll;

	// キャラ
	player.Control(param);
	MovePlayer(scrollDelta);
	player.UpdateLook(param);

	// アステロイド(当たったブロックは、下から叩いた時と同じく跳ね上がってから割れる)
	UpdateAsteroid();

	// ブロック(割れた瞬間に、破片と画面揺れを出す)
	for (LetterBlock& block : blocks) {
		if (!block.Update(param.bounceTime, param.bounceHeight)) { continue; }

		SpawnFragments(block);
		brokenCount++;
		shakeTimer = param.shakeTime;
	}

	fragments.Update(param.fragmentGravity, -viewHalfH - FRAGMENT_KILL_BELOW);

	UpdateShake();
}

void StaffRollStage::MovePlayer(float scrollDelta)
{
	const float halfW = param.playerWidth * 0.5f;
	const float height = param.playerHeight;

#pragma region 押し上げ

	// 上がってきたブロックに押し上げられる(乗っている時も、これで一緒に上がる)

	for (const LetterBlock& block : blocks) {
		if (!IsSolidNow(block)) { continue; }
		if (!IsOverlap(block)) { continue; }

		// 足元が、このフレームでブロックが上がった分だけ埋まっている時だけ持ち上げる
		// (横からぶつかった時に、上へワープしないように)
		const float top = block.Top(scroll);
		if (player.y < top - scrollDelta - LIFT_MARGIN) { continue; }

		player.y = top;
		if (player.vy < 0.0f) { player.vy = 0.0f; }
		player.grounded = true;
	}

#pragma endregion

#pragma region 横

	player.x += player.vx;

	for (const LetterBlock& block : blocks) {
		if (!IsSolidNow(block)) { continue; }
		if (!IsOverlap(block)) { continue; }

		// 小さな段差は、止まらずに乗り上げる
		const float top = block.Top(scroll);
		if (player.grounded && top - player.y <= param.stepUp) {
			player.y = top;
			continue;
		}

		// 進んできた向きの反対側へ押し戻す(止まっている時は、近い側へ)
		const bool pushLeft = (player.vx > 0.0f) || (player.vx == 0.0f && player.x < block.GetX());
		player.x = pushLeft ? block.Left() - halfW : block.Right() + halfW;
	}

	// 画面の左右の端から出ないようにする
	player.x = UtilityClamp(player.x, -viewHalfW + halfW, viewHalfW - halfW);

#pragma endregion

#pragma region 縦

	// 動く前の足元(ここより上にあったブロックには乗せない・下にあったブロックには頭を当てない)
	const float prevY = player.y;

	player.y += player.vy;
	player.grounded = false;

	if (player.vy > 0.0f) {
		// 上がっている時: 頭がぶつかったブロックの下で止める
		// 2つにまたがって当たった時は、キャラの中心に近い方だけを叩く
		LetterBlock* hitBlock = nullptr;
		float nearest = FLT_MAX;
		float ceiling = FLT_MAX;
		for (LetterBlock& block : blocks) {
			if (!IsSolidNow(block)) { continue; }
			if (!IsOverlap(block)) { continue; }

			// 動く前から頭より下にあったブロックは、下から当たったのではない
			// (ブロックもこのフレームで scrollDelta だけ上がっているので、その分を戻して比べる)
			if (block.Bottom(scroll) - scrollDelta < prevY + height - LIFT_MARGIN) { continue; }

			ceiling = (std::min)(ceiling, block.Bottom(scroll));

			const float distance = std::fabs(block.GetX() - player.x);
			if (distance < nearest) {
				nearest = distance;
				hitBlock = &block;
			}
		}

		if (hitBlock != nullptr) {
			player.y = ceiling - height;
			player.vy = 0.0f;
			hitBlock->Hit();
		}
	}
	else {
		// 落ちている時: 一番高いブロックの上に乗せる
		float ground = -FLT_MAX;
		for (const LetterBlock& block : blocks) {
			if (!IsSolidNow(block)) { continue; }
			if (!IsOverlap(block)) { continue; }

			// 動く前の足元より上にあるブロックには乗せない(上へワープしないように)
			const float top = block.Top(scroll);
			if (top > prevY + LIFT_MARGIN) { continue; }

			ground = (std::max)(ground, top);
		}

		if (ground > -FLT_MAX) {
			player.y = ground;
			player.vy = 0.0f;
			player.grounded = true;
		}
	}

	// ブロックの上にぴったり立っている時も、地面にいることにする
	// (押し上げでブロックの上端に乗せた後は、縦に動かしても重ならないので、上の「乗せる」処理だけでは地面にいる扱いにならない)
	if (!player.grounded && player.vy <= 0.0f) {
		for (const LetterBlock& block : blocks) {
			if (!IsSolidNow(block)) { continue; }
			if (IsStandingOn(block)) {
				player.grounded = true;
				break;
			}
		}
	}

	// 床
	if (player.y <= floorY) {
		player.y = floorY;
		if (player.vy < 0.0f) { player.vy = 0.0f; }
		player.grounded = true;
	}

	// 画面の上端(頭が出ないようにする)
	if (player.y + height > viewHalfH) {
		player.y = viewHalfH - height;
		if (player.vy > 0.0f) { player.vy = 0.0f; }
	}

#pragma endregion
}

void StaffRollStage::UpdateAsteroid(void)
{
	// 本編と同じメイン攻撃のボタン(右クリック / RT)。押している間は、間隔を空けて撃ち続ける
	const bool canFire = asteroid.UpdateCooldown();
	if (canFire && Input::GetIns().GetInfo(KEY_TYPE::PlayerMain).now) {
		// 体の前、胸の高さから撃つ
		const float facing = player.GetFacing();
		const VECTOR muzzle = VGet(
			player.x + facing * param.playerWidth * 0.5f,
			player.y + param.playerHeight * ASTEROID_MUZZLE_HEIGHT,
			0.0f);
		asteroid.Fire(param, muzzle, facing);
	}

	asteroid.Update(param,
		[this](const VECTOR& pos, float radius) { return HitByAsteroid(pos, radius); },
		viewHalfW);
}

bool StaffRollStage::HitByAsteroid(const VECTOR& pos, float radius)
{
	for (LetterBlock& block : blocks) {
		if (!block.IsSolid()) { continue; }

		// 床の中に隠れているブロックと、画面の上へ抜けたブロックには当てない
		if (block.Top(scroll) < floorY || block.Bottom(scroll) > viewHalfH) { continue; }

		// 弾を、半径を半分の幅とする四角として調べる
		if (pos.x + radius <= block.Left() || pos.x - radius >= block.Right()) { continue; }
		if (pos.y + radius <= block.Bottom(scroll) || pos.y - radius >= block.Top(scroll)) { continue; }

		// 跳ね上がり中のブロックに当たった時も、弾は消える(Hit は何もしない)
		block.Hit();
		return true;
	}
	return false;
}

void StaffRollStage::SpawnFragments(const LetterBlock& block)
{
	const int n = param.division;
	const float size = block.GetSize();
	const float sub = size / n;

	const UVRect& uv = block.GetUV();
	const float du = (uv.u1 - uv.u0) / n;
	const float dv = (uv.v1 - uv.v0) / n;

	const float left = block.GetX() - size * 0.5f;
	const float top = block.GetY(scroll) + size * 0.5f;

	for (int iy = 0; iy < n; iy++) {
		for (int ix = 0; ix < n; ix++) {
			BlockFragment f;

			// 元のブロックの、その部分の位置と大きさ(隙間が見えるよう少しだけ小さくする)
			f.pos = VGet(left + (ix + 0.5f) * sub, top - (iy + 0.5f) * sub, 0.0f);
			f.half = VGet(sub * 0.5f * 0.95f, sub * 0.5f * 0.95f, block.GetDepth() * 0.5f);

			// 元の文字の、その部分の範囲(テクスチャの v は下向きなので、上の段 = iy が小さい)
			f.uv = { uv.u0 + ix * du, uv.v0 + iy * dv, uv.u0 + (ix + 1) * du, uv.v0 + (iy + 1) * dv };
			f.color = block.GetColor();

			// 外側の破片ほど外へ飛ばす(-1 ～ 1)
			const float side = ((ix + 0.5f) / n - 0.5f) * 2.0f;
			const float r = param.fragmentRandom;
			f.vel = VGet(
				side * param.fragmentSide + RandF(-r, r),
				RandF(param.fragmentUpMin, param.fragmentUpMax),
				-RandF(0.0f, r));	// 少しカメラ側へ飛ばすと、立体的に見える

			// 3軸それぞれ、ランダムな向きと速さで回す
			const auto randRot = [&]() {
				return Deg2Rad(RandF(param.fragmentRotMin, param.fragmentRotMax)) * RandSign();
				};
			f.angleSpeed = VGet(randRot(), randRot(), randRot());

			f.life = param.fragmentLife;

			fragments.Spawn(f);
		}
	}
}

void StaffRollStage::UpdateShake(void)
{
	if (shakeTimer <= 0) {
		shakeX = 0.0f;
		shakeY = 0.0f;
		return;
	}

	// 残り時間に合わせて、だんだん弱くする
	shakeTimer--;
	const float power = param.shakeStrength * shakeTimer / (std::max)(1, param.shakeTime);
	shakeX = RandF(-power, power);
	shakeY = RandF(-power, power);
}

bool StaffRollStage::IsSolidNow(const LetterBlock& block) const
{
	if (!block.IsSolid()) { return false; }

	// 画面の上の方まで上がったブロックは足場から外す
	// (乗ったまま上がり続けると、画面の上端とブロックの間にキャラが挟まってしまうため)
	if (block.Top(scroll) + param.playerHeight > viewHalfH) { return false; }

	return true;
}

bool StaffRollStage::IsStandingOn(const LetterBlock& block) const
{
	const float halfW = param.playerWidth * 0.5f;

	// 横は重なっていて、足元がブロックの上端とほぼ同じ高さ
	return player.x + halfW > block.Left() + OVERLAP_EPS
		&& player.x - halfW < block.Right() - OVERLAP_EPS
		&& std::fabs(player.y - block.Top(scroll)) <= STAND_EPS;
}

bool StaffRollStage::IsOverlap(const LetterBlock& block) const
{
	const float halfW = param.playerWidth * 0.5f;

	return player.x + halfW > block.Left() + OVERLAP_EPS
		&& player.x - halfW < block.Right() - OVERLAP_EPS
		&& player.y + param.playerHeight > block.Bottom(scroll) + OVERLAP_EPS
		&& player.y < block.Top(scroll) - OVERLAP_EPS;
}

void StaffRollStage::Draw(void)
{
	// カメラ(-Z 側から真っすぐ見る。画面揺れの分だけずらす)
	SetupCamera_Perspective(Deg2Rad(param.cameraFov));
	SetCameraNearFar(CAMERA_NEAR, param.cameraDistance * 3.0f);
	SetCameraPositionAndTarget_UpVecY(
		VGet(shakeX, shakeY, -param.cameraDistance),
		VGet(shakeX, shakeY, 0.0f));

	SetUseZBuffer3D(TRUE);
	SetWriteZBuffer3D(TRUE);

	// ブロック・破片・床は、面ごとの明るさを自分で付けているので、ライティングを切る
	SetUseLighting(FALSE);

	// 床(下から上がってくるブロックは、床の中から出てくるように見える)
	DrawCube3D(
		VGet(-viewHalfW * 2.0f, floorY - viewHalfH, -param.cameraDistance * 0.1f),
		VGet(viewHalfW * 2.0f, floorY, param.cameraDistance * 0.2f),
		FLOOR_COLOR, 0, TRUE);

	// 画面に映っているブロックだけ描く
	for (const LetterBlock& block : blocks) {
		if (block.Top(scroll) < floorY) { continue; }
		if (block.Bottom(scroll) > viewHalfH + block.GetSize()) { continue; }
		block.Draw(scroll, atlas.GetHandle());
	}

	// 破片(消える前に薄くするので、アルファブレンドにする)
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);
	fragments.Draw(atlas.GetHandle(), param.fragmentFade);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

	SetUseLighting(TRUE);

	asteroid.Draw();

	player.Draw();

	SetUseZBuffer3D(FALSE);
	SetWriteZBuffer3D(FALSE);
}

void StaffRollStage::Release(void)
{
	player.Release();
	asteroid.Release();
	atlas.Release();
	blocks.clear();
	fragments.Clear();
}

bool StaffRollStage::IsFinished(void) const
{
	return lastBottom + scroll > viewHalfH;
}
