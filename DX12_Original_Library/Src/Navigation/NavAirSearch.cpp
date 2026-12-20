#include <algorithm>
#include <cstddef>
#include "NavigationInternalConstant.h"
#include "NavAirTree.h"
#include "NavAirSearch.h"

namespace
{
	constexpr float ESTIMATE_WEIGHT{ 2.0f }; // 目的地までの見積もりの重み(1なら最短で 大きいほど目的地へ急ぐので調べる箱が減る)
	constexpr float SNAP_CELL_COUNT{ 4.0f }; // 始点と目的地を空きへ寄せる時に探すマスの数
	constexpr std::size_t SMOOTH_POINT_COUNT{ 64 }; // まっすぐに直す時に1回で先を見る点の数(全部見ると点の数の2乗で重くなる)
	constexpr int KEY_AXIS_BITS{ 12 }; // 箱を1つの数にする時の1軸のビットの数
}

namespace
{
	// 箱を重ならない1つの数にする 段 X Y Zを12ビットずつずらして並べる
	std::uint64_t ToKey(const NavAirCell& _cell)
	{
		std::uint64_t key{ static_cast<std::uint64_t>(_cell.level) };
		key = key << KEY_AXIS_BITS | static_cast<std::uint64_t>(_cell.x);
		key = key << KEY_AXIS_BITS | static_cast<std::uint64_t>(_cell.y);
		key = key << KEY_AXIS_BITS | static_cast<std::uint64_t>(_cell.z);
		return key;
	}

	// 隣り合う2つの箱の境目の面の上で通る点を返す
	Vector3 GetGatePoint(const NavAirData& _air, const NavAirSearchNode& _a, const NavAirSearchNode& _b)
	{
		// 小さい箱の点を大きい箱の中へ押し込むと 2つが触れている面の上に来る 中心どうしを直接結ぶと小さい箱の面の外を通ることがある
		const NavAirSearchNode& small{ _a.cell.level <= _b.cell.level ? _a : _b };
		const NavAirSearchNode& large{ _a.cell.level <= _b.cell.level ? _b : _a };
		const Vector3 center{ NavAirTree::GetCenter(_air, large.cell) };
		const float half{ NavAirTree::GetLength(_air, large.cell) * 0.5f };
		return Vector3{ std::clamp(small.position.x, center.x - half, center.x + half), std::clamp(small.position.y, center.y - half, center.y + half), std::clamp(small.position.z, center.z - half, center.z + half) };
	}

	// scoreが小さい物を先頭にするための比べ方
	bool IsLater(const NavAirOpenNode& _a, const NavAirOpenNode& _b)
	{
		return _a.score > _b.score;
	}
}

bool NavAirSearch::Begin(const NavAirData& _air, const Vector3& _start, const Vector3& _goal)
{
	searchNodes.clear();
	openNodes.clear();
	nodeIndices.clear();
	nearest = 0;
	closedCount = 0;
	isStraight = false;
	isReached = false;

	// 地面の近くにいる体は太らせた地形に入っていることがあるので近くの空きへ寄せる
	const float range{ _air.desc.radius + _air.desc.cellSize * SNAP_CELL_COUNT };
	if (!NavAirTree::FindNearestPoint(_air, _start, range, start) || !NavAirTree::FindNearestPoint(_air, _goal, range, goal)) return false;
	nearestDistance = Vector3::DistanceSquared(start, goal);

	// 空の大部分は開けているので 先にまっすぐ飛べるかを見て検索を省く
	if (NavAirTree::IsLineClear(_air, start, goal))
	{
		isStraight = true;
		isReached = true;
		return true;
	}

	NavAirCell startCell{};
	NavAirCell goalCell{};
	if (!NavAirTree::ToCell(_air, start, startCell) || !NavAirTree::ToCell(_air, goal, goalCell)) return false;
	if (!NavAirTree::FindFreeCell(_air, startCell.x, startCell.y, startCell.z, startCell)) return false;
	if (!NavAirTree::FindFreeCell(_air, goalCell.x, goalCell.y, goalCell.z, goalCell)) return false;
	goalKey = ToKey(goalCell);
	Open(startCell, start, -1, 0.0f);
	return true;
}

