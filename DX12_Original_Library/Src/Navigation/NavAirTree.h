#pragma once
#include <vector>
#include "NavAirInternalType.h"

// 飛べる空間の八分木をたどる
namespace NavAirTree
{
	// 位置を一番細かいマスの番号へ直す(範囲の外ならfalse)
	bool ToCell(const NavAirData& _air, const Vector3& _position, NavAirCell& _outCell);

	// 箱の中心の位置を返す
	Vector3 GetCenter(const NavAirData& _air, const NavAirCell& _cell);

	// 箱の1辺の長さを返す
	float GetLength(const NavAirData& _air, const NavAirCell& _cell);

	// マスを含む一番大きい空きの箱を探す(埋まっているならfalse)
	bool FindFreeCell(const NavAirData& _air, int _x, int _y, int _z, NavAirCell& _outCell);

	// 面で接している空きの箱を全部集める
	void CollectNeighbors(const NavAirData& _air, const NavAirCell& _cell, std::vector<NavAirCell>& _outCells);

	// 2つの点の間に埋まっているマスが無いかを調べる
	bool IsLineClear(const NavAirData& _air, const Vector3& _start, const Vector3& _goal);

	// 一番近い空きのマスの中心を探す
	bool FindNearestPoint(const NavAirData& _air, const Vector3& _position, float _range, Vector3& _outPoint);
}
