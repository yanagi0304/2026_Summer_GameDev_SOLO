// 旋空の斬撃エフェクトの頂点シェーダー
// 三日月型の斬撃(残像・外側の光・本体・芯)と火花の位置・大きさ・明るさを、すべてここで計算する
// CPU側は「斬撃の位置・向き・経過時間」を定数バッファで渡すだけ
#include "../Common/Vertex/VertexInputType.hlsli"

// DrawPolygonIndexed3DToShader に渡す VERTEX3DSHADER を入力とする
#define VERTEX_INPUT DX_VERTEX3DSHADER

#include "../Common/Vertex/VertexShader3DHeader.hlsli"

// 残像の数(SenkuSlash.h の GHOST_NUM と同じ値にする)
#define GHOST_NUM 7

// 帯に沿って並べる、にじみの光の数(SenkuSlash.h の BLOOM_NUM と同じ値にする)
#define BLOOM_NUM 9

// 斬撃ごとに変わるパラメータ(b4)
cbuffer SenkuSlashVSParameter : register(b4)
{
    // 斬撃の中心位置(ワールド座標)
    float3 g_origin;
    // 発生してからの経過時間(秒)
    float g_age;

    // 斬撃の進む向き(正規化済み)
    float3 g_forward;
    // 斬撃が消えるまでの時間(秒)
    float g_life;

    // 斬撃の左右方向(正規化済み)
    float3 g_right;
    // 三日月の半幅
    float g_halfWidth;

    // 三日月の厚み
    float g_thick;
    // 斬撃の速さ(1秒あたりの移動量)
    float g_speed;
    // 出現して大きくなるまでの時間(秒)
    float g_popTime;
    // 消える前に薄くなっていく時間(秒)
    float g_fadeTime;

    // 残像1枚ごとの時間の間隔(秒)
    float g_ghostSpacing;
    // 敵に当たってからの経過時間(秒)
    float g_hitAge;
    float2 g_padding;
};

// ピクセルシェーダーへ渡す値
struct SenkuSlashVSOutput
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

// 三日月の層ごとの見た目を決める
// layer: 0〜GHOST_NUM-1=残像 / GHOST_NUM=外側の光 / GHOST_NUM+1=本体 / GHOST_NUM+2=芯
void LayerParams(
    int layer,
    out float widthMul,
    out float thickMul,
    out float intensity,
    out float3 color,
    out float backSec)
{
    if (layer < GHOST_NUM)
    {
        // 古い残像ほど暗く、細く、短くする
        float rate = 1.0f - (layer + 1.0f) / (GHOST_NUM + 1.0f);
        widthMul = 0.7f + 0.3f * rate;
        thickMul = rate;
        intensity = 0.8f * rate;
        color = float3(1.0f, 0.42f, 0.2f);
        backSec = (layer + 1.0f) * g_ghostSpacing;
    }
    else if (layer == GHOST_NUM)
    {
        // 外側のぼんやりした光
        widthMul = 1.25f;
        thickMul = 3.4f;
        intensity = 1.2f;
        color = float3(1.0f, 0.5f, 0.08f);
        backSec = 0.0f;
    }
    else if (layer == GHOST_NUM + 1)
    {
        // 本体(シアン)
        widthMul = 1.0f;
        thickMul = 1.0f;
        intensity = 1.0f;
        color = float3(1.0f, 0.85f, 0.25f);
        backSec = 0.0f;
    }
    else
    {
        // 芯(白)
        widthMul = 0.97f;
        thickMul = 0.35f;
        intensity = 1.0f;
        color = float3(1.0f, 1.0f, 0.88f);
        backSec = 0.0f;
    }
}

