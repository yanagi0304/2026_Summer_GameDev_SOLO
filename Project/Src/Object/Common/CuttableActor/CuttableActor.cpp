#include "CuttableActor.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "../../../pch.h"

#include "../../../Manager/TimeScale/TimeScale.h"
#include "../../../Manager/Shader/ShaderResourceManager.h"

#include "../MeshSlicer/CutMeshBuilder.h"

#include "../Collider/MeshCollider.h"

#include "../MeshSlicer/MeshCutter.h"

namespace
{
	// 0.0～1.0 の色成分を 0～255 に変換する
	int ToByte(float value)
	{
		const float clamped = (std::max)(0.0f, (std::min)(1.0f, value));
		return static_cast<int>(clamped * 255.0f + 0.5f);
	}

	// 灼けた鉄の色。heatが 1.0 = 黄色がかった白、0.6 = オレンジ、0.0 = 暗い赤で透明
	COLOR_U8 HeatColor(float heat)
	{
		const float h = (std::max)(0.0f, (std::min)(1.0f, heat));

		float g = 0.0f;
		float b = 0.0f;
		float r = 1.0f;
		if (h > 0.6f) {
			const float t = (h - 0.6f) / 0.4f;
			g = 0.35f + 0.45f * t;
			b = 0.04f + 0.36f * t;
		}
		else {
			const float t = h / 0.6f;
			r = 0.45f + 0.55f * t;
			g = 0.35f * t * t;
			b = 0.04f * t;
		}

		// 冷めきるまでは、しっかり色を付ける
		const float a = (std::min)(1.0f, h * 2.0f);

		return GetColorU8(ToByte(r), ToByte(g), ToByte(b), ToByte(a));
	}
}

int CuttableActor::shadowConstantBuffer = -1;
int CuttableActor::whiteTexture = -1;
int CuttableActor::shadowRefCount = 0;
bool CuttableActor::shadowDrawEnabled = false;

CuttableActor::CuttableActor(COLLIDER_TAG colliderTag, bool dynamic) :
	ActorBase(),

	colliderTag(colliderTag),

	mesh(),
	textures(),

	meshCollider(nullptr),

	drawVertices(),
	batches(),

	lastCutId(-1),

	flying(false),
	flyTime(0.0f),
	launchScale(1.0f),
	spinAxis(1.0f, 0.0f, 0.0f),
	spinSpeed(0.0f),
	fallSpeed(0.0f),
	falling(false),

	glowPlane(),
	glowDepth(0.0f),
	glowHeat(0.0f),
	glow(),
	glowVertices(),

	originalArea(0.0f),
	vanished(false),

	remaining(false),
	motion(),
	supportTimer(0.0f)
{
	SetColliderMobility(dynamic ? COLLIDER_MOBILITY::Movable : COLLIDER_MOBILITY::Static);
}

CuttableActor::CuttableActor(COLLIDER_TAG colliderTag, bool dynamic, const std::string& parameterPath) :
	ActorBase(parameterPath),

	colliderTag(colliderTag),

	mesh(),
	textures(),

	meshCollider(nullptr),

	drawVertices(),
	batches(),

	lastCutId(-1),

	flying(false),
	flyTime(0.0f),
	launchScale(1.0f),
	spinAxis(1.0f, 0.0f, 0.0f),
	spinSpeed(0.0f),
	fallSpeed(0.0f),
	falling(false),

	glowPlane(),
	glowDepth(0.0f),
	glowHeat(0.0f),
	glow(),
	glowVertices(),

	originalArea(0.0f),
	vanished(false),

	remaining(false),
	motion(),
	supportTimer(0.0f)
{
	SetColliderMobility(dynamic ? COLLIDER_MOBILITY::Movable : COLLIDER_MOBILITY::Static);
}

