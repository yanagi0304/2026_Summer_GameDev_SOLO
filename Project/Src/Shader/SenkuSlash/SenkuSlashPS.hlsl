// 旋空の斬撃エフェクトのピクセルシェーダー
// 加算合成で光らせるので、明るさを掛けた色をそのまま出す

// 頂点シェーダーからの入力
struct SenkuSlashPSInput
{
    // 画面上の位置
    float4 svPos : SV_POSITION;
    // 三日月なら(左右の位置, 縁からの位置)、火花なら板ポリ内の位置(-1〜1)
    float2 uv : TEXCOORD0;
    // rgb:色(明るさ込み) a:種類(0:三日月 1:火花)
    float4 color : TEXCOORD1;
    // x:年齢(0〜1) y:消え際の薄さ
    float4 extra : TEXCOORD2;
};

float4 main(SenkuSlashPSInput input) : SV_TARGET
{
    float3 color = input.color.rgb;

    // ---- にじみ: ふんわり広がる光 ----
    if (input.color.a > 1.5f)
    {
        float r = length(input.uv);
        clip(1.0f - r);

        float soft = pow(saturate(1.0f - r), 2.0f);
        return float4(color * soft, 1.0f);
    }

    // ---- 火花: 丸く光らせる ----
    if (input.color.a > 0.5f)
    {
        float r = length(input.uv);
        clip(1.0f - r);

        float glow = pow(saturate(1.0f - r), 2.0f);
        return float4(color * glow * 2.5f, 1.0f);
    }

    // ---- 三日月: 光の筋が走るように、明るさを揺らす ----
    float shimmer = 0.8f + 0.2f * sin(input.uv.x * 18.0f - input.extra.x * 60.0f);

    return float4(color * shimmer, 1.0f);
}
