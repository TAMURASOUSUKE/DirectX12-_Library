#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include "NavigationInternalConstant.h"
#include "NavAirTree.h"

namespace
{
	constexpr float LINE_STEP_RATE{ 0.001f }; // 箱の境目を越える時に足す長さ(マスの1辺に対する割合)
	constexpr int AXIS_COUNT{ 3 }; // 軸の数
}

namespace
{
	// 葉の中のマスのビットの番号を返す x yzをそれぞれ2ビットずつ使うので0から63になる
	int ToLeafBit(int _x, int _y, int _z)
	{
		return (_x & 3) | (_y & 3) << 2 | (_z & 3) << 4;
	}

	// 葉の中の2x2x2のマスが全部空いているかを調べる
	bool IsLeafBlockFree(std::uint64_t _leaf, int _x, int _y, int _z)
	{
		for (int i{ 0 }; i < 8; i++)
		{
			// 番号の最下位のビットを落とすと2x2x2の先頭のマスになる
			const int bit{ ToLeafBit((_x & ~1) + (i & 1), (_y & ~1) + (i >> 1 & 1), (_z & ~1) + (i >> 2)) };
			if (_leaf >> bit & 1) return false;
		}
		return true;
	}

	// 節の中で 指定した面に触れている空きの箱を集める
	void CollectFace(const NavAirData& _air, std::uint32_t _node, const NavAirCell& _cell, int _axis, int _side, std::vector<NavAirCell>& _outCells)
	{
		const NavAirNode& node{ _air.nodes[_node] };
		if (node.kind == NavAirNodeKind::Solid) return;
		if (node.kind == NavAirNodeKind::Free)
		{
			_outCells.push_back(_cell);
			return;
		}
		if (node.kind == NavAirNodeKind::Branch)
		{
			// 子の番号の1 2 4の位がX Y Zの側を表すので 面に触れている4つだけを見る
			for (int i{ 0 }; i < 8; i++)
			{
				if ((i >> _axis & 1) != _side) continue;
				const NavAirCell child{ _cell.level - 1, _cell.x * 2 + (i & 1), _cell.y * 2 + (i >> 1 & 1), _cell.z * 2 + (i >> 2) };
				CollectFace(_air, node.index + i, child, _axis, _side, _outCells);
			}
			return;
		}

		// 葉は2x2x2の塊が空いていれば塊で そうでなければマスで集める
		const std::uint64_t leaf{ _air.leaves[node.index] };
		for (int i{ 0 }; i < 8; i++)
		{
			if ((i >> _axis & 1) != _side) continue;
			const NavAirCell block{ 1, _cell.x * 2 + (i & 1), _cell.y * 2 + (i >> 1 & 1), _cell.z * 2 + (i >> 2) };
			if (IsLeafBlockFree(leaf, block.x * 2, block.y * 2, block.z * 2))
			{
				_outCells.push_back(block);
				continue;
			}
			for (int j{ 0 }; j < 8; j++)
			{
				if ((j >> _axis & 1) != _side) continue;
				const NavAirCell cell{ 0, block.x * 2 + (j & 1), block.y * 2 + (j >> 1 & 1), block.z * 2 + (j >> 2) };
				if (!(leaf >> ToLeafBit(cell.x, cell.y, cell.z) & 1)) _outCells.push_back(cell);
			}
		}
	}
}

bool NavAirTree::ToCell(const NavAirData& _air, const Vector3& _position, NavAirCell& _outCell)
{
	const Vector3 local{ (_position - _air.desc.boundsMin) / _air.desc.cellSize };
	const float count{ static_cast<float>(1 << _air.rootLevel) };
	// 先に範囲を確かめる 範囲の外の大きな数をintへ直すと値が壊れる
	if (!(local.x >= 0.0f && local.y >= 0.0f && local.z >= 0.0f && local.x < count && local.y < count && local.z < count)) return false;
	_outCell = NavAirCell{ 0, static_cast<int>(local.x), static_cast<int>(local.y), static_cast<int>(local.z) };
	return true;
}

