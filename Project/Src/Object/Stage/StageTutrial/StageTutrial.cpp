#include "StageTutrial.h"
#include "../../Common/Collider/MeshCollider.h"
#include "../../Common/MeshSlicer/CutMeshBuilder.h"
#include "../Building/Building.h"

StageTutrial::StageTutrial():
	ActorBase("Data/Parameter/Stage/TutrialStage/")
{
}

void StageTutrial::Load(void)
{
	trans.LoadModel("Stage/FlooOnly");

	// 動的オブジェクトとしての処理を無効にする
	SetColliderMobility(COLLIDER_MOBILITY::Static);

	// 当たり判定による押し出しを有効にする
	SetContactResponseEnabled(true);

	AddCollider(new MeshCollider(COLLIDER_TAG::Stage));

	CreateBuildings();
}

void StageTutrial::SubInit(void)
{
	trans.scale = GetParameterToVector3("Init", "Scale");
	trans.pos = GetParameterToVector3("Init", "InitPos");
}

void StageTutrial::SubRelease(void)
{
	MV1DeleteModel(buildingModel);
	buildingModel = -1;
}

void StageTutrial::CreateBuildings(void)
{
	buildingModel = MV1LoadModel("Data/Model/Stage/bilOnly.mv1");

	// 1つのモデルに並んだ建物を、1棟ずつに分ける
	// (分けないと、切断面が無限に広がるので、1回の斬撃で全部の建物が切れる)
	CutMesh whole;
	if (!CutMeshBuilder::FromModel(buildingModel, whole)) { return; }

	const std::vector<CutMesh> islands = whole.SplitIslands();

	// パラメーターが無いときの配置
	const Vector3 defaultPos(0.0f, -500.0f, 0.0f);
	const Vector3 defaultScale(3.05f, 3.05f, 3.05f);

	const Vector3 scale = IsParameterExist("Init", "BuildingScale")
		? GetParameterToVector3("Init", "BuildingScale") : defaultScale;

	// BuildingPos1, BuildingPos2, ... を置く(1つも無ければ上の配置を使う)
	std::vector<Vector3> positions;
	for (int i = 1; IsParameterExist("Init", "BuildingPos" + std::to_string(i)); i++) {
		positions.push_back(GetParameterToVector3("Init", "BuildingPos" + std::to_string(i)));
	}
	if (positions.empty()) { positions.push_back(defaultPos); }

	for (const Vector3& pos : positions) {
		for (const CutMesh& island : islands) {
			AddChildActor(new Building(island, buildingModel, pos, scale));
		}
	}
}
