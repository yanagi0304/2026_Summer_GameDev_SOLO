#pragma once

// 画像にグリッチ風のノイズ(走査線のずれ・ブロックノイズ・色ずれ・ちらつき)をかけて描くシェーダー
class GlitchImageShader
{
public:

	// 調整値(強さや頻度はここで変える)
	struct Param
	{
		// いつも入っている弱いノイズの強さ(0～1)
		float baseStrength = 0.06f;

		// 時々入る強いノイズの強さ(0～1、この範囲でランダム)
		float burstStrengthMin = 0.5f;
		float burstStrengthMax = 1.0f;

		// 強いノイズが入るまでの間隔(秒、この範囲でランダム)
		float burstIntervalMin = 1.5f;
		float burstIntervalMax = 4.0f;

		// 強いノイズが続く長さ(秒、この範囲でランダム)
		float burstTimeMin = 0.08f;
		float burstTimeMax = 0.35f;

		// 強いノイズの途中で、一瞬だけ弱くなる確率(0～1、模様が切り替わるたびに判定)
		float burstGapRate = 0.3f;

		// ノイズの模様が切り替わる回数(回/秒)
		float seedRate = 24.0f;

		// 走査線1本の高さ(ピクセル)
		float lineHeight = 3.0f;
		// 走査線が横にずれる最大量(ピクセル)
		float lineShift = 30.0f;
		// ずれる走査線の割合(強さ1のとき、0～1)
		float lineRate = 0.35f;

		// ブロックの大きさ(ピクセル)
		float blockSize = 24.0f;
		// ブロックがずれる最大量(ピクセル)
		float blockShift = 40.0f;
		// ずれるブロックの割合(強さ1のとき、0～1)
		float blockRate = 0.25f;

		// 色ずれの最大量(ピクセル)
		float colorSplit = 6.0f;
		// ちらつきの強さ(0～1)
		float flicker = 0.4f;
		// 走査線の暗さ(0～1)
		float scanDark = 0.12f;
	};

	explicit GlitchImageShader(const Param& param = Param());
	~GlitchImageShader() = default;

	// 初期化
	void Init(void);

	// 更新(強いノイズを入れるタイミングを決める)
	void Update(void);

	// 解放
	void Release(void);

	// 中心座標・拡大率・回転角(ラジアン)を指定して描画
	void DrawRota(int x, int y, float scale, float angle, int graphHandle);

	// 調整値の参照(実行中に書き換え可能)
	Param& GetParam(void) { return param; }

private:

	// 中心座標と表示サイズから四角形を描画する
	void DrawQuad(float centerX, float centerY, float width, float height, float angle, int graphHandle);

	// low～high のランダムな値
	static float RandRange(float low, float high);

	// 調整値
	Param param;

	// ピクセルシェーダーのハンドル
	int pixelShaderHandle;

	// 定数バッファのハンドル
	int constantBufferHandle;

	// 経過時間(秒)
	float time;

	// 次の強いノイズまでの残り時間(秒)
	float burstWait;

	// 強いノイズの残り時間(秒)
	float burstLeft;

	// 今の強いノイズの強さ
	float burstStrength;

	// 今のノイズの強さ(シェーダーに渡す)
	float strength;

	// ノイズの模様の番号
	float seed;
};