void CuttableActor::Load(void)
{
	// 二重Load防止（コライダーが二重登録されるため）
	if (meshCollider != nullptr) { return; }

#pragma region オブジェクト設定

	// 動的オブジェクトとしての処理を有効にする
	SetColliderMobility(COLLIDER_MOBILITY::Movable);

	// 物理挙動の有効化
	EnablePhysics();

	// 重力を有効にする
	GetPhysicsBody()->SetGravityEnabled(true);

	// キャラクター用の物理挙動に設定する
	GetPhysicsBody()->SetMode(PhysicsBody::MotionMode::Dynamic);

	// 当たり判定による押し出しを無効にする
	SetContactResponseEnabled(false);

#pragma endregion

	meshCollider = new MeshCollider(colliderTag);

	AddCollider(meshCollider);
}

void CuttableActor::Init(void)
{
	ActorBase::Init();

	// ActorBase::Init内のMeshCollider::Initは、モデルが無いと中身を空にしてしまう
	// そのため、Initが終わった後に自前のメッシュから作り直す
	RebuildCollider();
}

void CuttableActor::SetMesh(CutMesh newMesh)
{
	mesh = std::move(newMesh);

	BuildDrawBatches(mesh);

	RebuildCollider();
}

void CuttableActor::SetTexture(int materialIndex, int graphHandle)
{
	textures[materialIndex] = graphHandle;
}

bool CuttableActor::SetMeshFromModel(int modelHandle)
{
	CutMesh converted;

	if (!CutMeshBuilder::FromModel(modelHandle, converted)) { return false; }

	SetMesh(std::move(converted));

	// 切る前の表面積を覚えておく（損傷率の基準になる）
	originalArea = mesh.SurfaceArea();

	SetTexturesFromModel(modelHandle);

	return true;
}

Vector3 CuttableActor::SetSourceMesh(CutMesh newMesh)
{
	const Vector3 center = RecenterMesh(newMesh);

	SetMesh(std::move(newMesh));

	// 切る前の表面積を覚えておく（損傷率の基準になる）
	originalArea = mesh.SurfaceArea();

	return center;
}

void CuttableActor::SetTexturesFromModel(int modelHandle)
{
	// マテリアルごとに、モデルが持つ拡散テクスチャを割り当てる
	const int materialNum = MV1GetMaterialNum(modelHandle);

	for (int i = 0; i < materialNum; i++) {

		const int textureIndex = MV1GetMaterialDifMapTexture(modelHandle, i);
		if (textureIndex < 0) { continue; }

		const int graph = MV1GetTextureGraphHandle(modelHandle, textureIndex);
		if (graph < 0) { continue; }

		SetTexture(i, graph);
	}
}

CutPlane CuttableActor::ToLocalPlane(const CutPlane& worldPlane) const
{
	// MeshColliderのToLocalPointと同じワールド行列を使う
	const MATRIX worldMat = trans.GetWorldMatrix();

	// 点：ワールド -> ローカルは逆行列
	const Vector3 localPoint = Vector3(VTransform(
		worldPlane.point.ToVECTOR(),
		MInverse(worldMat)
	));

	// 法線：ワールド行列の転置で変換する
	// （回転だけなら逆回転、スケールが不均一でも面の向きが崩れない）
	const Vector3 localNormal = Vector3(VTransformSR(
		worldPlane.normal.ToVECTOR(),
		MTranspose(worldMat)
	));

	return CutPlane(localPoint, localNormal);
}

