#pragma once

// スタッフロールで使う値
// Data/Parameter/StaffRoll/StaffRoll.csv から読む(ファイルや項目が無ければ、ここに書いた初期値のまま)
// 長さの単位は、カメラから見て 1 ≒ 画面の1ピクセル になるようにしてある
struct StaffRollParams
{
#pragma region カメラ

	float cameraDistance = 1000.0f;	// カメラから文字の面までの距離
	float cameraFov = 45.0f;		// 縦の視野角(度)

#pragma endregion

#pragma region 文字テクスチャ

	int cellSize = 96;				// 1文字分の区画の一辺(ピクセル)

#pragma endregion

#pragma region 文字ブロックの並び

	float titleBlockSize = 56.0f;	// 見出しのブロックの一辺
	float roleBlockSize = 32.0f;	// 役割のブロックの一辺
	float nameBlockSize = 40.0f;	// 名前のブロックの一辺
	float blockGap = 4.0f;			// 横に並ぶブロックの間隔
	float blockDepthRate = 0.6f;	// ブロックの奥行き(一辺に対する割合)

	float titleLineHeight = 130.0f;	// 見出しの行の高さ(ブロック + キャラの背 + 余裕 より小さい時は、そこまで広げる)
	float roleLineHeight = 104.0f;	// 役割の行の高さ
	float nameLineHeight = 110.0f;	// 名前の行の高さ
	float spaceHeight = 100.0f;		// 空白の行の高さ

#pragma endregion

#pragma region 流れ方と床

	float scrollSpeed = 0.9f;		// 文字が上がる速さ(1フレーム)
	float floorMargin = 40.0f;		// 画面の下端から床の上面までの高さ

#pragma endregion

#pragma region 叩いた時

	float bounceHeight = 14.0f;		// 跳ね上がる高さ
	int bounceTime = 10;			// 跳ね上がってから割れるまで(フレーム)

	float shakeStrength = 5.0f;		// 画面揺れの強さ
	int shakeTime = 8;				// 画面揺れの長さ(フレーム)

#pragma endregion

#pragma region 破片

	int division = 3;				// 1ブロックを縦横いくつに割るか
	int fragmentMax = 600;			// 同時に出せる破片の最大数
	float fragmentGravity = 0.35f;	// 破片の重力
	float fragmentUpMin = 5.0f;		// 上向きの初速(最小)
	float fragmentUpMax = 8.0f;		// 上向きの初速(最大)
	float fragmentSide = 4.0f;		// 外向きの初速(一番外側の破片)
	float fragmentRandom = 1.5f;	// 初速のばらつき
	float fragmentRotMin = 3.0f;	// 回転の速さ(度/フレーム、最小)
	float fragmentRotMax = 10.0f;	// 回転の速さ(度/フレーム、最大)
	int fragmentLife = 70;			// 破片が消えるまで(フレーム)
	int fragmentFade = 20;			// 消える前に薄くなっていく長さ(フレーム)

#pragma endregion

#pragma region プレイヤー

	float playerHeight = 90.0f;		// 当たり判定の高さ(モデルもこの高さに縮める)
	float playerWidth = 38.0f;		// 当たり判定の幅
	float playerModelHeight = 97.0f;	// モデルの元の高さ(本編はモデルを3倍にして、カプセルの上端290に合わせている。290 / 3 ≒ 97)
	float moveSpeed = 5.5f;			// 横に走る速さ
	float jumpSpeed = 15.5f;		// ジャンプの初速
	float gravity = 0.6f;			// 重力
	float maxFallSpeed = 14.0f;		// 落ちる速さの上限
	float jumpCutRate = 0.5f;		// 上昇中にジャンプを離した時、上向きの速さに掛ける値
	float stepUp = 10.0f;			// 横に進む時、自動で乗り上げる段差の高さ
	float turnSpeed = 20.0f;		// 向きを変える速さ(度/フレーム)

#pragma endregion

#pragma region アステロイド

	int asteroidCount = 5;			// 1回に撃つ弾の数
	int asteroidCooldown = 18;		// 次に撃てるまで(フレーム)
	int asteroidMax = 60;			// 同時に飛ばせる弾の最大数
	float asteroidSize = 12.0f;		// 弾の大きさ(一番長い辺)
	float asteroidStartSpeed = 4.0f;	// 撃った瞬間の速さ
	float asteroidAccel = 1.0f;		// 1フレームに増える速さ
	float asteroidMaxSpeed = 26.0f;	// 速さの上限
	float asteroidSpeedSpread = 0.4f;	// 弾ごとの速さのばらつき(0.4なら ±40%)
	float asteroidSpreadDeg = 12.0f;	// 上下に広げる角度(度、一番外側の弾)
	float asteroidRange = 1600.0f;	// 消えるまでに飛ぶ距離
	float asteroidSpin = 8.0f;		// 見た目の回転の速さ(度/フレーム)

#pragma endregion

	// ファイルから読み込む(無い項目は初期値のまま)
	void Load(void);
};
