// ベイルアウトの煙の頂点シェーダー
// 球のポリゴンをノイズで膨らませて、もこもこした立体の煙にする
// 球の位置と大きさもここで計算するので、CPU側は経過フレームを渡すだけ
#include "../Common/Vertex/VertexInputType.hlsli"

// VERTEX3DSHADER を入力とする
#define VERTEX_INPUT DX_VERTEX3DSHADER

#include "../Common/Vertex/VertexShader3DHeader.hlsli"
#include "BailOutSmoke.hlsli"

// 最初は速く、だんだんゆっくり
float EaseOut(float t)
{
    float r = 1.0f - saturate(t);
    return 1.0f - r * r * r;
}

BailOutSmokeVSOutput main(VS_INPUT input)
{
    BailOutSmokeVSOutput output = (BailOutSmokeVSOutput) 0;

    // 頂点に仕込んである値を取り出す
    // 球の中心から見た頂点の向き
    float3 dir = input.Normal;
    // 球が広がっていく向き
    float3 moveDir = input.Tangent;
    // 広がる距離 / 大きさ(直径) / 1フレームに浮かぶ高さ
    float distance = input.Binormal.x;
    float size = input.Binormal.y;
    float rise = input.Binormal.z;
    // 出るまでの遅れ / 暗さ / 乱数
    float delay = input.TexCoords0.x;
    float shade = input.TexCoords0.y;
    float seed = input.TexCoords1.x;

    float t = max(g_frame - delay, 0.0f);

    // 球の中心
    float3 center = g_origin + moveDir * (distance * EaseOut(t / 30.0f));
    center.y += 60.0f + rise * t;

    // 球の半径(一気にふくらみ、消える時は少し縮む)。出る前は大きさ0
    float radius = size * 0.46f * (0.35f + 0.65f * EaseOut(t / 18.0f)) + t * 0.25f;
    radius *= (1.0f - 0.25f * g_fade) * step(delay, g_frame);

    // でこぼこは時間でゆっくり動かす
    float3 offset = float3(seed * 31.0f, seed * 17.0f + g_frame * 0.012f, seed * 53.0f);
    float lump = Lump(dir, offset);

    float3 normal = LumpNormal(dir, offset, lump);

    float3 worldPos = center + dir * (lump * radius);

    float3 viewPos = mul(float4(worldPos, 1.0f), g_base.viewMatrix);

    output.svPos = mul(float4(viewPos, 1.0f), g_base.projectionMatrix);
    output.normal = normal;
    output.noisePos = dir * 3.0f + offset;
    output.params = float2(shade, viewPos.z);

    return output;
}
