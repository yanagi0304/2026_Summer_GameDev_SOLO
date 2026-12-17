#pragma once

#include <random>
#include <vector>

#include "../../../Common/Vector3.h"

#include "../../Common/MeshSlicer/CutMesh.h"
#include "../../Common/Effect/FireSmoke/FireSmoke.h"

// タイトル画面の奥に見せる、戦いで荒れ果てた街
// ・ステージと同じ床とビルのモデルを読み、ビルを斜めに切って壊す(折れた上の方は、がれきとして倒す)
// ・煙・火・火の粉を、自前の小さなパーティクルで出す
// ・アクターや当たり判定は使わず、見た目だけを描く
class RuinCity
{
public:

	// 調整値(壊れ方・煙や火の量・カメラはここで変える)
	struct Param
	{
		// 乱数の種(同じなら、毎回同じ壊れ方になる)
		unsigned int seed = 20261218;

		// 壊れずに残るビルの割合(0～1)
		float intactRate = 0.15f;
		// ビルが折れる高さ(元の高さに対する割合。この範囲でランダム)
		float breakMin = 0.3f;
		float breakMax = 0.8f;
		// 折れ口の傾き(度。この範囲でランダム)
		float breakTiltMin = 15.0f;
		float breakTiltMax = 40.0f;
		// 折れ口を、もう1回反対向きに切ってギザギザにする割合(0～1)と、その傾き(度)
		float jaggedRate = 0.7f;
		float jaggedTiltMin = 20.0f;
		float jaggedTiltMax = 45.0f;
		// 角が吹き飛んだように、斜めにえぐる割合(0～1)
		float chipRate = 0.45f;
		// 折れた上の方を、がれきとして地面に倒す割合(0～1。残りは無くなったことにする)
		float rubbleRate = 0.55f;
		// がれきが倒れる角度(度。この範囲でランダム)
		float fallAngleMin = 55.0f;
		float fallAngleMax = 95.0f;
		// 地面に散らばる小さながれきの数(ビル1棟あたり)
		int debrisPerBuilding = 5;

		// 煙・火を出すビルの割合(0～1)
		float smokeRate = 0.6f;
		float fireRate = 0.4f;

		// 煙・火・火の粉(大きさや速さは、ビルの平均の高さに対する割合)
		FireSmoke::Param particle;

		// 火が建物を照らす範囲(ビルの平均の高さに対する割合)
		float fireLightRange = 0.9f;

		// カメラ(街の中心からの距離は街の半径に対する割合、高さはビルの平均の高さに対する割合)
		// 距離は、一番外のビルより外を回るようにする(ビルの中に入らないように)
		float cameraDistanceRate = 1.6f;
		float cameraHeightRate = 2.2f;
		float cameraTargetHeightRate = 0.35f;
		// カメラが街の周りを回る速さ(度/秒)と、最初の向き(度)
		float cameraTurnSpeed = 1.5f;
		float cameraStartAngle = 30.0f;
		// 視野角(度)
		float cameraFov = 60.0f;

		// もやが始まる距離と、完全にかすむ距離(カメラから街の中心までの距離に対する割合)
		float fogStartRate = 0.6f;
		float fogEndRate = 2.6f;

		// 映す範囲の中心(画面の座標。タイトルの背景の、透けている窓の真ん中)
		float screenCenterX = 1075.0f;
		float screenCenterY = 425.0f;
	};

	explicit RuinCity(const Param& param = Param());
	~RuinCity() = default;

	// モデルを読み始める(シーンの非同期の読み込み中に呼んでよい)
	void Load(void);

	// 読み込みが終わった後に、ビルを壊して描く準備をする
	void Init(void);

	// 煙や火を動かし、カメラを回す
	void Update(void);

	// 今の描画先へ、画面全体に描く(後で描く3Dに影響しないよう、Zバッファは消しておく)
	void Draw(void);

	// 解放
	void Release(void);

	// 調整値の参照
	Param& GetParam(void) { return param; }

private:

	// 描くための1つの形(頂点はワールド座標)
	struct Piece
	{
		// マテリアルごとの描画データ
		struct Batch
		{
			int materialIndex = 0;
			std::vector<unsigned short> indices16;
			std::vector<VERTEX3D> expanded;
		};

		CutMesh mesh;

		// 元のビルの高さの範囲(すすの付き方に使う)
		float baseY = 0.0f;
		float height = 1.0f;

		// 折れ口の高さ(ここに近いほど黒くこげる。折れていなければ使わない)
		float breakY = 0.0f;
		bool broken = false;

		// こげ具合(0～1)
		float burn = 0.0f;

		std::vector<VERTEX3D> vertices;
		std::vector<Batch> batches;
	};

	// 1棟のビルを壊して、残りとがれきを pieces に足す
	void Ruin(CutMesh building);

	// 折れた上の方を倒して、地面に置く
	void Topple(CutMesh top, float groundY, float baseY, float height);

	// 地面に小さながれきを散らす
	void ScatterDebris(const Vector3& minPos, const Vector3& maxPos);

	// 形の色(光・すす・火の照り返し)を決めて、描画データを作る
	void BakePiece(Piece& piece);

	// 空の色(上から下へのグラデーション)を描く
	void DrawSky(void) const;

	// 床より外の地面を描く
	void DrawGround(void) const;

	// 形を描く
	void DrawPieces(void) const;

	// min～max のランダムな値
	float Rand(float min, float max);

	// 形の大きさ(最小・最大の座標)を求める
	static void GetBounds(const CutMesh& mesh, Vector3& outMin, Vector3& outMax);

	// 調整値
	Param param;

	std::mt19937 random;

	// モデル(ビルのテクスチャはモデルから借りるので、最後まで残す)
	int floorModel;
	int buildingModel;

	// 床とビルの置き方(ゲームのステージと同じ値)
	Vector3 floorScale;
	Vector3 floorPos;
	Vector3 buildingScale;
	Vector3 buildingPos;

	// マテリアル番号 -> テクスチャ
	std::vector<int> textures;

	// 描く形
	std::vector<Piece> pieces;

	// 煙・火・火の粉
	FireSmoke fireSmoke;

	// 街の中心と半径、地面の高さ、ビルの平均の高さ
	Vector3 cityCenter;
	float cityRadius;
	float groundY;
	float averageHeight;

	// カメラの向き(度)
	float cameraAngle;
};
