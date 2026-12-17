#pragma once

#include <algorithm>
#include <string>
#include <vector>

#include "StaffRollParams.h"
#include "LetterAtlas.h"
#include "LetterBlock.h"
#include "FragmentPool.h"
#include "StaffRollPlayer.h"
#include "StaffRollAsteroid.h"

// 遊べるスタッフロール
// 名前の1文字ずつがブロックになって下から上がってくる。キャラで乗ったり、下から叩いて割ったりできる
//
// 座標: 横がX(右が+)、縦がY(上が+)、奥行きがZ(奥が+)。ブロックとキャラは Z = 0 の面に並ぶ
// カメラは -Z 側から真っすぐ見る固定カメラで、Z = 0 の面の 1 ≒ 画面の1ピクセルになる
class StaffRollStage
{
public:

	// 1行の種類
	enum class KIND
	{
		Title,	// 大きな見出し
		Role,	// 役割(青っぽいブロック)
		Name,	// 名前
		Space,	// 空白
	};

	// 流す1行
	struct Line
	{
		KIND kind = KIND::Name;
		std::string text;
	};

	StaffRollStage(void);

	// パラメータとモデルを読む(シーンの非同期読み込み中に呼ぶ)
	void Load(const std::vector<Line>& lines);

	// 文字テクスチャ・ブロックの並び・キャラを準備する(読み込みが終わった後に呼ぶ)
	void Init(void);

	void Update(void);

	// 3Dで描く(カメラもここで設定する)
	void Draw(void);

	void Release(void);

	// すべての行が画面の上へ抜けたか
	bool IsFinished(void)const;

	// 割ったブロックの数 / ブロックの総数
	int GetBrokenCount(void)const { return brokenCount; }
	int GetBlockCount(void)const { return static_cast<int>(blocks.size()); }

	// 流し終わるまでの進み具合(0～1。最後の行が画面の上へ抜けたら1)
	float GetProgress(void)const
	{
		const float total = viewHalfH - lastBottom;
		return total > 0.0f ? (std::min)(1.0f, (std::max)(0.0f, scroll / total)) : 1.0f;
	}

	// 床の上面の、画面の上からの高さ(画面の高さに対する割合)
	float GetFloorScreenRate(void)const { return viewHalfH > 0.0f ? 0.5f * (1.0f - floorY / viewHalfH) : 1.0f; }

private:

	StaffRollParams param;

	// 流す内容
	std::vector<Line> lines;

	LetterAtlas atlas;
	std::vector<LetterBlock> blocks;
	FragmentPool fragments;
	StaffRollPlayer player;
	StaffRollAsteroid asteroid;

	// Z = 0 の面で、画面に映る範囲の半分(横・縦)
	float viewHalfW;
	float viewHalfH;

	// 床の上面の高さ
	float floorY;

	// 流した量(ブロックがどれだけ上がったか)
	float scroll;

	// 一番下の行の下端(スクロール量0の時)。これが画面の上へ抜けたら終わり
	float lastBottom;

	// 割ったブロックの数
	int brokenCount;

	// 画面揺れの残りフレームと、今のずれ
	int shakeTimer;
	float shakeX;
	float shakeY;

	// 行をブロックに並べる
	void Layout(void);

	// キャラを動かして、ブロック・床・画面の端との当たりを直す(下から当たったブロックは叩く)
	void MovePlayer(float scrollDelta);

	// アステロイドを撃ち、飛んでいる弾を進める
	void UpdateAsteroid(void);

	// アステロイドの弾がブロックに当たったか(当たったブロックは叩く)
	bool HitByAsteroid(const VECTOR& pos, float radius);

	// 割れたブロックから破片を出す
	void SpawnFragments(const LetterBlock& block);

	// 画面揺れを進める
	void UpdateShake(void);

	// 今、足場として扱うか
	bool IsSolidNow(const LetterBlock& block)const;

	// キャラの箱とブロックの箱が重なっているか(触れているだけは重なりに入れない)
	bool IsOverlap(const LetterBlock& block)const;

	// キャラがブロックの上に立っているか(足元と上端が同じ高さで、横が重なっている)
	bool IsStandingOn(const LetterBlock& block)const;
};
