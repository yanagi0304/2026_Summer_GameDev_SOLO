// 立体の煙で共通に使うノイズと、球のでこぼこ

float Hash3(float3 p)
{
    return frac(sin(dot(p, float3(127.1f, 311.7f, 74.7f))) * 43758.5453f);
}

// 3D Value Noise(0〜1)
float Noise3(float3 p)
{
    float3 i = floor(p);
    float3 f = frac(p);

    // 滑らかな補間
    f = f * f * (3.0f - 2.0f * f);

    float x00 = lerp(Hash3(i + float3(0.0f, 0.0f, 0.0f)), Hash3(i + float3(1.0f, 0.0f, 0.0f)), f.x);
    float x10 = lerp(Hash3(i + float3(0.0f, 1.0f, 0.0f)), Hash3(i + float3(1.0f, 1.0f, 0.0f)), f.x);
    float x01 = lerp(Hash3(i + float3(0.0f, 0.0f, 1.0f)), Hash3(i + float3(1.0f, 0.0f, 1.0f)), f.x);
    float x11 = lerp(Hash3(i + float3(0.0f, 1.0f, 1.0f)), Hash3(i + float3(1.0f, 1.0f, 1.0f)), f.x);

    return lerp(lerp(x00, x10, f.y), lerp(x01, x11, f.y), f.z);
}

// 球の向き dir での、半径の倍率(でこぼこ)
float Lump(float3 dir, float3 offset)
{
    // 0.5で折り返すと、丸いふくらみと細い溝ができて、雲らしくなる
    float big = abs(Noise3(dir * 2.2f + offset) * 2.0f - 1.0f);
    float small = abs(Noise3(dir * 4.6f + offset * 1.7f) * 2.0f - 1.0f);

    return 0.80f + big * 0.42f + small * 0.16f;
}

// でこぼこにした球の法線(隣の2点の位置から求める)
float3 LumpNormal(float3 dir, float3 offset, float lump)
{
    float3 helper = abs(dir.y) < 0.99f ? float3(0.0f, 1.0f, 0.0f) : float3(1.0f, 0.0f, 0.0f);
    float3 tangent = normalize(cross(helper, dir));
    float3 binormal = cross(dir, tangent);
    float3 dirA = normalize(dir + tangent * 0.08f);
    float3 dirB = normalize(dir + binormal * 0.08f);
    float3 point0 = dir * lump;
    float3 normal = normalize(cross(dirA * Lump(dirA, offset) - point0, dirB * Lump(dirB, offset) - point0));

    // 外向きにそろえる
    return dot(normal, dir) < 0.0f ? -normal : normal;
}