CuttableActor* CuttableActor::Cut(const CutPlane& worldPlane, int cutId, const Vector3& cutDir)
{
	if (mesh.IsEmpty()) { return nullptr; }

	const CutPlane localPlane = ToLocalPlane(worldPlane);

	CutMesh front;
	CutMesh back;

	// 片側にしか三角形が無ければ切れていない
	if (!MeshCutter::Cut(mesh, localPlane, front, back)) { return nullptr; }

	// 裏側を新しいアクターにする（飛ばすので必ず動的）
	CuttableActor* fragment = new CuttableActor(COLLIDER_TAG::Fragment, true);

	// 位置・回転・スケールを引き継ぐ
	fragment->trans = trans;

	// 断片も元のモデルを基準にする（元に対する割合を出せるように）
	fragment->originalArea = originalArea;

	// 断片の中心が原点になるようメッシュをずらし、見た目が変わらないよう座標を補正する
	const Vector3 localCenter = RecenterMesh(back);
	{
		const MATRIX worldMat = trans.GetWorldMatrix();
		const Vector3 originWorld = Vector3(VTransform(VGet(0.0f, 0.0f, 0.0f), worldMat));
		const Vector3 centerWorld = Vector3(VTransform(localCenter.ToVECTOR(), worldMat));
		fragment->trans.pos = trans.pos + (centerWorld - originWorld);
	}


	// このアクターはモデルを持たない。ハンドルを二重に解放しないよう念のため-1にする
	fragment->trans.model = -1;

	fragment->textures = textures;

	// 断片にも同じ斬撃IDを記録する（同じ一振りで切り直されないようにする）
	fragment->lastCutId = cutId;

	fragment->SetDrawType(GetDrawType());

	fragment->SetMesh(std::move(back));

	// 落ちながら回る軸。切断面の法線と上方向に垂直な軸
	fragment->spinAxis = worldPlane.normal.Cross(Vector3(0.0f, 1.0f, 0.0f));
	if (fragment->spinAxis.Length() < 0.001f) { fragment->spinAxis = Vector3(1.0f, 0.0f, 0.0f); }

	// 表側は自分に残す
	// 切り口にある頂点を、断片が滑る範囲として渡す
	{
		constexpr float EDGE_RANGE = 0.05f;

		const MATRIX worldMat = trans.GetWorldMatrix();
		std::vector<Vector3> stumpEdge;
		for (const CutVertex& v : front.vertices) {
			if (std::abs(localPlane.Distance(v.pos)) < EDGE_RANGE) { stumpEdge.emplace_back(VTransform(v.pos.ToVECTOR(), worldMat)); }
		}

		fragment->motion.SetCut(worldPlane, cutDir, std::move(stumpEdge), this);
	}

	SetMesh(std::move(front));
	lastCutId = cutId;

	// 両方の断面を、灼けたように光らせる
	StartGlow(localPlane);
	fragment->StartGlow(CutPlane(localPlane.point - localCenter, localPlane.normal * -1.0f));

	// 床で止まっていた断片は、支えがなくなったかもしれないので落とし直す
	if (remaining) { ResumeFall(); }

	// 切った結果ほとんど残らなかったら、消え始める
	if (GetRemainRate() < MIN_REMAIN_RATE) { StartVanish(); }

	return fragment;
}

void CuttableActor::StartFall(void)
{
	// 消えるまで何とも当たらない
	SetJudgeFlg(false);

	// 位置は自分で動かす
	PhysicsBody* body = GetPhysicsBody();
	body->SetVelocity(Vector3());
	body->SetGravityEnabled(false);
	body->SetMode(PhysicsBody::MotionMode::Kinematic);

	launchScale = trans.scale;
	spinSpeed = SPIN_SPEED;
	fallSpeed = 0.0f;
	falling = true;
	flyTime = 0.0f;
	flying = true;
}
float CuttableActor::GetRemainRate(void) const
{
	// 基準が無いときは、切られていない扱いにする
	if (originalArea <= 0.0f) { return 1.0f; }

	// 1.0を超えないようにしてから返す
	return (std::min)(1.0f, mesh.SurfaceArea() / originalArea);
}

void CuttableActor::StartVanish(void)
{
	// すでに消え始めているなら何もしない
	// （落ちている途中の、残る断片は消し始められる）
	if (flying && !remaining) { return; }

	remaining = false;

	launchScale = trans.scale;

	// 縮み始める時間から、その場で始める
	flyTime = SHRINK_START_TIME;

	spinSpeed = 0.0f;
	falling = false;
	flying = true;
}

