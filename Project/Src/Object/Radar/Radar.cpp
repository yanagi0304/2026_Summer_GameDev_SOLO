#include "Radar.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "../../pch.h"

#include "../../Manager/Camera/CurrentCamera.h"
#include "../../Manager/Font/FontManager.h"
#include "../../Manager/Shader/ShaderResourceManager.h"
#include "../../Manager/TimeScale/TimeScale.h"

namespace
{
	// 定数バッファのレジスタ番号
	constexpr int CONSTANT_REGISTER = 4;

	constexpr float TWO_PI = DX_PI_F * 2.0f;

	// RadarPS.hlsl の cbuffer と並びを一致させること
	struct RadarConstant
	{
		float radius;
		float sweepAngle;
		float padding[2];
	};
}

Radar::Radar(const Vector3* centerPos, TargetSource source) :
	centerPos(centerPos),
	source(std::move(source)),
	targets(),
	forward(0.0f, 0.0f, 1.0f),
	sweepAngle(0.0f),
	pixelShaderHandle(-1),
	constantBufferHandle(-1)
{
	SetDrawType(ACTOR_DRAW_TYPE::Ui);
}

void Radar::SubInit(void)
{
	ShaderResourceManager& manager = ShaderResourceManager::GetIns();

	manager.CreatePixelShader(PIXEL_SHADER_TYPE::Radar);
	pixelShaderHandle = manager.GetPixelShader(PIXEL_SHADER_TYPE::Radar);

	if (constantBufferHandle == -1) { constantBufferHandle = CreateShaderConstantBuffer(sizeof(RadarConstant)); }
}

void Radar::SubUpdate(void)
{
	sweepAngle += TWO_PI / (SWEEP_SECONDS * 60.0f) * TimeScale::Get();
	sweepAngle = std::fmod(sweepAngle, TWO_PI);
}

void Radar::SubDraw(void)
{
	UpdateForward();

	// 現在の描画設定を保存
	int blendMode = DX_BLENDMODE_NOBLEND;
	int blendParam = 0;
	GetDrawBlendMode(&blendMode, &blendParam);

	DrawDisc();

	// 敵
	targets.clear();
	if (source) { source(targets); }
	for (const RadarTarget& target : targets) { DrawTarget(target); }

	// 自分(上向きの三角)
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);
	DrawTriangleAA(
		CENTER_X, CENTER_Y - 7.0f,
		CENTER_X + 5.0f, CENTER_Y + 5.0f,
		CENTER_X - 5.0f, CENTER_Y + 5.0f,
		GetColor(255, 255, 255), TRUE
	);

	SetDrawBlendMode(blendMode, blendParam);
}

void Radar::SubRelease(void)
{
	if (constantBufferHandle != -1) {
		DeleteShaderConstantBuffer(constantBufferHandle);
		constantBufferHandle = -1;
	}

	// シェーダーはShaderResourceManagerが解放する
	pixelShaderHandle = -1;
}

void Radar::DrawDisc(void)
{
	RadarConstant* data = static_cast<RadarConstant*>(GetBufferShaderConstantBuffer(constantBufferHandle));
	if (data == nullptr || pixelShaderHandle == -1) { return; }

	*data = { RADIUS, sweepAngle, { 0.0f, 0.0f } };
	UpdateShaderConstantBuffer(constantBufferHandle);

	// 左上、右上、左下、右下
	VERTEX2DSHADER vertex[4]{};
	for (int i = 0; i < 4; i++) {
		const float u = static_cast<float>(i % 2);
		const float v = static_cast<float>(i / 2);

		vertex[i].pos = VGet(CENTER_X + (u * 2.0f - 1.0f) * RADIUS, CENTER_Y + (v * 2.0f - 1.0f) * RADIUS, 0.0f);
		vertex[i].rhw = 1.0f;
		vertex[i].dif = GetColorU8(255, 255, 255, 255);
		vertex[i].u = u;
		vertex[i].v = v;
	}

	unsigned short index[6]{ 0, 1, 2, 1, 3, 2 };

	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);
	SetUsePixelShader(pixelShaderHandle);
	SetShaderConstantBuffer(constantBufferHandle, DX_SHADERTYPE_PIXEL, CONSTANT_REGISTER);

	DrawPolygonIndexed2DToShader(vertex, 4, index, 2);

	SetShaderConstantBuffer(-1, DX_SHADERTYPE_PIXEL, CONSTANT_REGISTER);
	SetUsePixelShader(-1);
}

