#include "../PostEffect/PostEffectHeader.hlsli"

// GlitchImageShader.cpp の GlitchConstant と並びを一致させること
cbuffer GlitchBuffer : register(b4)
{
    float g_time;        // 経過時間(秒)
    float g_strength;    // 今のノイズの強さ(0～1)
    float g_seed;        // ノイズの模様を切り替えるための数
    float g_lineHeight;  // 走査線1本の高さ(ピクセル)

    float g_lineShift;   // 走査線が横にずれる最大量(ピクセル)
    float g_lineRate;    // ずれる走査線の割合(強さ1のとき)
    float g_blockSize;   // ブロックの大きさ(ピクセル)
    float g_blockShift;  // ブロックがずれる最大量(ピクセル)

    float g_blockRate;   // ずれるブロックの割合(強さ1のとき)
    float g_colorSplit;  // 色ずれの最大量(ピクセル)
    float g_flicker;     // ちらつきの強さ
    float g_scanDark;    // 走査線の暗さ
}

// 画像の端より外は透明として扱う
float4 SampleImage(float2 uv, float2 uvMax)
{
    float2 inside = step(0.0f, uv) * step(uv, uvMax);
    return GetSceneColor(uv) * float4(1.0f, 1.0f, 1.0f, inside.x * inside.y);
}

float4 main(PS_INPUT input) : SV_TARGET
{
    // suv : 画像の右下にあたるUV
    float2 uvMax = input.suv;

    // 1ピクセルあたりのUV(ピクセルのずれをUVに変換する)
    float2 uvPerPixel = float2(abs(ddx(input.uv.x)), abs(ddy(input.uv.y)));

    float2 uv = input.uv;
    float s = g_strength;

    // ---- 走査線のずれ ----
    // 細い線ごとに、強いほど多くの線が横にずれる
    float row = floor(input.pos.y / max(g_lineHeight, 1.0f));
    float rowOn = step(1.0f - g_lineRate * s, Rand(float2(row, g_seed)));
    float rowShift = (Rand(float2(g_seed, row * 1.7f)) - 0.5f) * 2.0f * g_lineShift * s * rowOn;

    // 太い帯ごとのずれ(画像が大きく裂けたように見せる)
    float band = floor(input.pos.y / max(g_lineHeight * 8.0f, 1.0f));
    float bandOn = step(1.0f - 0.3f * s * s, Rand(float2(band + 13.0f, g_seed)));
    float bandShift = (Rand(float2(g_seed + 5.0f, band)) - 0.5f) * 3.0f * g_lineShift * s * bandOn;

    uv.x += (rowShift + bandShift) * uvPerPixel.x;

    // ---- ブロックノイズ ----
    // 横長のブロックごとに、ランダムな方向へずらす(強い時だけ目立つよう s*s にする)
    float2 blockSize = max(g_blockSize, 1.0f) * float2(2.0f, 0.5f);
    float2 block = floor(input.pos.xy / blockSize);
    float blockOn = step(1.0f - g_blockRate * s * s, Rand(block + g_seed * 0.37f));
    float2 blockOffset = float2(
        Rand(block.yx + g_seed) - 0.5f,
        (Rand(block + g_seed * 2.1f) - 0.5f) * 0.25f
    ) * 2.0f * g_blockShift;
    uv += blockOffset * uvPerPixel * blockOn;

    // ---- 色ずれ ----
    // 赤と青を左右にずらす(ブロックの所は大きめ)
    float split = g_colorSplit * s * (1.0f + blockOn);
    float2 splitUV = float2(split * uvPerPixel.x, 0.0f);
    float4 colR = SampleImage(uv + splitUV, uvMax);
    float4 colG = SampleImage(uv, uvMax);
    float4 colB = SampleImage(uv - splitUV, uvMax);

    // 透明な所の色が混ざらないよう、色に不透明度をかけてから合わせる
    float4 color;
    color.a = max(max(colR.a, colG.a), colB.a);
    color.rgb = float3(colR.r * colR.a, colG.g * colG.a, colB.b * colB.a) / max(color.a, 0.001f);

    // ブロックの一部は色の並びを入れ替える
    float swapOn = blockOn * step(0.6f, Rand(block * 1.3f + g_seed * 3.0f));
    color.rgb = lerp(color.rgb, color.gbr, swapOn);

    // ---- 走査線の暗さ ----
    float scan = 1.0f - g_scanDark * fmod(floor(input.pos.y), 2.0f);

    // ---- ちらつき ----
    float flick = 1.0f - g_flicker * s * Rand(float2(g_seed, 7.3f));

    color.rgb *= scan * flick;
    color.a *= lerp(1.0f, flick, 0.5f) * input.diffuse.a;

    return color;
}