void CuttableActor::StartRemaining(void)
{
	// 小さすぎる断片と、真下に床がない断片は残さない
	if (GetRemainRate() < MIN_REMAIN_RATE || !motion.Start(trans, mesh)) {
		StartFall();
		return;
	}

	remaining = true;
	SetMoving(true);
}

void CuttableActor::SetMoving(bool moving)
{
	flying = moving;
	supportTimer = SUPPORT_INTERVAL;

	// 位置と向きはFragmentMotionが決める
	PhysicsBody* body = GetPhysicsBody();
	body->SetVelocity(Vector3());
	body->SetAngularVelocity(Vector3());
	body->SetGravityEnabled(false);
	body->SetMode(PhysicsBody::MotionMode::Kinematic);

	// 止まっている間は、毎フレームのチャンク登録をやめて、プレイヤーなどを押し返す
	SetColliderMobility(moving ? COLLIDER_MOBILITY::Movable : COLLIDER_MOBILITY::Static);
	SetContactResponseEnabled(!moving);
}

void CuttableActor::ResumeFall(void)
{
	motion.StartFall(trans, mesh);
	SetMoving(true);
}

void CuttableActor::UpdateRemaining(void)
{
	if (flying) {
		if (motion.Update(trans, mesh)) { SetMoving(false); }
		return;
	}

	// 乗っていたものがなくなったら、落とし直す
	supportTimer -= TimeScale::Get();
	if (supportTimer > 0.0f) { return; }
	supportTimer = SUPPORT_INTERVAL;

	if (motion.IsSupportLost(trans, this)) { ResumeFall(); }
}
void CuttableActor::StartGlow(const CutPlane& plane)
{
	glowPlane = plane;
	glowHeat = 1.0f;

	glowDepth = 0.0f;
	for (const CutVertex& v : mesh.vertices) { glowDepth = (std::max)(glowDepth, plane.Distance(v.pos)); }

	BuildGlow(mesh, plane);
}

void CuttableActor::BuildGlow(const CutMesh& source, const CutPlane& plane)
{
	glow.clear();

	const float scale = (std::max)(0.0001f, std::abs(trans.scale.x));

	// 断面から、光が届く幅（ローカル）
	const float width = (std::max)(GLOW_WIDTH_MIN, (std::min)(GLOW_WIDTH_MAX, glowDepth * scale * GLOW_WIDTH_RATE)) / scale;

	// 光が届く所だけを切り出す（切れないときは、全体が届く範囲にある）
	CutMesh outside;
	CutMesh inside;
	const bool cut = MeshCutter::Cut(source, CutPlane(plane.point + plane.normal * width, plane.normal), outside, inside);
	const CutMesh& band = cut ? inside : source;

	// 元の面とちらつかないように、少し浮かせる
	const float lift = GLOW_LIFT / scale;

	for (const CutSubMesh& sub : band.subMeshes) {
		for (size_t i = 0; i + 2 < sub.indices.size(); i += 3) {

			GlowVertex triangle[3];
			bool visible = false;

			for (int k = 0; k < 3; k++) {
				const CutVertex& v = band.vertices[sub.indices[i + k]];
				triangle[k].pos = v.pos + v.normal * lift;
				triangle[k].rate = (std::max)(0.0f, (std::min)(1.0f, 1.0f - plane.Distance(v.pos) / width));
				if (triangle[k].rate > 0.01f) { visible = true; }
			}

			if (visible) { glow.insert(glow.end(), triangle, triangle + 3); }
		}
	}
}

float CuttableActor::GetLowestHeight(void) const
{
	if (mesh.vertices.empty()) { return trans.pos.y; }

	const MATRIX worldMat = trans.GetWorldMatrix();

	float lowest = VTransform(mesh.vertices[0].pos.ToVECTOR(), worldMat).y;
	for (const CutVertex& v : mesh.vertices) { lowest = (std::min)(lowest, VTransform(v.pos.ToVECTOR(), worldMat).y); }

	return lowest;
}

