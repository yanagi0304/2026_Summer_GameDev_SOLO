// 切れるメッシュ(ビルなど)を、影を受けて描く頂点シェーダー
// DrawPolygon3DToShader 系で描く(頂点は VERTEX3DSHADER、座標はアクターのローカル)
#include "../Common/Vertex/VertexInputType.hlsli"

#define VERTEX_INPUT DX_VERTEX3DSHADER

#include "../Common/Vertex/VertexShader3DHeader.hlsli"
#include "CutMeshShadow.hlsli"

// アクターのワールド行列(DXライブラリの MATRIX の4行をそのまま入れる)
cbuffer CutMeshShadowParam : register(b4)
{
    float4 g_world[4];
};

CutMeshShadowVSOutput main(VertexInput input)
{
    CutMeshShadowVSOutput output = (CutMeshShadowVSOutput)0;

    // ローカル -> ワールド
    float3 worldPos = input.pos.x * g_world[0].xyz + input.pos.y * g_world[1].xyz + input.pos.z * g_world[2].xyz + g_world[3].xyz;
    float3 worldNormal = input.Normal.x * g_world[0].xyz + input.Normal.y * g_world[1].xyz + input.Normal.z * g_world[2].xyz;

    // ワールド -> カメラ -> 画面
    float3 viewPos = mul(float4(worldPos, 1.0f), g_base.viewMatrix);
    output.svPos = mul(float4(viewPos, 1.0f), g_base.projectionMatrix);
    output.vwPos = viewPos;
    output.normal = mul(float4(worldNormal, 0.0f), g_base.viewMatrix);

    output.uv = input.TexCoords0;
    output.diffuse = input.diffuse;

    // シャドウマップの中での位置(SetUseShadowMap のスロット0の行列をDXライブラリが入れてくれる)
    float4 world4 = float4(worldPos, 1.0f);
    output.shadowPos.x = dot(world4, g_otherMatrix.shadowMapLightViewProjectionMatrix[0][0]);
    output.shadowPos.y = dot(world4, g_otherMatrix.shadowMapLightViewProjectionMatrix[0][1]);
    output.shadowPos.z = dot(world4, g_otherMatrix.shadowMapLightViewProjectionMatrix[0][2]);
    output.shadowPos.w = dot(world4, g_otherMatrix.shadowMapLightViewProjectionMatrix[0][3]);

    return output;
}