Vector3 NavAirTree::GetCenter(const NavAirData& _air, const NavAirCell& _cell)
{
	const float length{ GetLength(_air, _cell) };
	return _air.desc.boundsMin + Vector3{ (_cell.x + 0.5f) * length, (_cell.y + 0.5f) * length, (_cell.z + 0.5f) * length };
}

float NavAirTree::GetLength(const NavAirData& _air, const NavAirCell& _cell)
{
	return _air.desc.cellSize * static_cast<float>(1 << _cell.level);
}

bool NavAirTree::FindFreeCell(const NavAirData& _air, int _x, int _y, int _z, NavAirCell& _outCell)
{
	const int count{ 1 << _air.rootLevel };
	if (_x < 0 || _y < 0 || _z < 0 || _x >= count || _y >= count || _z >= count) return false;

	// 根から 位置の番号の上のビットを順に見て子を選ぶ
	std::uint32_t index{ 0 };
	int level{ _air.rootLevel };
	while (_air.nodes[index].kind == NavAirNodeKind::Branch)
	{
		level--;
		const std::uint32_t child{ static_cast<std::uint32_t>((_x >> level & 1) | (_y >> level & 1) << 1 | (_z >> level & 1) << 2) };
		index = _air.nodes[index].index + child;
	}
	const NavAirNode& node{ _air.nodes[index] };
	if (node.kind == NavAirNodeKind::Solid) return false;
	if (node.kind == NavAirNodeKind::Leaf)
	{
		const std::uint64_t leaf{ _air.leaves[node.index] };
		if (leaf >> ToLeafBit(_x, _y, _z) & 1) return false;
		level = IsLeafBlockFree(leaf, _x, _y, _z) ? 1 : 0;
	}
	_outCell = NavAirCell{ level, _x >> level, _y >> level, _z >> level };
	return true;
}

void NavAirTree::CollectNeighbors(const NavAirData& _air, const NavAirCell& _cell, std::vector<NavAirCell>& _outCells)
{
	_outCells.clear();
	const int count{ 1 << (_air.rootLevel - _cell.level) };
	for (int axis{ 0 }; axis < AXIS_COUNT; axis++)
	{
		for (int side{ 0 }; side < 2; side++)
		{
			// 隣の同じ大きさの箱の番号
			std::array<int, AXIS_COUNT> next{ _cell.x, _cell.y, _cell.z };
			next[axis] += side == 0 ? -1 : 1;
			if (next[axis] < 0 || next[axis] >= count) continue;

			// 隣の箱がある節まで降りる 途中で止まったら隣の方が大きい
			std::uint32_t index{ 0 };
			int level{ _air.rootLevel };
			while (level > _cell.level && _air.nodes[index].kind == NavAirNodeKind::Branch)
			{
				level--;
				const int shift{ level - _cell.level };
				const std::uint32_t child{ static_cast<std::uint32_t>((next[0] >> shift & 1) | (next[1] >> shift & 1) << 1 | (next[2] >> shift & 1) << 2) };
				index = _air.nodes[index].index + child;
			}
			const NavAirNode& node{ _air.nodes[index] };
			if (node.kind == NavAirNodeKind::Leaf && _cell.level < NAV_AIR_LEAF_LEVEL)
			{
				// 葉の中の細かい箱どうし 塊の箱の隣が細かく分かれている時は触れている4マスを見る
				const std::uint64_t leaf{ _air.leaves[node.index] };
				const int scale{ 1 << _cell.level };
				const std::array<int, AXIS_COUNT> first{ next[0] * scale, next[1] * scale, next[2] * scale };
				if (IsLeafBlockFree(leaf, first[0], first[1], first[2]))
				{
					_outCells.push_back(NavAirCell{ 1, first[0] >> 1, first[1] >> 1, first[2] >> 1 });
					continue;
				}
				for (int i{ 0 }; i < scale * scale * scale; i++)
				{
					// 相手の箱の中で こちらに触れている側は進んだ向きの反対側
					if (_cell.level == 1 && (i >> axis & 1) != 1 - side) continue;
					const NavAirCell cell{ 0, first[0] + (i & 1), first[1] + (i >> 1 & 1), first[2] + (i >> 2) };
					if (!(leaf >> ToLeafBit(cell.x, cell.y, cell.z) & 1)) _outCells.push_back(cell);
				}
				continue;
			}
			const int shift{ level - _cell.level };
			CollectFace(_air, index, NavAirCell{ level, next[0] >> shift, next[1] >> shift, next[2] >> shift }, axis, 1 - side, _outCells);
		}
	}
}

