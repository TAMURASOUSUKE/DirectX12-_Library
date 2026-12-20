#pragma once
#include "NavigationType.h"

class NavAirSystem;
class NavigationSystem;

// 相手の周りで立つ場所を選ぶ
namespace NavPositionFinder
{
	// 歩ける面の上から選ぶ
	bool FindGroundPosition(NavigationSystem& _ground, NavMeshHandle _navMesh, const NavPositionDesc& _desc, const NavPositionTest& _test, Vector3& _outPoint);

	// 飛べる空間の中から選ぶ
	bool FindAirPosition(NavAirSystem& _sky, NavAirHandle _airSpace, const NavPositionDesc& _desc, const NavPositionTest& _test, Vector3& _outPoint);
}