void CuttableActor::DrawGlow(void)
{
	if (glow.empty() || glowHeat <= 0.0f) { return; }

	glowVertices.resize(glow.size());
	for (size_t i = 0; i < glow.size(); i++) {

		VERTEX3D& dst = glowVertices[i];
		dst = VERTEX3D{};
		dst.pos = glow[i].pos.ToVECTOR();
		dst.norm = VGet(0.0f, 1.0f, 0.0f);
		dst.dif = HeatColor(glowHeat * glow[i].rate);
		dst.spc = GetColorU8(0, 0, 0, 0);
	}

	// 自分で光っているので、ライトの影響を受けない
	SetUseLighting(FALSE);
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);

	DrawPolygon3D(glowVertices.data(), static_cast<int>(glowVertices.size() / 3), DX_NONE_GRAPH, TRUE);

	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	SetUseLighting(TRUE);
}

void CuttableActor::SubUpdate(void)
{
	// 断面が冷めていく
	if (glowHeat > 0.0f) { glowHeat -= TimeScale::Get() / GLOW_TIME; }

	// 残る断片は消えない
	if (remaining) {
		UpdateRemaining();
		return;
	}

	if (!flying) { return; }

	flyTime += TimeScale::Get();

	// 落ちる
	if (falling) {
		fallSpeed += FALL_GRAVITY * TimeScale::Get();
		trans.pos.y -= fallSpeed * TimeScale::Get();
	}

	// ゆっくり回る
	if (spinSpeed != 0.0f) {

		const Quaternion step = Quaternion::FromAxisAngle(spinAxis, spinSpeed * TimeScale::Get());

		trans.SetRotation((step * trans.rotation).Normalized());
	}

	// 縮み始めの時間を過ぎたら、消えるまで縮める
	if (flyTime >= SHRINK_START_TIME) {

		const float before = GetLowestHeight();

		const float rate = (flyTime - SHRINK_START_TIME) / (VANISH_TIME - SHRINK_START_TIME);
		trans.scale = launchScale * (std::max)(0.0f, 1.0f - rate);

		// 中心に向かって縮むと底が浮き上がって見えるので、底の高さを変えない
		trans.pos.y += before - GetLowestHeight();
	}

	// 消える時間になったら、描画と判定を止める
	if (flyTime >= VANISH_TIME) {

		flying = false;
		vanished = true;

		SetIsDraw(false);
		SetJudgeFlg(false);
	}
}

Vector3 CuttableActor::RecenterMesh(CutMesh& target)
{
	if (target.vertices.empty()) { return Vector3(); }

	Vector3 minPos = target.vertices[0].pos;
	Vector3 maxPos = target.vertices[0].pos;

	for (const CutVertex& v : target.vertices) {

		minPos.x = (std::min)(minPos.x, v.pos.x);
		minPos.y = (std::min)(minPos.y, v.pos.y);
		minPos.z = (std::min)(minPos.z, v.pos.z);

		maxPos.x = (std::max)(maxPos.x, v.pos.x);
		maxPos.y = (std::max)(maxPos.y, v.pos.y);
		maxPos.z = (std::max)(maxPos.z, v.pos.z);
	}

	const Vector3 center = (minPos + maxPos) * 0.5f;

	for (CutVertex& v : target.vertices) { v.pos = v.pos - center; }

	return center;
}

void CuttableActor::DrawShadow(void)
{
	if (!GetIsDraw()) { return; }

	MATRIX worldMat = trans.GetWorldMatrix();
	SetTransformToWorld(&worldMat);
	DrawBatches();

	MATRIX identMat = MGetIdent();
	SetTransformToWorld(&identMat);
}

