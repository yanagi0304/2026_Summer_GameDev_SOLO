#pragma once

// 頂点シェーダーの種類
enum class VERTEX_SHADER_TYPE
{
    // デフォルト
    Default1Frame,
    Default4Frame,
    Default8Frame,
    DefaultNMap1Frame,
    DefaultNMap4Frame,
    DefaultNMap8Frame,

    // リムライト
    RimLight1Frame,
    RimLight4Frame,
    RimLight8Frame,
    RimLightNMap1Frame,
    RimLightNMap4Frame,
    RimLightNMap8Frame,

	// 水面
    Water,


    // スカイボックス
    SkyBox,

    //煙エフェクト
    SmokeBurst,

    //旋空の斬撃
    SenkuSlash,

    // ポリゴン分解
    PolyDecompose,

    // ベイルアウトの煙
    BailOutSmoke,

    // 切れるメッシュ(影を受ける)
    CutMeshShadow,

    // ホログラム
    Hologram1Frame,
    Hologram4Frame,
    Hologram8Frame,
    HologramNMap1Frame,
    HologramNMap4Frame,
    HologramNMap8Frame,
};

// ピクセルシェーダーの種類
enum class PIXEL_SHADER_TYPE
{
    // デフォルト
    Default,

    // リムライト
    RimLight,

    // 水面
    Water,

#pragma region ポストエフェクト

    // グレースケールポストエフェクト
    GrayScale,

    // ブラウン管ポストエフェクト
    CRT,

    // 集中線ポストエフェクト
    FocusLines,

    // 水中ポストエフェクト
    UnderWater,

    // ゴゴゴゴ…エフェクト
    Menacing,

#pragma endregion

    // スカイボックス
    SkyBox,

#pragma region ゲームエフェクト

    //煙エフェクト
    SmokeBurst,

    //旋空の斬撃
    SenkuSlash,

    // ポリゴン分解
    PolyDecompose,

    // ベイルアウトの煙
    BailOutSmoke,

    // 切れるメッシュ(影を受ける)
    CutMeshShadow,

    // ホログラム(モデル)
    HologramModel,

    // ホログラム(画像)
    HologramImage,

    // レーダー
    Radar,

    // グリッチノイズ(画像)
    GlitchImage,

#pragma endregion

};

// 頂点タイプ
enum SHADER_VERTEX_TYPE
{
    Frame1,
    Frame4,
    Frame8,
    NMapFrame1,
    NMapFrame4,
    NMapFrame8,
};

// ジオメトリシェーダーの種類
enum class GEOMETRY_SHADER_TYPE
{
    // ポリゴン分解(四角形化)
    PolyDecompose,
};
