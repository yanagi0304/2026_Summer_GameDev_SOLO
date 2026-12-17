#pragma once
#include "../Common/ActorBase/ActorBase.h"
class Stage :
    public ActorBase
{
public:
    Stage(const std::string& parameterPath);
    ~Stage() = default;
	void Load(void) override;

	// ビルのモデルを読み終えてから、ビルを1棟ずつ作る
	void LoadAfterAsync(void) override;
    void SubInit(void) override;
    void SubRelease(void) override;

    ACTOR_DRAW_TYPE DefaultDrawType(void)const override { return ACTOR_DRAW_TYPE::Default; }

private:

    // ビルを子アクターとして作る(1棟で1アクター)
    void CreateBuildings(void);

    // ビルのモデル(ビルがテクスチャを借りるので、読み込んだまま残す)
    int buildingModel = -1;

};