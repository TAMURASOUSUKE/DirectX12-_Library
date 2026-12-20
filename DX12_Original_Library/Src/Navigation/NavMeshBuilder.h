#pragma once
#include <string>
#include "NavigationInternalType.h"

// 地形の三角形から歩ける面を作る
namespace NavMeshBuilder
{
	// 体の種類に合わせて歩ける面を作る 時間がかかるのでゲーム中には呼ばない
	bool Build(const NavGeometry& _geometry, const NavAgentDesc& _agent, NavMeshBuildData& _outData, std::string& _outError);
}
