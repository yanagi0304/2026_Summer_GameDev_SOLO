#include "SceneBase.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "../pch.h"

#include "../Application/Application.h"

#include "../Common/Vector2I.h"

#include "../Manager/Camera/CameraBase.h"
#include "../Manager/Collision/CollisionManager.h"
#include "../Object/Common/ActorBase/ActorBase.h"
#include "../Object/Common/CuttableActor/CuttableActor.h"

#include "Common/PostEffect/PostEffectBase.h"

#include "../Object/Common/SkyBox/SkyBox.h"

namespace
{
	// シャドウマップの大きさ(ピクセル)
	constexpr int SHADOW_MAP_SIZE = 4096;

	// 影を作る範囲: カメラからこれだけ前を中心に、前後左右にこの半分の幅
	constexpr float SHADOW_FORWARD = 2000.0f;
	constexpr float SHADOW_HALF = 6000.0f;

	// 影を作る範囲の高さ(一番高いビルまで入れる)
	constexpr float SHADOW_BOTTOM = -1500.0f;
	constexpr float SHADOW_TOP = 15000.0f;
}


SceneBase::SceneBase(void) :

	state(STATE::Created),

	collision(nullptr),

	postEffects(),

	mainScreen(-1),
	tempScreen(),

	skyBox(nullptr),

	camera(nullptr),

	actors()
{
}

void SceneBase::Load(void)
{
	// 同じシーンへLoadが2回呼ばれた場合、モデルや画像の二重ロードにつながるため検出する
	if (state != STATE::Created) { throw std::logic_error("SceneBase::Load()が不正な状態で呼ばれました"); }

	// 派生先の読み込み（前）
	SubPreLoad();

	// 画面揺れを適用するため、一度このスクリーンへ3D描画をまとめる
	mainScreen = MakeScreen(App::SCREEN_SIZE_X, App::SCREEN_SIZE_Y, true);

	// 影(3Dの場面だけ)
	if (UseShadow())
	{
		const int prevAsync = GetUseASyncLoadFlag();
		SetUseASyncLoadFlag(FALSE);
		shadowMap = MakeShadowMap(SHADOW_MAP_SIZE, SHADOW_MAP_SIZE);
		CuttableActor::CreateShadowResources();
		SetUseASyncLoadFlag(prevAsync);
	}
	if (mainScreen < 0) { throw std::runtime_error("SceneBaseのメインスクリーン生成に失敗しました"); }
	tempScreen[0] = MakeScreen(App::SCREEN_SIZE_X, App::SCREEN_SIZE_Y, true);
	tempScreen[1] = MakeScreen(App::SCREEN_SIZE_X, App::SCREEN_SIZE_Y, true);

	// シーンごとに独立した当たり判定管理クラスを生成する
	if (UseCollisionManager()) { collision = new CollisionManager(); }

	// 派生先の読み込み（後）
	// Actorの生成はCollisionManager生成後に行う必要があるため、基本的にはここで行う
	SubPostLoad();

	// シーンごとに独立したカメラを生成する
	CreateCamera();


	// スカイボックスを生成
	if (UseSkyBox()) { skyBox = new SkyBox(); }

	state = STATE::Loaded;
}

void SceneBase::Init(void)
{
	if (state != STATE::Loaded) { throw std::logic_error("SceneBase::Init()がLoad完了前、または二重に呼ばれました"); }

	// 派生先の初期化（前）
	SubPreInit();

	// カメラ初期化
	if (camera != nullptr) { camera->Init(); }

	// スカイボックス初期化
	if (skyBox != nullptr) { skyBox->Init(); }

	// 非同期の読み込みが終わってからの読み込み(ここで増えたコライダーも登録する)
	for (ActorBase* actor : actors) { LoadActorAfterAsync(actor); }

	// シーンが所有するActorをすべて初期化する
	for (ActorBase* actor : actors) { actor->Init(); }

	// 全Actorが追加された後、巨大な静的オブジェクト等のチャンクを一度構築する
	if (collision != nullptr) { collision->InitBuildChunks(); }

	// 派生先の初期化（後）
	SubPostInit();

	state = STATE::Initialized;
}

void SceneBase::Update(void)
{
	// ロード中や解放済みのシーンは更新しない
	if (state != STATE::Initialized) { return; }

	// 入力判定やシーン固有の事前処理
	SubPreUpdate();

	// カメラ情報をDxLibへ反映
	if (camera != nullptr) { camera->Apply(); }

	// オブジェクト全ての受信処理
	for (ActorBase* actor : actors) { actor->ReceptionUpdate(); }
	// オブジェクト全ての更新処理
	for (ActorBase* actor : actors) { actor->Update(); }

	// 当たり判定更新
	if (collision != nullptr) { collision->Check(); }

	// オブジェクト全ての送信処理
	for (ActorBase* actor : actors) { actor->SendUpdate(); }

	// 当たり判定による押し出し後に行う共通処理
	SubPostUpdate();

	// カメラ更新
	if (camera != nullptr) { camera->Update(); }

	// スカイボックス更新
	if (skyBox != nullptr) { skyBox->Update(); }

	// ポストエフェクト更新
	for (PostEffectBase* postEffect : postEffects) { postEffect->Update(); }
}

