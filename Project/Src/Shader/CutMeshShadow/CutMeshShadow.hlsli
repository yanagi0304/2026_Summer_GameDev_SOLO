// 切れるメッシュ(ビルなど)を、影を受けて描くシェーダーで、頂点からピクセルへ渡す値
struct CutMeshShadowVSOutput
{
    // 画面上の位置
    float4 svPos     : SV_POSITION;
    // テクスチャ座標
    float2 uv        : TEXCOORD0;
    // カメラから見た位置
    float3 vwPos     : TEXCOORD1;
    // カメラから見た法線
    float3 normal    : TEXCOORD2;
    // 頂点の色
    float4 diffuse   : COLOR0;
    // シャドウマップの中での位置
    float4 shadowPos : TEXCOORD3;
};