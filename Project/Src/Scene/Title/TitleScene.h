#pragma once

#include "../SceneBase.h"

#include "../../Common/Vector2I.h"

#include "../../Utility/Utility.h"

#include "../../Object/Common/Shader/HologramImageShader.h"
#include "../../Object/Common/Shader/HologramShader.h"
#include "../../Object/Common/Shader/GlitchImageShader.h"

#include "../../Object/Stage/RuinCity/RuinCity.h"

#include "../../Object/Common/Transform/Transform.h"

#include "../../Object/Common/AnimationController/AnimationController.h"

struct ImageData
{
	// 背景画像のハンドル
	int handle;
	// 画像の表示位置
	Vector2I pos;
	// 表示サイズ
	Vector2I size;	
	// 画像サイズ
	float scale;
	// 画像の回転角度
	float rotate;
	// 選択中に表示する画像のハンドル(ボタン用)
	int selectedHandle;

	// コンストラクタ
	ImageData() : handle(-1), pos{ 0, 0 }, size{ 0, 0 }, scale(1.0f), rotate(0.0f), selectedHandle(-1) {}

	// 読み込み
	void Load(const char* path) { handle = LoadGraph(path); }
	void LoadSelected(const char* path) { selectedHandle = LoadGraph(path); }

	// 描画
	void Draw(void) const {
		DrawExtendGraph(pos.x, pos.y, pos.x + size.x, pos.y + size.y, handle, true);
	}
	void DrawRota(bool selected = false) const {
		DrawRotaGraph(pos.x, pos.y, scale, rotate, selected ? selectedHandle : handle, true);
	}

	// 解放
	void Release(void) {
		if (handle != -1) {
			DeleteGraph(handle);
			handle = -1;
		}
		if (selectedHandle != -1) {
			DeleteGraph(selectedHandle);
			selectedHandle = -1;
		}
	}
}; 


class TitleScene : public SceneBase
{
public:
	TitleScene();
	~TitleScene()override = default;

private:

#pragma region 主要関数再定義

	// 読み込み
	void SubPostLoad(void)override;

	// 初期化
	void SubPostInit(void)override;

	// 更新
	void SubPostUpdate(void)override;

	// UI描画
	void SubUiDraw(void)override;

	// 解放
	void SubPostRelease(void)override;

#pragma endregion

	// 当たり判定管理は使用しない
	bool UseCollisionManager(void)const override { return false; }


#pragma region メンバ変数

	// 背景画像のデータ
	ImageData background;

	// タイトルロゴのデータ
	ImageData titleLogo;

	// 選択ボタンのデータ
	ImageData GameStart;
	ImageData TriggerSet;
	ImageData Tutorial;
	ImageData Quit;

	// 選んでいるボタン
	enum class SELECT { GameStart, TriggerSet, Tutorial, Quit, Max };
	SELECT select = SELECT::GameStart;

	// ホログラムシェーダー
	HologramImageShader hologramImageShader;
	HologramShader hologramShader;

	// タイトルロゴにかけるノイズのシェーダー
	GlitchImageShader logoShader;

	// 背景の窓に映す、荒れ果てた街
	RuinCity ruinCity;

	// モデル情報
	Transform trans;

	// モデルのアニメーション管理
	AnimationController* anime;

	// ここからはパラメーター(Data/Parameter/Title/Init.csv)から読み込む値
	// モデルのアニメーション速度
	float animeSpeed = 0.0f;
	// モデルを回す速さ(度/フレーム)
	float rotatePower = 0.0f;
	// モデルを映すカメラの位置と注視点
	Vector3 cameraPos;
	Vector3 cameraTarget;
	// モデルを映すカメラの描画範囲
	float cameraNear = 0.0f;
	float cameraFar = 0.0f;

#pragma endregion

	
};