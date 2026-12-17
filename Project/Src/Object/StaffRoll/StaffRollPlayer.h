#pragma once

#include "../Common/Transform/Transform.h"

class AnimationController;
struct StaffRollParams;

// スタッフロールで動かすキャラ
// 本編のキャラ(Jazz)は武器やトリオンなどを持っていて重いので、同じモデルとアニメーションだけを使う軽いキャラにした
// 走る・跳ぶだけを受け持ち、ブロックとの当たり判定は StaffRollStage が行う
class StaffRollPlayer
{
public:

	StaffRollPlayer(void);

	// モデルを読む(非同期で読まれるので、アニメーションの登録は Init で行う)
	void Load(void);

	// アニメーションを登録して、足元の位置に置く
	void Init(const StaffRollParams& param, float x, float footY);

	// 入力から速度を決める(横移動・ジャンプ・重力)
	void Control(const StaffRollParams& param);

	// 向きとアニメーションを、今の動きに合わせる
	void UpdateLook(const StaffRollParams& param);

	void Draw(void);
	void Release(void);

	// 向いている方向(右なら +1、左なら -1。アステロイドを撃つ向き)
	float GetFacing(void)const;

	// 足元の中心・速度・地面にいるか(StaffRollStage が当たり判定で書き換える)
	float x;
	float y;
	float vx;
	float vy;
	bool grounded;

private:

	Transform trans;
	AnimationController* anime;

	// 今流しているアニメーション(同じものを毎フレーム流し直さないため)
	int playingAnime;

	// 今の向きと、向きたい向き(Y軸回転、度)
	float yaw;
	float targetYaw;

	void PlayAnime(int type);
};
