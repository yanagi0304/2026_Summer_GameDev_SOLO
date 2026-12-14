#pragma once

#include <string>

#include "ParameterLoad.h"

// 攻撃力とトリオン消費の表(プレイヤーも敵も、この表の値を使う)
// 中身は Data/Parameter/Battle/BattleParameterEdit.xlsm で編集し、Init.csv に出力する
class BattleParameter
{
public:

	// 値を取得する(最初に呼んだ時に、ファイルを読み込む)
	static float Get(const std::string& key)
	{
		static const ParameterLoad table("Data/Parameter/Battle/");
		return table.GetParameter("Init", key);
	}

private:

	BattleParameter(void) = delete;
};