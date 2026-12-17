// 切れるメッシュ(ビルなど)を、影を受けて描くピクセルシェーダー
// 明るさはDXライブラリの普段の描画(DrawPolygon3D)に合わせ、太陽の光だけを影で消す
#include "CutMeshShadow.hlsli"

#define PS_INPUT CutMeshShadowVSOutput

#include "../Common/Pixel/PixelShader3DHeader.hlsli"

// 影の判定をずらす量(自分の面が自分の影に入って縞になるのを防ぐ)
static const float SHADOW_BIAS = 0.002f;

// SetUseShadowMap のスロット0のシャドウマップ(DXライブラリが入れてくれる)
SamplerState shadowMapSampler : register(s8);
Texture2D shadowMapTexture : register(t8);

// 影の中なら0、日なたなら1
float CalcShadow(float4 shadowPos)
{
    if (abs(shadowPos.w) < 1.0e-6f) { return 1.0f; }

    float3 p = shadowPos.xyz / shadowPos.w;
    float2 uv = float2(p.x * 0.5f + 0.5f, -p.y * 0.5f + 0.5f);

    // 影を作った範囲の外は、日なたにする
    if (any(uv < 0.0f) || any(uv > 1.0f)) { return 1.0f; }

    float mapDepth = shadowMapTexture.Sample(shadowMapSampler, uv).r;
    return (p.z - SHADOW_BIAS > mapDepth) ? 0.0f : 1.0f;
}

float4 main(PS_INPUT input) : SV_TARGET
{
    float4 tex = diffuseMapTexture.Sample(diffuseMapSampler, input.uv);
    float3 n = normalize(input.normal);
    float shadow = CalcShadow(input.shadowPos);

    // 環境光(マテリアルと全体の環境光)と、ライトごとの光
    float3 ambient = g_common.material.ambientEmissive.rgb;
    float3 diffuse = 0.0f;

    [unroll]
    for (int i = 0; i < DX_D3D11_COMMON_CONST_LIGHT_NUM; ++i)
    {
        Light l = g_common.light[i];
        if (l.type == 0) { continue; }

        ambient += l.ambient.rgb;

        // 影は太陽(0番目のライト=メインライト)だけに付ける
        float lit = (i == 0) ? shadow : 1.0f;
        diffuse += l.diffuse * max(dot(n, -normalize(l.direction)), 0.0f) * lit;
    }

    float3 color = tex.rgb * (ambient + diffuse * input.diffuse.rgb);

    // フォグ
    float fog = saturate(g_common.fog.linearAdd + input.vwPos.z * g_common.fog.linearDiv);
    color = lerp(g_common.fog.color.rgb, color, fog);

    return float4(color, tex.a * input.diffuse.a);
}