#pragma once

#include <functional>

#include "../Common/ActorBase/ActorBase.h"

// 画面下の、トリオンの残りのゲージ
// ・画面の下の真ん中に、なめらかなバーを出す
// ・減ったばかりの分は白く残って、遅れて消える
// ・残りが減ると、シアン -> 黄色 -> 赤 に変わり、少ないときは点滅する
class TrionGauge : public ActorBase
{
public:

	// getRatio: 残りの割合(0.0?1.0)を返す関数
	explicit TrionGauge(std::function<float(void)> getRatio);
	~TrionGauge() override = default;

	void Load(void) override;

private:

	// バーの太さと、斜めにずらす量
	static constexpr float BAR_H = 10.0f;
	static constexpr float SLANT = 8.0f;

	// 幅(トリガー一覧とぶつからない幅)と、画面の下端から見出しの上までの高さ
	static constexpr float WIDTH = 440.0f;
	static constexpr float HEIGHT = 72.0f;

	// 減ったばかりの分が、消え始めるまでの時間(フレーム)と、1フレームに消える量
	static constexpr float LAG_HOLD = 30.0f;
	static constexpr float LAG_SPEED = 0.01f;

	// これより少ないと黄色・赤にする
	static constexpr float CAUTION_RATIO = 0.5f;
	static constexpr float DANGER_RATIO = 0.25f;

	std::function<float(void)> getRatio_;

	// 今の残り・遅れて減る残り・消え始めるまでの時間・点滅用の時間
	float ratio_;
	float lag_;
	float lagHold_;
	float time_;

	// 数字・見出し・%のフォント
	int numberFont_;
	int labelFont_;
	int percentFont_;

	void SubUpdate(void) override;
	void SubDraw(void) override;
	void SubRelease(void) override;

	// 残りの割合に合わせた色
	unsigned int GaugeColor(void)const;

	ACTOR_DRAW_TYPE DefaultDrawType(void)const override { return ACTOR_DRAW_TYPE::Ui; }
};