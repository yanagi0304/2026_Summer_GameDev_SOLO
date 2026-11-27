#include "MannequinManager.h"

#include "Mannequin.h"

#include "../../pch.h"

#include "../Common/MeshSlicer/CutMeshBuilder.h"

MannequinManager::MannequinManager(const Vector3& targetPos)
	:ActorBase("Data/Parameter/Mannequin/"),
	targetPos(targetPos)
{
}

void MannequinManager::Load(void)
{
	// 切る対象のモデル。テクスチャを貸すので、読み込んだまま残しておく
	trans.LoadModel("Stage/bilOnly");
	MV1SetVisible(trans.model, FALSE);

	// 1つのモデルに並んだ建物を、1棟ずつに分ける
	// （分けないと、切断面が無限に広いので、1回の斬撃で全部の建物が切れる）
	CutMesh whole;
	if (!CutMeshBuilder::FromModel(trans.model, whole)) { return; }

	const std::vector<CutMesh> islands = whole.SplitIslands();

	//// マネキン生成
	//for (int i = 1; ; i++) {
	//	// その回のパラメーター名
	//	std::string parameterPos = "Pos" + std::to_string(i);

	//	// そのパラメータが存在するかどうか
	//	if (!IsParameterExist("Init", parameterPos)) { break; }

	//	// その回のパラメーター名
	//	std::string parameterDynamicFlg = "DynamicFlg" + std::to_string(i);
	//	// そのパラメータが存在するかどうか
	//	if (!IsParameterExist("Init", parameterDynamicFlg)) { break; }

	//	// 存在するならば、その座標にその敵を生成
	//	for (const CutMesh& island : islands) {
	//		AddChildActor(new Mannequin(GetParameterToVector3("Init", parameterPos), GetParameterToBool("Init", parameterDynamicFlg), targetPos, island, trans.model));
	//	}
	//}
}
