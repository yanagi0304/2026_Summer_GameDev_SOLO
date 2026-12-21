#include "Grasshopper.h"

#include "../../Common/DataLoad/BattleParameter.h"

#include "../../../Utility/Utility.h"

#include "../../../Manager/Input/InputManager.h"

#include "../../Common/Collider/BoxCollider.h"
#include "../../../Manager/Camera/CurrentCamera.h"

Grasshopper::Grasshopper(const Transform& ownerTrans, const std::function<void(bool)>& onLaunchedPlayer, const DecreaseTrionFunc& decreaseTrion)
	:
	WeaponBase(ownerTrans, "Data/Parameter/Weapon/Grasshopper/", decreaseTrion),
	tiltPitch_(0),
	tiltRoll_(0),
	onLaunchedPlayer(onLaunchedPlayer)
{
}

void Grasshopper::Load(void)
{
	// ファイルからの読み込みは重い(1回60ms以上)ので、最初の1回だけ読み、あとは複製する
	static int sourceModel = -1;
	if (sourceModel < 0) {
		// 複製元は非同期読み込み中だと使えないため、ここだけ同期で読む
		const int prevAsync = GetUseASyncLoadFlag();
		SetUseASyncLoadFlag(FALSE);
		sourceModel = MV1LoadModel("Data/Model/Weapon/Grasshopper.mv1");
		SetUseASyncLoadFlag(prevAsync);
	}
	trans.Duplicate(sourceModel);

	AddCollider(new BoxCollider(COLLIDER_TAG::Grasshopper, GetParameterToVector3("Collider", "Size")));

	SetJudgeFlg(false);
	// 動的オブジェクトとしての処理を有効にする
	SetColliderMobility(COLLIDER_MOBILITY::Movable);
	SetIsDraw(false);

	SetContactResponseEnabled(false);
	
}

void Grasshopper::OnCollision(COLLIDER_TAG ownTag, const ColliderBase& other, const CollisionResult& result)
{

	if (other.GetTag() != COLLIDER_TAG::Player && other.GetTag() != COLLIDER_TAG::Enemy) { return; }

	// 飛ばす速度ベクトル
	const Vector3 launchVelocity = GetLaunchVelocity();
	const Vector3 launchDir = launchVelocity.Normalized();
	other.GetActor()->Launch(launchVelocity);

	// プレイヤーなら、専用のステートに入れる(真上なら最初から移動できる)
	const bool isStraightUp = launchDir.y > 0.99f;
	if (other.GetTag() == COLLIDER_TAG::Player && onLaunchedPlayer) { onLaunchedPlayer(isStraightUp); }
}

void Grasshopper::OnEquip(void)
{
	SetJudgeFlg(false);
	// 動的オブジェクトとしての処理を有効にする
	SetColliderMobility(COLLIDER_MOBILITY::Movable);
	SetIsDraw(false);
}

void Grasshopper::OnUnequip(void)
{
	SetJudgeFlg(false);
	SetIsDraw(false);
}

Vector3 Grasshopper::GetLaunchVelocity(void) const
{
	return Vector3(VNorm(VTransformSR(VGet(0.0f, 1.0f, 0.0f), rotationMat))) * LAUNCH_SPEED;
}

void Grasshopper::PlaceToward(const Vector3& dir, float tiltDeg)
{
	// 位置と見た目は普通に出してから、傾きだけ指定の向きにする
	Place(Vector3());

	const Vector3 flat(dir.x, 0.0f, dir.z);
	if (flat.LengthSq() < 1.0e-6f) { return; }

	// 真上を、指定の方向へ倒す
	const Quaternion tilt = Quaternion::FromAxisAngle(Vector3(0.0f, 1.0f, 0.0f).Cross(flat.Normalized()), Deg2Rad(tiltDeg));
	rotationMat = tilt.ToMatrix();
	trans.SetRotation(tilt);
}

void Grasshopper::Hide(void)
{
	SetIsDraw(false);
	SetJudgeFlg(false);
}

void Grasshopper::Create(void)
{
	// 入力の方向へ、カメラから見て傾ける
	Vector3 input = InputVec();
	input.TransMatOwn(MGetRotY(CurrentCamera::Get().GetRotation().GetYaw()));

	Place(input);
}

void Grasshopper::Place(const Vector3& tilt)
{
	SetIsDraw(true);
	SetJudgeFlg(true);
	UseTrion(BattleParameter::Get("GrasshopperCost"));
	// 動的オブジェクトとしての処理を有効にする
	SetColliderMobility(COLLIDER_MOBILITY::Movable);
	MV1SetOpacityRate(trans.model, 0.4f);

	// オーナーの回転に合わせてローカル位置を回転
	trans.pos =
		ownerTrans.pos +
		ownerTrans.VTrans(
			Vector3::YZonly(1.0f, 0.0f)
		);
	static constexpr float TILT_MAX_DEG = 40.0f;

	const Quaternion tiltX = Quaternion::FromRotationX(Deg2Rad(tilt.z * TILT_MAX_DEG));
	const Quaternion tiltZ = Quaternion::FromRotationZ(Deg2Rad(-tilt.x * TILT_MAX_DEG));

	// ローカル回転を合成
	const Quaternion localRotation = tiltZ * tiltX;
	rotationMat = localRotation.ToMatrix();

	trans.SetRotation(
		Quaternion::FromMatrix(rotationMat)
	);
}

void Grasshopper::SubInit(void)
{
	trans.scale = Vector3(GetParameter("Init", "scale"));
	SetIsDraw(false);
	SetJudgeFlg(false);

	// 動的オブジェクトとしての処理を有効にする
	SetColliderMobility(COLLIDER_MOBILITY::Movable);
}

void Grasshopper::SubUpdate(void)
{
	// メイン(右手)とサブ(左手)で、使うボタンが違う
	const KEY_TYPE key = GetHand() == HAND::Left ? KEY_TYPE::PlayerSub : KEY_TYPE::PlayerMain;
	if (userControl_ && Input::GetIns().GetInfo(key).down)
	{
		Create();
	}

}

void Grasshopper::SubDraw(void)
{
}

void Grasshopper::SubRelease(void)
{
}

Vector3 Grasshopper::InputVec(void) const
{
	// 返却用一時変数
	Vector3 vec = Vector3();

	// コントローラーの入力を取得
	vec = Input::GetIns().GetLeftStickVec(false).ToVector3XZInvertY();

	// 入力がなければ次にキーボードの入力を取得
	if (vec == 0.0f) {
		if (Input::GetIns().GetInfo(KEY_TYPE::PlayerMoveRight).now) { vec.x++; }
		if (Input::GetIns().GetInfo(KEY_TYPE::PlayerMoveLeft).now) { vec.x--; }
		if (Input::GetIns().GetInfo(KEY_TYPE::PlayerMoveFront).now) { vec.z++; }
		if (Input::GetIns().GetInfo(KEY_TYPE::PlayerMoveBack).now) { vec.z--; }
		vec.Normalize();
	}

	return vec;
}