// ベイルアウトの煙のピクセルシェーダー
// アニメ風に、明るい面と影の面をはっきり塗り分ける
#include "BailOutSmoke.hlsli"

float4 main(BailOutSmokeVSOutput input) : SV_TARGET
{
    float noise = Noise3(input.noisePos);

    // 消える時は、半透明にせず虫食いに削る(立体のまま消える)
    clip(noise - g_fade * 1.05f);
    // カメラに近すぎる部分は削って、画面が煙でふさがらないようにする
    clip(input.params.y - 130.0f - noise * 120.0f);

    float3 normal = normalize(input.normal);
    // 光は斜め上から
    float diffuse = dot(normal, normalize(float3(0.35f, 0.85f, -0.40f)));

    // 白からクリーム色へ
    float3 lightColor = lerp(float3(1.0f, 1.0f, 1.0f), float3(1.0f, 0.93f, 0.76f), g_warm);
    float3 shadowColor = lerp(float3(0.92f, 0.94f, 0.98f), float3(0.80f, 0.70f, 0.56f), g_warm);

    // 影 → 明るい面 → 一番明るい面 の3段階
    float3 color = lerp(shadowColor, lightColor, smoothstep(-0.10f, 0.05f, diffuse));
    color = lerp(color, float3(1.0f, 0.99f, 0.94f), smoothstep(0.60f, 0.70f, diffuse) * 0.7f);

    color *= 1.0f - 0.10f * input.params.x * g_warm;

    return float4(color, 1.0f);
}