void SceneBase::Draw(void)
{
	if (state != STATE::Initialized || mainScreen < 0) { return; }

	// 影を作る(描画先を切り替えるので、メインのスクリーンへ描く前に行う)
	DrawShadowMap();
	CuttableActor::SetShadowDrawEnabled(shadowMap >= 0);

#pragma region 画面揺れ用スクリーンへ描画

	SetDrawScreen(mainScreen);
	ClearDrawScreen();

	// カメラ情報をDxLibへ反映
	if (camera != nullptr) { camera->Apply(); }
	Effekseer_Sync3DSetting();

#pragma endregion

#pragma region メイン描画

	// スカイボックス描画
	if (skyBox != nullptr) { skyBox->Draw(); }

	// 通常描画
	SubPreDraw();
	ActorsDraw(actors, ACTOR_DRAW_TYPE::Default);
	SubPostDraw();

	// 半透明描画
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 150);
	ActorsDraw(actors, ACTOR_DRAW_TYPE::Alpha);
	SubAlphaDraw();

	// ここから先は影を付けない
	if (shadowMap >= 0) { SetUseShadowMap(0, -1); }
	CuttableActor::SetShadowDrawEnabled(false);

	ActorsColliderDebugDraw(actors);

	// デバッグ用チャンク描画
	//if (collision != nullptr && camera != nullptr) { collision->DrawChunkGrid(camera->GetPos()); }

	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

#pragma endregion

#pragma region ポストエフェクト適用

	// 最初の入力はシーン本体
	int srcScreen = mainScreen;

	// tempScreen[0] → tempScreen[1] → tempScreen[0]...
	int tempIndex = 0;

	for (PostEffectBase* postEffect : postEffects) {
		if (postEffect == nullptr) { continue; }

		const int dstScreen = tempScreen[tempIndex];

		// srcScreenの内容にポストエフェクトを掛けて
		// dstScreenへ描画
		postEffect->Apply(srcScreen, dstScreen);

		// 今生成した画面を次の入力にする
		srcScreen = dstScreen;

		// 次は反対側の一時スクリーンを使用
		tempIndex = 1 - tempIndex;
	}

#pragma endregion

	SetDrawScreen(DX_SCREEN_BACK);

	// PostEffectが0個ならmainScreen、
	// 1個以上なら最後に生成されたtempScreenが入っている
	DrawGraph(0, 0, srcScreen, true);

#pragma region UI描画

	ActorsDraw(actors, ACTOR_DRAW_TYPE::Ui);
	SubUiDraw();

	if (camera != nullptr) { camera->DrawDebug(); }

	// Collision stats (shown when debug draw is ON)
	if (collision != nullptr) { collision->DrawCheckLog(); }

#pragma endregion
}

void SceneBase::Release(void)
{
	// デストラクタとSceneManagerの両方から呼ばれても二重解放しない
	if (state == STATE::Released) { return; }

	// 派生先の解放（前）
	SubPreRelease();

	// 全てのポストエフェクトを解放
	for (PostEffectBase*& postEffect : postEffects) {
		postEffect->Release();
		delete postEffect;
		postEffect = nullptr;
	}
	postEffects.clear();

	// 全てのオブジェクトを解放
	for (ActorBase*& actor : actors) {
		actor->Release();
		delete actor;
		actor = nullptr;
	}
	actors.clear();

	// スカイボックス解放
	if (skyBox != nullptr) {
		skyBox->Release();
		delete skyBox;
		skyBox = nullptr;
	}

	// 当たり判定管理解放
	if (collision != nullptr) {
		collision->Clear();
		delete collision;
		collision = nullptr;
	}

	// カメラ解放
	if(camera != nullptr) {
		camera->Release();
		delete camera;
		camera = nullptr;
	}

	// 画面演出用のスクリーン解放
	if (mainScreen >= 0) {
		DeleteGraph(mainScreen);
		mainScreen = -1;

		if (shadowMap >= 0)
		{
			DeleteShadowMap(shadowMap);
			shadowMap = -1;
			CuttableActor::DeleteShadowResources();
		}
	}
	for (int& screen : tempScreen) {
		if (screen == 0) { continue; }
		DeleteGraph(screen);
		screen = -1;
	}

	// 派生先の解放（後）
	SubPostRelease();

	state = STATE::Released;
}

void SceneBase::AddPostEffect(PostEffectBase* postEffect)
{
	if (postEffect == nullptr) { return; }

	postEffect->Init();

	postEffects.emplace_back(postEffect);
}

void SceneBase::LoadActorAfterAsync(ActorBase* actor)
{
	const std::vector<ColliderBase*> before = actor->GetColliders();

	actor->LoadAfterAsync();

	// 新しく増えたコライダーだけを登録する
	if (collision == nullptr) { return; }

	std::vector<ColliderBase*> added;
	for (ColliderBase* collider : actor->GetColliders()) {
		if (std::find(before.begin(), before.end(), collider) == before.end()) { added.push_back(collider); }
	}
	if (!added.empty()) { collision->Add(added); }
}

