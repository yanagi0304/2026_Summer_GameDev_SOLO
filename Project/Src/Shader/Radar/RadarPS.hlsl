#include "../PostEffect/PostEffectHeader.hlsli"

// Radar.cpp の RadarConstant と並びを一致させること
cbuffer RadarBuffer : register(b4)
{
    float g_radius;     // 円の半径(ピクセル)
    float g_sweepAngle; // 走査線の角度(真上が0、時計回り)
    float2 g_padding;
}

static const float TWO_PI = 6.2831853f;

// 線の色、下地の色、走査の色
static const float3 LINE_COLOR = float3(0.40f, 0.95f, 0.88f);
static const float3 BASE_COLOR = float3(0.02f, 0.22f, 0.25f);
static const float3 SWEEP_COLOR = float3(0.10f, 0.80f, 0.70f);

// 走査線の後ろに残る光の長さ(ラジアン)
static const float SWEEP_LENGTH = 1.2f;

// 線からの距離(ピクセル)を、線の濃さにする
float Stroke(float dist, float halfWidth)
{
    return 1.0f - smoothstep(halfWidth - 0.5f, halfWidth + 0.5f, abs(dist));
}

// 等間隔の目盛り(外周の内側に引く)
float Ticks(float angle, float r, float interval, float inner, float outer)
{
    // 一番近い目盛りまでの円周方向の距離
    float diff = (frac(angle / interval + 0.5f) - 0.5f) * interval;
    return Stroke(diff * r, 0.8f) * step(inner, r) * step(r, outer);
}

float4 main(PS_INPUT input) : SV_TARGET
{
    // 中心からの位置(ピクセル)
    float2 p = (input.uv * 2.0f - 1.0f) * g_radius;
    float r = length(p);

    // 真上が0、時計回りの角度(中心ではatan2が不定になるため避ける)
    float angle = (r > 0.001f) ? atan2(p.x, -p.y) : 0.0f;

    // 円の外は透明
    float disc = 1.0f - smoothstep(g_radius - 2.0f, g_radius - 1.0f, r);

    // 外周
    float lines = Stroke(r - (g_radius - 4.0f), 2.0f);

    // 内側の円(外側は実線、内側は破線)
    lines = max(lines, Stroke(r - g_radius * 0.90f, 0.7f) * 0.6f);
    lines = max(lines, Stroke(r - g_radius * 0.66f, 1.0f) * 0.6f);
    float dash = step(frac(angle / TWO_PI * 48.0f), 0.6f);
    lines = max(lines, Stroke(r - g_radius * 0.33f, 1.0f) * dash * 0.7f);

    // 目盛り(6度ごとに短く、30度ごとに長く)
    lines = max(lines, Ticks(angle, r, TWO_PI / 60.0f, g_radius * 0.86f, g_radius * 0.90f) * 0.7f);
    lines = max(lines, Ticks(angle, r, TWO_PI / 12.0f, g_radius * 0.80f, g_radius * 0.90f) * 0.9f);

    // 走査線の後ろに残る光(走査線が通ってからの角度で薄くする)
    float behind = frac((g_sweepAngle - angle) / TWO_PI) * TWO_PI;
    float trail = saturate(1.0f - behind / SWEEP_LENGTH);
    trail *= trail;

    // 走査線
    float2 dir = float2(sin(g_sweepAngle), -cos(g_sweepAngle));
    float beam = Stroke(p.x * dir.y - p.y * dir.x, 1.0f) * step(0.0f, dot(p, dir));
    lines = max(lines, beam * 0.9f);

    float3 color = lerp(BASE_COLOR, SWEEP_COLOR, trail * 0.8f);
    float alpha = lerp(0.50f, 0.75f, trail);

    color = lerp(color, LINE_COLOR, lines);
    alpha = lerp(alpha, 0.95f, lines);

    return float4(color, alpha * disc);
}