void Radar::DrawTarget(const RadarTarget& target)
{
	// カメラの正面を上、右を右とした位置(cm)にする
	const float dx = target.pos.x - centerPos->x;
	const float dz = target.pos.z - centerPos->z;
	const float right = dx * forward.z - dz * forward.x;
	const float front = dx * forward.x + dz * forward.z;

	// 画面上のずれ(ピクセル。画面は下が正)
	float offsetX = right * BLIP_AREA_RADIUS / RANGE;
	float offsetY = -front * BLIP_AREA_RADIUS / RANGE;

	// 範囲外の敵は、方向が分かるようにふちで止める
	const float length = std::sqrt(offsetX * offsetX + offsetY * offsetY);
	const bool isOutside = length > BLIP_AREA_RADIUS;
	if (isOutside) {
		offsetX *= BLIP_AREA_RADIUS / length;
		offsetY *= BLIP_AREA_RADIUS / length;
	}

	// 走査線が通ってから時間が経つほど薄くする
	const float angle = std::atan2(offsetX, -offsetY);
	float age = (sweepAngle - angle) / TWO_PI;
	age -= std::floor(age);
	const float alpha = BLIP_ALPHA_MAX + (BLIP_ALPHA_MIN - BLIP_ALPHA_MAX) * age;

	const float x = CENTER_X + offsetX;
	const float y = CENTER_Y + offsetY;
	const unsigned int color = GetColor(255, 90, 95);

	SetDrawBlendMode(DX_BLENDMODE_ALPHA, static_cast<int>(alpha));

	// 範囲外の敵は、小さい点だけにする
	if (isOutside) {
		DrawCircleAA(x, y, BLIP_RADIUS * 0.6f, 24, color, TRUE);
		return;
	}

	DrawCircleAA(x, y, BLIP_RADIUS + 1.0f, 24, GetColor(255, 200, 200), TRUE);
	DrawCircleAA(x, y, BLIP_RADIUS, 24, color, TRUE);

	// トリオンの残り
	const char* label = "HIGH";
	if (target.trionRatio < LOW_RATIO) { label = "LOW"; }
	else if (target.trionRatio < MID_RATIO) { label = "MID"; }

	// 円からはみ出しにくいよう、文字は円の中心側に出して線でつなぐ
	const int font = Font::GetIns().GetFont(FontKinds::Default20);
	const int width = GetDrawStringWidthToHandle(label, static_cast<int>(strlen(label)), font);
	const float sideX = (offsetX > 0.0f) ? -1.0f : 1.0f;
	const float sideY = (offsetY > 0.0f) ? -1.0f : 1.0f;
	const float lineX = x + sideX * 10.0f;
	const float lineY = y + sideY * 14.0f;

	DrawLineAA(x, y, lineX, lineY, color, 1.5f);

	const float textX = (sideX > 0.0f) ? lineX : lineX - width;
	DrawStringToHandle(static_cast<int>(textX), static_cast<int>(lineY) - 10, label, color, font);
}

void Radar::UpdateForward(void)
{
	Vector3 direction = CurrentCamera::Get().GetRotation().Rotate(Vector3(0.0f, 0.0f, 1.0f));
	direction.y = 0.0f;

	// 真上・真下を向いている間は、直前の向きを使う
	if (direction.LengthSq() > 1.0e-6f) { forward = direction.Normalized(); }
}