bool NavAirSearch::Step(const NavAirData& _air, int _count)
{
	if (isReached) return true; // 目的の箱についているなら調べない
	for (int i{ 0 }; i < _count; i++)
	{
		// 調べる物が無くなったか上限まで調べたなら 一番近くまで行ける並びで終える
		if (openNodes.empty() || closedCount >= MAX_NAV_AIR_OPEN_COUNT) return true;

		// 一番よさそうな候補を取り出す
		std::pop_heap(openNodes.begin(), openNodes.end(), IsLater);
		const int current{ openNodes.back().index };
		openNodes.pop_back();
		if (searchNodes[current].isClosed) continue; // 後で短い道が見つかって積み直された古い候補
		searchNodes[current].isClosed = true;
		closedCount++;

		const NavAirSearchNode node{ searchNodes[current] }; // 下で並びが伸びて引っ越すので写しを使う
		if (ToKey(node.cell) == goalKey)
		{
			nearest = current;
			isReached = true;
			return true;
		}
		const float distance{ Vector3::DistanceSquared(node.position, goal) };
		if (distance < nearestDistance)
		{
			nearestDistance = distance;
			nearest = current;
		}

		NavAirTree::CollectNeighbors(_air, node.cell, neighbors);
		for (const NavAirCell& neighbor : neighbors)
		{
			// 通る点は箱の中心 目的地の箱だけは目的地そのもの
			const Vector3 position{ ToKey(neighbor) == goalKey ? goal : NavAirTree::GetCenter(_air, neighbor) };
			Open(neighbor, position, current, node.cost + Vector3::Distance(node.position, position));
		}
	}
	return false;
}

void NavAirSearch::Finish(const NavAirData& _air, NavPath& _outPath)
{
	_outPath.points.clear();
	_outPath.isReached = isReached;
	if (isStraight)
	{
		_outPath.points = { start, goal };
		return;
	}
	if (searchNodes.empty()) return;

	// 最後の箱から1つ前をたどると逆順に並ぶので 後でひっくり返す
	roughPoints.clear();
	for (int i{ nearest }; i >= 0; i = searchNodes[i].parent)
	{
		roughPoints.push_back(searchNodes[i].position);
		const int parent{ searchNodes[i].parent };
		if (parent >= 0) roughPoints.push_back(GetGatePoint(_air, searchNodes[i], searchNodes[parent]));
	}
	std::reverse(roughPoints.begin(), roughPoints.end());

	// 箱の中心をつないだ線は曲がりが多いので まっすぐ飛べる一番先の点まで飛ばす
	std::size_t current{ 0 };
	_outPath.points.push_back(roughPoints[0]);
	while (current + 1 < roughPoints.size())
	{
		std::size_t next{ std::min(current + SMOOTH_POINT_COUNT, roughPoints.size() - 1) };
		while (next > current + 1 && !NavAirTree::IsLineClear(_air, roughPoints[current], roughPoints[next]))
		{
			next--;
		}
		_outPath.points.push_back(roughPoints[next]);
		current = next;
	}
}

void NavAirSearch::Open(const NavAirCell& _cell, const Vector3& _position, int _parent, float _cost)
{
	const std::uint64_t key{ ToKey(_cell) };
	int index{ static_cast<int>(searchNodes.size()) };
	const auto found{ nodeIndices.find(key) };
	if (found == nodeIndices.end())
	{
		nodeIndices.emplace(key, index);
		searchNodes.push_back(NavAirSearchNode{ _position, _cell, _cost, _parent, false });
	}
	else
	{
		index = found->second;
		NavAirSearchNode& node{ searchNodes[index] };
		if (node.isClosed || node.cost <= _cost) return; // 前の道の方が短い
		node.parent = _parent;
		node.cost = _cost;
	}
	openNodes.push_back(NavAirOpenNode{ _cost + Vector3::Distance(_position, goal) * ESTIMATE_WEIGHT, index });
	std::push_heap(openNodes.begin(), openNodes.end(), IsLater);
}
