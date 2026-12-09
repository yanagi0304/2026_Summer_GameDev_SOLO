// ベイルアウトの煙で、頂点シェーダーとピクセルシェーダーが共通で使う定義
#include "../Common/SmokeLump.hlsli"

// 定数バッファ(b4)。BailOut.cppのSmokeParamと同じ並び
cbuffer BailOutSmokeParameter : register(b4)
{
    // 撃破されたキャラの足元(ワールド座標)
    float3 g_origin;
    // 弾けてからのフレーム数
    float g_frame;

    // 消え具合(0=そのまま 1=全部消える)
    float g_fade;
    // 白からクリーム色への変化(0=白 1=クリーム色)
    float g_warm;
    float2 g_padding;
};

// 頂点シェーダーからピクセルシェーダーへ渡す値
struct BailOutSmokeVSOutput
{
    // 画面上の位置
    float4 svPos : SV_POSITION;
    // ワールド座標系の法線
    float3 normal : TEXCOORD0;
    // 虫食いに消すためのノイズの座標
    float3 noisePos : TEXCOORD1;
    // x:粒ごとの暗さ(0〜1) y:カメラからの奥行き
    float2 params : TEXCOORD2;
};