bool NavAirTree::IsLineClear(const NavAirData& _air, const Vector3& _start, const Vector3& _goal)
{
	NavAirCell goalCell{};
	if (!ToCell(_air, _goal, goalCell) || !FindFreeCell(_air, goalCell.x, goalCell.y, goalCell.z, goalCell)) return false;
	const Vector3 toGoal{ _goal - _start };
	const float length{ toGoal.Length() };
	if (length <= 0.0f) return true;
	const Vector3 direction{ toGoal / length };
	const float step{ _air.desc.cellSize * LINE_STEP_RATE };

	float distance{ 0.0f };
	while (distance < length)
	{
		const Vector3 position{ _start + direction * distance };
		NavAirCell cell{};
		if (!ToCell(_air, position, cell) || !FindFreeCell(_air, cell.x, cell.y, cell.z, cell)) return false;

		// 今いる箱を出るまでの長さを軸ごとに求めて一番短い物だけ進む 大きな空きの箱は1回で越えられる
		const Vector3 center{ GetCenter(_air, cell) };
		const float half{ GetLength(_air, cell) * 0.5f };
		const std::array<float, AXIS_COUNT> offsets{ center.x - position.x, center.y - position.y, center.z - position.z };
		const std::array<float, AXIS_COUNT> directions{ direction.x, direction.y, direction.z };
		float exitDistance{ FLT_MAX };
		for (int axis{ 0 }; axis < AXIS_COUNT; axis++)
		{
			if (directions[axis] == 0.0f) continue;
			const float face{ directions[axis] > 0.0f ? offsets[axis] + half : offsets[axis] - half };
			exitDistance = std::min(exitDistance, face / directions[axis]);
		}
		distance += std::max(exitDistance, 0.0f) + step;
	}
	return true;
}

bool NavAirTree::FindNearestPoint(const NavAirData& _air, const Vector3& _position, float _range, Vector3& _outPoint)
{
	NavAirCell center{};
	if (!ToCell(_air, _position, center)) return false;
	NavAirCell cell{};
	if (FindFreeCell(_air, center.x, center.y, center.z, cell))
	{
		_outPoint = _position; // 既に空いている
		return true;
	}

	bool isFound{ false };
	float nearest{ _range * _range };
	const int count{ static_cast<int>(std::ceil(_range / _air.desc.cellSize)) };
	for (int y{ -count }; y <= count; y++)
	{
		for (int z{ -count }; z <= count; z++)
		{
			for (int x{ -count }; x <= count; x++)
			{
				const NavAirCell candidate{ 0, center.x + x, center.y + y, center.z + z };
				const Vector3 point{ GetCenter(_air, candidate) };
				const float distance{ Vector3::DistanceSquared(point, _position) };
				if (distance > nearest) continue; // 近い物が見つかった後は木をたどらずに済ませる
				if (!FindFreeCell(_air, candidate.x, candidate.y, candidate.z, cell)) continue;
				nearest = distance;
				_outPoint = point;
				isFound = true;
			}
		}
	}
	return isFound;
}
