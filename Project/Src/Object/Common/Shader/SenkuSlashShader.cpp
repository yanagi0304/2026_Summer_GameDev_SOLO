#include "SenkuSlashShader.h"

#include "../../../pch.h"

#include "../../../Manager/Shader/ShaderResourceManager.h"

SenkuSlashShader::SenkuSlashShader(const State* state) :
	ShaderBase(),
	state(state),
	vertexConstantBuffer(-1)
{
}

// シェーダーの初期化
void SenkuSlashShader::Init(void)
{
	// シェーダーハンドル管理クラスを取得
	ShaderResourceManager& manager = ShaderResourceManager::GetIns();

	// シェーダーの生成
	manager.CreateVertexShader(VERTEX_SHADER_TYPE::SenkuSlash);
	manager.CreatePixelShader(PIXEL_SHADER_TYPE::SenkuSlash);

	// 使用するシェーダーを保持
	vertexShaderHandle = manager.GetVertexShader(VERTEX_SHADER_TYPE::SenkuSlash);
	pixelShaderHandle = manager.GetPixelShader(PIXEL_SHADER_TYPE::SenkuSlash);

	// 定数バッファの生成
	vertexConstantBuffer = CreateShaderConstantBuffer(sizeof(VertexParam));
}

// シェーダーを描画に適用
void SenkuSlashShader::Apply(void)
{
	// 通常のShaderを適用
	ShaderBase::Apply();

	if (vertexConstantBuffer < 0 || state == nullptr) { return; }

	VertexParam* buffer = static_cast<VertexParam*>(
		GetBufferShaderConstantBuffer(vertexConstantBuffer)
		);

	if (buffer != nullptr) {

		VertexParam param = {};

		// 斬撃の状態(位置・向き・時間)
		param.origin[0] = state->pos.x;
		param.origin[1] = state->pos.y;
		param.origin[2] = state->pos.z;
		param.age = state->age;

		param.forward[0] = state->forward.x;
		param.forward[1] = state->forward.y;
		param.forward[2] = state->forward.z;
		param.life = state->life;

		param.right[0] = state->right.x;
		param.right[1] = state->right.y;
		param.right[2] = state->right.z;

		// 見た目の調整値
		// 三日月の半幅
		param.halfWidth = 280.0f;
		// 三日月の厚み
		param.thick = 24.0f;

		param.speed = state->speed;
		param.hitAge = state->hitAge;

		// 出現して大きくなるまでの時間(秒)
		param.popTime = 4.0f / 60.0f;
		// 消える前に薄くなっていく時間(秒)
		param.fadeTime = 12.0f / 60.0f;
		// 残像1枚ごとの時間の間隔(秒)
		param.ghostSpacing = 4.0f / 60.0f;

		*buffer = param;

		// CPU側 → GPU側へ反映
		UpdateShaderConstantBuffer(vertexConstantBuffer);
	}

	// SenkuSlashVSのb4に設定
	SetShaderConstantBuffer(vertexConstantBuffer, DX_SHADERTYPE_VERTEX, 4);
}

// シェーダーの設定リセット
void SenkuSlashShader::ResetApply(void)
{
	// 定数バッファを解除
	SetShaderConstantBuffer(-1, DX_SHADERTYPE_VERTEX, 4);

	// Shader本体を解除
	ShaderBase::ResetApply();
}

// このシェーダーの終了判定
bool SenkuSlashShader::IsEnd(void) const
{
	return state != nullptr && state->age >= state->life;
}

// シェーダー固有リソースの解放
void SenkuSlashShader::Release(void)
{
	// 頂点シェーダー用の定数バッファ
	if (vertexConstantBuffer >= 0) {
		DeleteShaderConstantBuffer(vertexConstantBuffer);
		vertexConstantBuffer = -1;
	}

	// ShaderResourceManagerから借りているShaderハンドル自体はDeleteしない
	ShaderBase::Release();
}
