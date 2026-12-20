#pragma once
#include <vector>
#include "NavigationType.h"

class NavAirSystem;

// 決まった点を順に通る空の道筋を作る
namespace NavRouteBuilder
{
	// 点を滑らかな曲線でつなぎ 地形に当たる区間だけ空の経路で置き換える
	bool BuildAirRoute(NavAirSystem& _sky, NavAirHandle _airSpace, const std::vector<Vector3>& _controlPoints, bool _isLoop, NavPath& _outPath);
}