void SceneBase::AddActor(ActorBase* newActor)
{
	// 安全処理
	if (newActor == nullptr) { return; }

	// Actor共通読み込み
	newActor->Load();

	// Actorが持つコライダーをCollisionManagerへ登録
	if (collision != nullptr) { collision->Add(newActor->GetColliders()); }

	// 読み込み以外で呼ばれたら
	if(state == STATE::Initialized) {
		// 非同期の読み込みはしていないので、すぐに続きの読み込みをする
		LoadActorAfterAsync(newActor);

		// Actor共通初期化
		newActor->Init();

		// 当たり判定管理クラスのチャンクを再構築する
		// 動くActorなら、動くコライダー用のチャンクは毎フレーム作り直されるので、
		// ステージのメッシュなど静的なチャンクまで全部作り直す必要はない(重いので静的なActorの時だけ)
		if (collision != nullptr && newActor->GetColliderMobility() == COLLIDER_MOBILITY::Static) { collision->InitBuildChunks(); }
	}

	// Actorをシーンの所有リストへ追加する
	actors.emplace_back(newActor);
}

void SceneBase::AddFragment(CuttableActor* fragment)
{
	if (fragment == nullptr) { return; }

	// 残しておく断片の最大数
	constexpr int FRAGMENT_MAX = 30;

	AddActor(fragment);

	// 残さない断片は、落ちながら縮んで消える
	if (!IsFragmentRemain()) {
		fragment->StartFall();
		return;
	}

	// 小さすぎるか、真下に床がなければ、残さずに今までどおり消える
	fragment->StartRemaining();

	// 多すぎるときは、古いもの(リストの前にあるもの)から消す
	std::vector<CuttableActor*> remaining;
	for (ActorBase* actor : actors) {
		CuttableActor* cuttable = dynamic_cast<CuttableActor*>(actor);
		if (cuttable != nullptr && cuttable->IsRemaining()) { remaining.push_back(cuttable); }
	}

	const int overNum = static_cast<int>(remaining.size()) - FRAGMENT_MAX;
	for (int i = 0; i < overNum; i++) { remaining[i]->StartVanish(); }
}

void SceneBase::RemoveActor(ActorBase* target)
{
	if (target == nullptr) { return; }

	// 先に判定の登録から外す（Release でコライダーが解放されるため）
	if (collision != nullptr) { collision->Remove(target->GetColliders()); }

	auto it = std::find(actors.begin(), actors.end(), target);
	if (it != actors.end()) { actors.erase(it); }

	target->Release();
	delete target;
}

void SceneBase::ActorsDraw(const std::vector<ActorBase*>& actors, ACTOR_DRAW_TYPE drawType)
{
	for (ActorBase* actor : actors) {
		if (actor->GetDrawType() == drawType)
		{
			// モデルだけが影を受ける(ポリゴンで描く物に付けると真っ黒になる)
			if (shadowMap >= 0) { SetUseShadowMap(0, actor->ReceivesShadow() ? shadowMap : -1); }
			actor->Draw();
		}

		ActorsDraw(actor->GetChildActors(), drawType);
	}
}

void SceneBase::ActorsDrawShadow(const std::vector<ActorBase*>& actors)
{
	for (ActorBase* actor : actors) {
		// 画面に重ねるUIは、影を落とさない
		if (actor->GetDrawType() != ACTOR_DRAW_TYPE::Ui) { actor->DrawShadow(); }

		ActorsDrawShadow(actor->GetChildActors());
	}
}

void SceneBase::DrawShadowMap(void)
{
	if (shadowMap < 0 || camera == nullptr) { return; }

	// 太陽の向きは、メインのライトに合わせる
	SetShadowMapLightDirection(shadowMap, GetLightDirection());

	// カメラの少し前を中心にした範囲だけ影を作る(町全体だと細かさが足りない)
	Vector3 forward = camera->GetRotation().Rotate(Vector3(0.0f, 0.0f, 1.0f));
	forward.y = 0.0f;
	forward = (forward.LengthSq() > 1.0e-6f) ? forward.Normalized() : Vector3(0.0f, 0.0f, 1.0f);
	const Vector3 center = camera->GetPos() + forward * SHADOW_FORWARD;

	SetShadowMapDrawArea(shadowMap,
		VGet(center.x - SHADOW_HALF, SHADOW_BOTTOM, center.z - SHADOW_HALF),
		VGet(center.x + SHADOW_HALF, SHADOW_TOP, center.z + SHADOW_HALF));

	ShadowMap_DrawSetup(shadowMap);
	ActorsDrawShadow(actors);
	ShadowMap_DrawEnd();
}

void SceneBase::ActorsColliderDebugDraw(const std::vector<ActorBase*>& actors)
{
	if (!App::GetIns().IsDrawDebug()) { return; }

	for (ActorBase* actor : actors) {
		actor->DrawColliderDebug();

		ActorsColliderDebugDraw(actor->GetChildActors());
	}
}