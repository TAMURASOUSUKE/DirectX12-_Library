#pragma once
#include "NavigationType.h"

class NavAirSystem;
class NavigationSystem;

// 地上と空のつなぎ目を探す
namespace NavLinkFinder
{
	// 位置の近くで離着陸できる点を探す(地面の上に立てて 真上が空いている所)
	bool FindLink(NavigationSystem& _ground, NavAirSystem& _sky, NavMeshHandle _navMesh, NavAirHandle _airSpace, const Vector3& _position, float _range, NavLink& _outLink);

	// 縁の先へ飛び降りた時に落ちる先を探す
	bool FindDropPoint(NavigationSystem& _ground, NavMeshHandle _navMesh, const Vector3& _position, const Vector3& _direction, float _maxDrop, Vector3& _outPoint);
}