SenkuSlashVSOutput main(VS_INPUT input)
{
    SenkuSlashVSOutput output = (SenkuSlashVSOutput) 0;

    // 頂点に仕込んである値を取り出す
    // 種類(0:三日月 1:火花)
    float kind = input.Tangent.x;
    // 板ポリの角(火花用)
    float2 corner = input.TexCoords0;

    // 時間による変化
    // 出現直後は小さく始めて、勢いよく広がる
    float pop01 = saturate(g_age / max(g_popTime, 0.001f));
    float ease = 1.0f - pow(1.0f - pop01, 3.0f);
    float scale = 0.3f + 0.7f * ease;
    // 消える前は薄くする
    float fade = saturate((g_life - g_age) / max(g_fadeTime, 0.001f));
    // 出現した瞬間だけ強く光らせる
    float flash = 1.0f + 2.5f * (1.0f - pop01);
    // 敵に当たった直後だけ強く弾ける(0〜1)
    float hit = 1.0f - saturate(g_hitAge / 0.35f);
    hit = hit * hit;

    // 斬撃の座標系
    float3 fwd = normalize(g_forward);
    float3 right = normalize(g_right);
    float3 up = cross(fwd, right);

    float hw = g_halfWidth * scale;

    float3 worldPos = g_origin;
    float3 color = float3(0.0f, 0.0f, 0.0f);
    float size = 0.0f;
    // 帯の厚み(画面上で、帯と垂直な方向へ広げる)
    float viewThick = 0.0f;

    if (kind < 0.5f)
    {
        // ---- 三日月 ----
        int layer = (int) (input.Tangent.y + 0.5f);
        // 左(-1)〜右(1)の位置
        float t = input.Normal.x;
        // 前縁(1)・中心(0)・後縁(-0.5)
        float rowFactor = input.Tangent.z;
        // 縁は暗く、中心は明るくするための値
        float bright = input.Binormal.x;

        float widthMul;
        float thickMul;
        float intensity;
        float3 layerColor;
        float backSec;
        LayerParams(layer, widthMul, thickMul, intensity, layerColor, backSec);

        // 端に行くほどsが0に近づき、先が細くなる
        float s = 1.0f - t * t;

        // 残像は、通ってきた道の後ろに置く(発射直後は進んだ距離までに抑える)
        float back = g_speed * min(backSec, g_age);
        float3 center = g_origin - fwd * back;

        // 中心線は、進行方向へ膨らむ弧にする
        float w = hw * widthMul;
        float3 c = center + right * (t * w) + fwd * (w * 0.1f * (s - 0.33f));
        float th = g_thick * scale * thickMul * pow(max(s, 0.0f), 0.4f);

        // 厚みはここでは足さず、あとで画面上の向きに合わせて足す
        worldPos = c;
        viewThick = th * rowFactor;
        color = layerColor * (intensity * bright * fade * flash);

        output.uv = float2(t, rowFactor);
    }
    else if (kind < 1.5f)
    {
        // ---- 火花 ----
        // 粒ごとの乱数
        float r1 = input.Normal.x;
        float r2 = input.Normal.y;
        float r3 = input.Normal.z;
        float r4 = input.Binormal.x;

        // 粒が生まれてから消えるまでを繰り返す(0〜1)
        float rate = 1.5f + 2.0f * r4;
        float ph = frac(g_age * rate + r1 * 7.0f);

        // 三日月のどこに出るか
        float t = r1 * 2.0f - 1.0f;
        float s = 1.0f - t * t;

        // 通ってきた道のどこに出るか
        float back = min(r2 * 220.0f, g_speed * g_age);
        float3 center = g_origin - fwd * back;

        worldPos = center
            + right * (t * hw)
            + fwd * (hw * 0.1f * (s - 0.33f))
            + up * ((r3 - 0.5f) * 60.0f * scale);

        // 外側へ少し流れる
        worldPos += (right * t + up * (r3 - 0.5f) * 2.0f) * (ph * (50.0f + 400.0f * hit));

        // 大きさ(だんだん小さく)と明るさ(だんだん暗く)
        size = lerp(6.0f, 1.0f, ph) * scale * (0.6f + r4) * (1.0f + 1.2f * hit);
        color = float3(1.0f, 0.6f, 0.15f) * ((1.0f - ph) * fade * flash * (1.0f + 3.0f * hit));

        output.uv = corner;
    }
    else
    {
        // ---- にじみの光(橙とピンク) ----
        // 発射の直後だけ強く出る分(すぐに消える)
        float burst = 1.0f - saturate(g_age / 0.25f);
        burst = burst * burst;
        // 当たった瞬間も、発射のときと同じように弾ける
        burst = max(burst, hit);

        if (kind < 2.5f)
        {
            // 帯に沿って並べた光(帯がふんわり光って見えるようにする)
            float idx = input.Tangent.y;
            float t = lerp(-0.85f, 0.85f, idx / (BLOOM_NUM - 1.0f));
            float mid = 1.0f - t * t;

            worldPos = g_origin + right * (t * hw);
            size = (90.0f + 70.0f * mid) * scale;
            color = float3(1.0f, 0.45f, 0.28f) * (mid * (0.32f * fade + 0.5f * burst));
        }
        else
        {
            // 中心の白く熱い光。発射の瞬間だけ、画面いっぱいに広がる
            worldPos = g_origin;
            size = (150.0f + 650.0f * burst) * scale;
            float3 hot = lerp(float3(1.0f, 0.92f, 0.6f), float3(1.0f, 0.4f, 0.35f), burst);
            color = hot * (0.7f * fade + 0.6f * burst);
        }

        output.uv = corner;
    }

    // カメラ空間へ移し、火花だけ板ポリとして広げる(三日月はsize=0で広がらない)
    float3 viewPos = mul(float4(worldPos, 1.0f), g_base.viewMatrix);
    viewPos.xy += corner * size;

    // 帯の厚みを、画面上で帯と垂直な向きに足す(どこから見ても薄くならない)
    float3 lineDir = mul(float4(right, 0.0f), g_base.viewMatrix);
    float lineLen = length(lineDir.xy);
    float2 perp = lineLen > 0.001f ? float2(-lineDir.y, lineDir.x) / lineLen : float2(0.0f, 1.0f);
    viewPos.xy += perp * viewThick;

    output.svPos = mul(float4(viewPos, 1.0f), g_base.projectionMatrix);
    output.color = float4(color, kind);
    output.extra = float4(saturate(g_age / max(g_life, 0.001f)), fade, 0.0f, 0.0f);

    return output;
}