void CuttableActor::SubDraw(void)
{
	if (batches.empty()) { return; }

	// MeshColliderと同じワールド行列で描画する（見た目と当たり判定を一致させる）
	MATRIX worldMat = trans.GetWorldMatrix();
	SetTransformToWorld(&worldMat);

	if (shadowDrawEnabled && ReceivesShadow())
	{
		DrawBatchesWithShadow();

		// 光る断面はいつもの描画なので、影を外す(付けたままだと黒くなる)
		SetUseShadowMap(0, -1);
	}
	else
	{
		DrawBatches();
	}

	DrawGlow();

	// 変換行列を元に戻す（他の描画へ影響させない）
	MATRIX identMat = MGetIdent();
	SetTransformToWorld(&identMat);
}

void CuttableActor::DrawBatches(void)
{
	for (DrawBatch& batch : batches) {

		const int texture = GetTexture(batch.materialIndex);

		if (!batch.indices16.empty()) {

			DrawPolygonIndexed3D(
				drawVertices.data(),
				static_cast<int>(drawVertices.size()),
				batch.indices16.data(),
				static_cast<int>(batch.indices16.size() / 3),
				texture,
				TRUE
			);
		}
		else if (!batch.expanded.empty()) {

			DrawPolygon3D(
				batch.expanded.data(),
				static_cast<int>(batch.expanded.size() / 3),
				texture,
				TRUE
			);
		}
	}
}

void CuttableActor::DrawBatchesWithShadow(void)
{
	ShaderResourceManager& manager = ShaderResourceManager::GetIns();

	// ワールド行列をシェーダーへ渡す(MeshColliderと同じ行列。見た目と当たり判定を一致させる)
	const MATRIX worldMat = trans.GetWorldMatrix();
	float* param = static_cast<float*>(GetBufferShaderConstantBuffer(shadowConstantBuffer));
	for (int row = 0; row < 4; row++) {
		for (int col = 0; col < 4; col++) { param[row * 4 + col] = worldMat.m[row][col]; }
	}
	UpdateShaderConstantBuffer(shadowConstantBuffer);
	SetShaderConstantBuffer(shadowConstantBuffer, DX_SHADERTYPE_VERTEX, 4);

	SetUseVertexShader(manager.GetVertexShader(VERTEX_SHADER_TYPE::CutMeshShadow));
	SetUsePixelShader(manager.GetPixelShader(PIXEL_SHADER_TYPE::CutMeshShadow));

	for (DrawBatch& batch : batches) {

		// テクスチャのない面は白いテクスチャにする(前に使ったテクスチャが残らないように)
		const int texture = GetTexture(batch.materialIndex);
		SetUseTextureToShader(0, (texture != DX_NONE_GRAPH) ? texture : whiteTexture);

		if (!batch.indices16.empty()) {

			DrawPolygonIndexed3DToShader(
				shaderVertices.data(),
				static_cast<int>(shaderVertices.size()),
				batch.indices16.data(),
				static_cast<int>(batch.indices16.size() / 3)
			);
		}
		else if (!batch.shaderExpanded.empty()) {

			DrawPolygon3DToShader(
				batch.shaderExpanded.data(),
				static_cast<int>(batch.shaderExpanded.size() / 3)
			);
		}
	}

	SetUseTextureToShader(0, -1);
	SetUseVertexShader(-1);
	SetUsePixelShader(-1);
	SetShaderConstantBuffer(-1, DX_SHADERTYPE_VERTEX, 4);
}

bool CuttableActor::ReceivesShadow(void) const
{
	// 半透明で描く物は、シェーダーで薄くできないので受けない
	return shadowConstantBuffer >= 0 && GetDrawType() == ACTOR_DRAW_TYPE::Default;
}

void CuttableActor::CreateShadowResources(void)
{
	// 場面の切り替えで重なっても、最後の解放まで残す
	++shadowRefCount;
	if (shadowConstantBuffer >= 0) { return; }

	ShaderResourceManager& manager = ShaderResourceManager::GetIns();
	manager.CreateVertexShader(VERTEX_SHADER_TYPE::CutMeshShadow);
	manager.CreatePixelShader(PIXEL_SHADER_TYPE::CutMeshShadow);

	// ワールド行列(4x4)
	shadowConstantBuffer = CreateShaderConstantBuffer(sizeof(float) * 16);

	whiteTexture = MakeScreen(4, 4, FALSE);
	FillGraph(whiteTexture, 255, 255, 255);
}

