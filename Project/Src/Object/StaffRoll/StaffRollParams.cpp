#include "StaffRollParams.h"

#include <filesystem>

#include "../Common/DataLoad/ParameterLoad.h"

namespace
{
	constexpr const char* PARAMETER_PATH = "Data/Parameter/StaffRoll/";
	constexpr const char* PARAMETER_FILE = "StaffRoll";
}

void StaffRollParams::Load(void)
{
	// フォルダが無いと ParameterLoad が例外を投げるので、先に確かめる
	if (!std::filesystem::exists(PARAMETER_PATH)) { return; }

	const ParameterLoad parameter(PARAMETER_PATH);

	// 項目があれば読み、無ければ初期値のまま
	const auto readF = [&](const char* name, float& value) {
		if (parameter.IsParameterExist(PARAMETER_FILE, name)) { value = parameter.GetParameter(PARAMETER_FILE, name); }
		};
	const auto readI = [&](const char* name, int& value) {
		if (parameter.IsParameterExist(PARAMETER_FILE, name)) { value = parameter.GetParameterToInt(PARAMETER_FILE, name); }
		};

	readF("CameraDistance", cameraDistance);
	readF("CameraFov", cameraFov);

	readI("CellSize", cellSize);

	readF("TitleBlockSize", titleBlockSize);
	readF("RoleBlockSize", roleBlockSize);
	readF("NameBlockSize", nameBlockSize);
	readF("BlockGap", blockGap);
	readF("BlockDepthRate", blockDepthRate);
	readF("TitleLineHeight", titleLineHeight);
	readF("RoleLineHeight", roleLineHeight);
	readF("NameLineHeight", nameLineHeight);
	readF("SpaceHeight", spaceHeight);

	readF("ScrollSpeed", scrollSpeed);
	readF("FloorMargin", floorMargin);

	readF("BounceHeight", bounceHeight);
	readI("BounceTime", bounceTime);
	readF("ShakeStrength", shakeStrength);
	readI("ShakeTime", shakeTime);

	readI("Division", division);
	readI("FragmentMax", fragmentMax);
	readF("FragmentGravity", fragmentGravity);
	readF("FragmentUpMin", fragmentUpMin);
	readF("FragmentUpMax", fragmentUpMax);
	readF("FragmentSide", fragmentSide);
	readF("FragmentRandom", fragmentRandom);
	readF("FragmentRotMin", fragmentRotMin);
	readF("FragmentRotMax", fragmentRotMax);
	readI("FragmentLife", fragmentLife);
	readI("FragmentFade", fragmentFade);

	readF("PlayerHeight", playerHeight);
	readF("PlayerWidth", playerWidth);
	readF("PlayerModelHeight", playerModelHeight);
	readF("MoveSpeed", moveSpeed);
	readF("JumpSpeed", jumpSpeed);
	readF("Gravity", gravity);
	readF("MaxFallSpeed", maxFallSpeed);
	readF("JumpCutRate", jumpCutRate);
	readF("StepUp", stepUp);
	readF("TurnSpeed", turnSpeed);

	readI("AsteroidCount", asteroidCount);
	readI("AsteroidCooldown", asteroidCooldown);
	readI("AsteroidMax", asteroidMax);
	readF("AsteroidSize", asteroidSize);
	readF("AsteroidStartSpeed", asteroidStartSpeed);
	readF("AsteroidAccel", asteroidAccel);
	readF("AsteroidMaxSpeed", asteroidMaxSpeed);
	readF("AsteroidSpeedSpread", asteroidSpeedSpread);
	readF("AsteroidSpreadDeg", asteroidSpreadDeg);
	readF("AsteroidRange", asteroidRange);
	readF("AsteroidSpin", asteroidSpin);

	// 0以下だと割り算や配列の確保で壊れる値は、最低1にしておく
	if (cellSize < 1) { cellSize = 1; }
	if (division < 1) { division = 1; }
	if (bounceTime < 1) { bounceTime = 1; }
	if (fragmentFade < 1) { fragmentFade = 1; }
}
