#include "GlitchImageShader.h"

#include <algorithm>
#include <cmath>

#include "../../../pch.h"

#include "../../../Manager/Shader/ShaderResourceManager.h"

#include "../../../Manager/TimeScale/TimeScale.h"

namespace
{
	// 使用するレジスタ番号
	constexpr int CONSTANT_REGISTER = 4;

	// GlitchImagePS.hlsl の cbuffer と並びを一致させること
	struct GlitchConstant
	{
		float time;
		float strength;
		float seed;
		float lineHeight;

		float lineShift;
		float lineRate;
		float blockSize;
		float blockShift;

		float blockRate;
		float colorSplit;
		float flicker;
		float scanDark;
	};
}

GlitchImageShader::GlitchImageShader(const Param& param) :
	param(param),
	pixelShaderHandle(-1),
	constantBufferHandle(-1),
	time(0.0f),
	burstWait(0.0f),
	burstLeft(0.0f),
	burstStrength(0.0f),
	strength(0.0f),
	seed(0.0f)
{
}

void GlitchImageShader::Init(void)
{
	// シェーダーハンドル管理クラスを取得
	ShaderResourceManager& manager = ShaderResourceManager::GetIns();

	manager.CreatePixelShader(PIXEL_SHADER_TYPE::GlitchImage);
	pixelShaderHandle = manager.GetPixelShader(PIXEL_SHADER_TYPE::GlitchImage);

	if (constantBufferHandle == -1) { constantBufferHandle = CreateShaderConstantBuffer(sizeof(GlitchConstant)); }

	time = 0.0f;
	burstLeft = 0.0f;
	burstWait = RandRange(param.burstIntervalMin, param.burstIntervalMax);
	strength = param.baseStrength;
	seed = 0.0f;
}

void GlitchImageShader::Update(void)
{
	const float delta = TimeScale::Get() / 60.0f;
	time += delta;

	// 模様が切り替わったかどうか
	const float nextSeed = std::floor(time * param.seedRate);
	const bool seedChanged = nextSeed != seed;
	seed = nextSeed;

	if (burstLeft > 0.0f) {
		// 強いノイズの途中
		burstLeft -= delta;
		if (burstLeft <= 0.0f) {
			// 終わったら、次の強いノイズまでの時間を決める
			burstWait = RandRange(param.burstIntervalMin, param.burstIntervalMax);
			strength = param.baseStrength;
		}
		else if (seedChanged) {
			// 時々一瞬だけ弱くして、ガタガタした感じにする
			const bool gap = RandRange(0.0f, 1.0f) < param.burstGapRate;
			strength = gap ? param.baseStrength : burstStrength;
		}
	}
	else {
		// 強いノイズを待っている
		burstWait -= delta;
		if (burstWait <= 0.0f) {
			burstLeft = RandRange(param.burstTimeMin, param.burstTimeMax);
			burstStrength = RandRange(param.burstStrengthMin, param.burstStrengthMax);
			strength = burstStrength;
		}
		else {
			strength = param.baseStrength;
		}
	}
}

void GlitchImageShader::Release(void)
{
	if (constantBufferHandle != -1) {
		DeleteShaderConstantBuffer(constantBufferHandle);
		constantBufferHandle = -1;
	}

	// シェーダーはShaderResourceManagerが解放する
	pixelShaderHandle = -1;
}

void GlitchImageShader::DrawRota(int x, int y, float scale, float angle, int graphHandle)
{
	int width = 0;
	int height = 0;
	if (GetGraphSize(graphHandle, &width, &height) == -1) { return; }

	DrawQuad(
		static_cast<float>(x), static_cast<float>(y),
		width * scale, height * scale,
		angle, graphHandle
	);
}

void GlitchImageShader::DrawQuad(float centerX, float centerY, float width, float height, float angle, int graphHandle)
{
	// シェーダーが無い時は普通に描く
	if (pixelShaderHandle == -1 || constantBufferHandle == -1) {
		int graphWidth = 0;
		int graphHeight = 0;
		GetGraphSize(graphHandle, &graphWidth, &graphHeight);
		const float scale = graphWidth > 0 ? width / graphWidth : 1.0f;
		DrawRotaGraphF(centerX, centerY, scale, angle, graphHandle, true);
		return;
	}

	// 画像サイズとテクスチャサイズからUVの右下を求める
	int graphWidth = 0;
	int graphHeight = 0;
	if (GetGraphSize(graphHandle, &graphWidth, &graphHeight) == -1) { return; }

	int textureWidth = 0;
	int textureHeight = 0;
	if (GetGraphTextureSize(graphHandle, &textureWidth, &textureHeight) == -1) { return; }

	const float uMax = static_cast<float>(graphWidth) / textureWidth;
	const float vMax = static_cast<float>(graphHeight) / textureHeight;

	const float cosA = std::cos(angle);
	const float sinA = std::sin(angle);

	// 左上、右上、左下、右下
	VERTEX2DSHADER vertex[4]{};
	for (int i = 0; i < 4; i++) {
		const bool isRight = (i % 2) == 1;
		const bool isBottom = i >= 2;

		const float localX = (isRight ? 0.5f : -0.5f) * width;
		const float localY = (isBottom ? 0.5f : -0.5f) * height;

		vertex[i].pos.x = centerX + localX * cosA - localY * sinA;
		vertex[i].pos.y = centerY + localX * sinA + localY * cosA;
		vertex[i].pos.z = 0.0f;
		vertex[i].rhw = 1.0f;
		vertex[i].dif = GetColorU8(255, 255, 255, 255);
		vertex[i].u = isRight ? uMax : 0.0f;
		vertex[i].v = isBottom ? vMax : 0.0f;
		vertex[i].su = uMax;
		vertex[i].sv = vMax;
	}

	unsigned short index[6]{ 0, 1, 2, 1, 3, 2 };

	// 定数バッファに値を書き込む
	GlitchConstant* data = static_cast<GlitchConstant*>(GetBufferShaderConstantBuffer(constantBufferHandle));
	if (data == nullptr) { return; }
	*data = {
		time, std::clamp(strength, 0.0f, 1.0f), seed, param.lineHeight,
		param.lineShift, param.lineRate, param.blockSize, param.blockShift,
		param.blockRate, param.colorSplit, param.flicker, param.scanDark
	};
	UpdateShaderConstantBuffer(constantBufferHandle);

	// 現在の描画設定を保存
	int blendMode = DX_BLENDMODE_NOBLEND;
	int blendParam = 0;
	GetDrawBlendMode(&blendMode, &blendParam);

	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);
	SetUseTextureToShader(0, graphHandle);
	SetUsePixelShader(pixelShaderHandle);
	SetShaderConstantBuffer(constantBufferHandle, DX_SHADERTYPE_PIXEL, CONSTANT_REGISTER);

	DrawPolygonIndexed2DToShader(vertex, 4, index, 2);

	// 描画設定を戻す
	SetShaderConstantBuffer(-1, DX_SHADERTYPE_PIXEL, CONSTANT_REGISTER);
	SetUsePixelShader(-1);
	SetUseTextureToShader(0, -1);
	SetDrawBlendMode(blendMode, blendParam);
}

float GlitchImageShader::RandRange(float low, float high)
{
	constexpr int RAND_MAX_VALUE = 10000;
	const float rate = static_cast<float>(GetRand(RAND_MAX_VALUE)) / RAND_MAX_VALUE;
	return low + (high - low) * rate;
}