void CuttableActor::DeleteShadowResources(void)
{
	if (shadowRefCount <= 0) { return; }
	if (--shadowRefCount > 0) { return; }

	if (shadowConstantBuffer >= 0) { DeleteShaderConstantBuffer(shadowConstantBuffer); shadowConstantBuffer = -1; }
	if (whiteTexture >= 0) { DeleteGraph(whiteTexture); whiteTexture = -1; }
	shadowDrawEnabled = false;
}

void CuttableActor::SubRelease(void)
{
	// コライダー本体はActorBase::Releaseで解放される
	meshCollider = nullptr;

	mesh.Clear();
	textures.clear();
	drawVertices.clear();
	shaderVertices.clear();
	batches.clear();
}

void CuttableActor::RebuildCollider(void)
{
	// Load前（コライダー未生成）なら、Init後に作り直すので何もしない
	if (meshCollider == nullptr) { return; }

	std::vector<Vector3> positions;
	std::vector<unsigned int> indices;
	mesh.ToPositionsAndIndices(positions, indices);

	// 三角形が無いときはfalseが返り、コライダーは空になる
	meshCollider->Setup(positions, indices);
}

void CuttableActor::BuildDrawBatches(const CutMesh& source)
{
	drawVertices.clear();
	shaderVertices.clear();
	batches.clear();

	if (source.vertices.empty()) { return; }

	// 頂点配列を作る
	drawVertices.resize(source.vertices.size());

	for (size_t i = 0; i < source.vertices.size(); i++) {

		const CutVertex& src = source.vertices[i];
		VERTEX3D& dst = drawVertices[i];

		dst.pos = src.pos.ToVECTOR();
		dst.norm = src.normal.ToVECTOR();

		dst.dif = GetColorU8(ToByte(src.color.r), ToByte(src.color.g), ToByte(src.color.b), ToByte(src.color.a));
		dst.spc = GetColorU8(0, 0, 0, 0);

		dst.u = src.u;
		dst.v = src.v;

		dst.su = 0.0f;
		dst.sv = 0.0f;
	}

	// 影を受けるシェーダー用にも、同じ頂点を作る
	shaderVertices.resize(drawVertices.size());

	for (size_t i = 0; i < drawVertices.size(); i++) {

		const VERTEX3D& src = drawVertices[i];
		VERTEX3DSHADER& dst = shaderVertices[i];
		dst = VERTEX3DSHADER{};

		dst.pos = src.pos;
		dst.norm = src.norm;
		dst.dif = src.dif;
		dst.spc = src.spc;
		dst.u = src.u;
		dst.v = src.v;
	}

	// 16bitインデックスで頂点を指せるか
	const bool useIndex16 = source.vertices.size() <= INDEX16_VERTEX_MAX;

	// マテリアルごとに描画データを作る
	for (const CutSubMesh& sub : source.subMeshes) {

		if (sub.indices.size() < 3) { continue; }

		DrawBatch batch;
		batch.materialIndex = sub.materialIndex;

		const size_t indexNum = sub.indices.size() / 3 * 3;

		if (useIndex16) {
			batch.indices16.reserve(indexNum);
			for (size_t i = 0; i < indexNum; i++) {
				batch.indices16.push_back(static_cast<unsigned short>(sub.indices[i]));
			}
		}
		else {
			batch.expanded.reserve(indexNum);
			for (size_t i = 0; i < indexNum; i++) {
				batch.expanded.push_back(drawVertices[sub.indices[i]]);
				batch.shaderExpanded.push_back(shaderVertices[sub.indices[i]]);
			}
		}

		batches.push_back(std::move(batch));
	}
}

int CuttableActor::GetTexture(int materialIndex) const
{
	const auto it = textures.find(materialIndex);

	return (it != textures.end()) ? it->second : DX_NONE_GRAPH;
}
