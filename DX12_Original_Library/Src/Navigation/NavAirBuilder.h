#pragma once
#include <string>
#include "NavAirInternalType.h"

// 地形の三角形から飛べる空間の八分木を作る
namespace NavAirBuilder
{
	// 体の半径だけ地形を太らせて飛べる空間を作る 時間がかかるのでゲーム中には呼ばない
	bool Build(const NavGeometry& _geometry, const NavAirDesc& _desc, NavAirData& _outData, std::string& _outError);
}
