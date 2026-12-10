#pragma once

#include <functional>
#include <vector>

#include "../Common/ActorBase/ActorBase.h"

// レーダーに映す敵1体分の情報
struct RadarTarget
{
	// 座標
	Vector3 pos;

	// 残りのトリオンの割合(0.0 ～ 1.0)
	float trionRatio;
};

// 敵の位置を映すレーダー(カメラの向きが常に上になる)
class Radar : public ActorBase
{
public:

	// 映す敵を集める関数
	using TargetSource = std::function<void(std::vector<RadarTarget>&)>;

	/// <param name="centerPos">レーダーの中心にする座標(参照先はこのクラスより長く生きていること)</param>
	/// <param name="source">映す敵を集める関数</param>
	Radar(const Vector3* centerPos, TargetSource source);
	~Radar()override = default;

	void Load(void)override {}

private:

#pragma region 調整値

	// 表示位置(円の中心)と半径(ピクセル)
	static constexpr float CENTER_X = 140.0f;
	static constexpr float CENTER_Y = 140.0f;
	static constexpr float RADIUS = 130.0f;

	// 敵の点が動ける半径(ピクセル。範囲外の敵はここで止める)
	static constexpr float BLIP_AREA_RADIUS = 112.0f;

	// レーダーに映る距離(cm)
	static constexpr float RANGE = 5000.0f;

	// 走査線が1周する時間(秒)
	static constexpr float SWEEP_SECONDS = 3.0f;

	// 敵の点の大きさ(ピクセル)
	static constexpr float BLIP_RADIUS = 5.0f;

	// 走査線が通った直後と、次に通る直前の、敵の点の濃さ(0 ～ 255)
	static constexpr float BLIP_ALPHA_MAX = 255.0f;
	static constexpr float BLIP_ALPHA_MIN = 90.0f;

	// トリオンの表示を切り替える割合
	static constexpr float LOW_RATIO = 0.34f;
	static constexpr float MID_RATIO = 0.67f;

#pragma endregion

	void SubInit(void)override;
	void SubUpdate(void)override;
	void SubDraw(void)override;
	void SubRelease(void)override;

	ACTOR_DRAW_TYPE DefaultDrawType(void)const override { return ACTOR_DRAW_TYPE::Ui; }

	// 円盤を描画する
	void DrawDisc(void);

	// 敵の点を描画する
	void DrawTarget(const RadarTarget& target);

	// カメラの正面(水平)を更新する
	void UpdateForward(void);

	// レーダーの中心にする座標
	const Vector3* centerPos;

	// 映す敵を集める関数と、集めた結果
	TargetSource source;
	std::vector<RadarTarget> targets;

	// レーダーの上にする向き(水平・正規化済み)
	Vector3 forward;

	// 走査線の角度(真上が0、時計回り)
	float sweepAngle;

	int pixelShaderHandle;
	int constantBufferHandle;
};
