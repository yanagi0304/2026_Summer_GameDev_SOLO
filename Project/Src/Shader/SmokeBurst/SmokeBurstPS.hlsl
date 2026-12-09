// 煙が弾ける演出のピクセルシェーダー
// テクスチャは使わず、明るい面と影の面をはっきり塗り分ける
#include "../Common/SmokeLump.hlsli"

// 見た目の調整用パラメータ(b4)
cbuffer SmokeBurstPSParameter : register(b4)
{
    // 明るい側の煙の色
    float4 g_lightColor;
    // 影側の煙の色
    float4 g_shadowColor;
};

// 頂点シェーダーからの入力
struct SmokeBurstPSInput
{
    // 画面上の位置
    float4 svPos : SV_POSITION;
    // ワールド座標系の法線
    float3 normal : TEXCOORD0;
    // 虫食いに消すためのノイズの座標
    float3 noisePos : TEXCOORD1;
    // x:消え具合(0〜1) y:明るさ z:カメラからの奥行き
    float3 params : TEXCOORD2;
};

float4 main(SmokeBurstPSInput input) : SV_TARGET
{
    float fade = input.params.x;
    float brightness = input.params.y;
    float noise = Noise3(input.noisePos);

    // 消える時は、虫食いに削る
    clip(noise - fade * 1.05f);
    // カメラに近すぎる部分は削って、画面が煙でふさがらないようにする
    clip(input.params.z - 100.0f - noise * 80.0f);

    // 光は斜め上から
    float diffuse = dot(normalize(input.normal), normalize(float3(0.35f, 0.85f, -0.40f)));

    // 影 → 明るい面 の塗り分け
    float3 color = lerp(g_shadowColor.rgb, g_lightColor.rgb, smoothstep(-0.10f, 0.05f, diffuse));

    return float4(color * brightness, 1.0f);
}
