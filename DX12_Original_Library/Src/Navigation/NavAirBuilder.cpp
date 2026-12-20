#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>
#include "NavigationInternalConstant.h"
#include "NavAirTree.h"
#include "NavAirBuilder.h"

namespace {
	constexpr int CHILD_COUNT{ 8 }; // 節の子の数
	constexpr int LEAF_CELL_COUNT{ 64 }; // 葉のマスの数
	constexpr std::uint64_t LEAF_FULL{ ~0ull }; // 全部のマスが埋まった葉
}

namespace {
	// 作る途中で使う物
	struct BuildContext
	{
		const NavGeometry& geometry; // 地形の三角形
		NavAirData air{}; // 作っている空間
		std::vector<std::uint8_t> isNodeVisited{}; // 節ごとの 上空からたどり着いた印
		std::vector<std::uint64_t> visitedCells{}; // 葉ごとの 上空からたどり着いたマスのビット
	};

	// 軸の上で三角形と箱の影が離れているかを調べる
	bool IsSeparated(const Vector3& _axis, const std::array<Vector3, 3>& _points, float _half)
	{
		const float a{ Vector3::Dot(_axis, _points[0]) };
		const float b{ Vector3::Dot(_axis, _points[1]) };
		const float c{ Vector3::Dot(_axis, _points[2]) };
		const float radius{ _half * (std::abs(_axis.x) + std::abs(_axis.y) + std::abs(_axis.z)) };
		return std::min({ a, b, c }) > radius || std::max({ a, b, c }) < -radius;
	}

	// 三角形と立方体が重なるかを分離軸で調べる(離れている軸が1つでも見つかれば重なっていない)
	bool IsOverlapped(const NavGeometry& _geometry, std::uint32_t _triangle, const Vector3& _center, float _half)
	{
		const std::array<Vector3, 3> points
		{
			_geometry.vertices[_geometry.indices[static_cast<std::size_t>(_triangle) * 3]] - _center,
			_geometry.vertices[_geometry.indices[static_cast<std::size_t>(_triangle) * 3 + 1]] - _center,
			_geometry.vertices[_geometry.indices[static_cast<std::size_t>(_triangle) * 3 + 2]] - _center,
		};
		const std::array<Vector3, 3> boxAxes{ Vector3{ 1.0f, 0.0f, 0.0f }, Vector3{ 0.0f, 1.0f, 0.0f }, Vector3{ 0.0f, 0.0f, 1.0f } };
		const std::array<Vector3, 3> edges{ points[1] - points[0], points[2] - points[1], points[0] - points[2] };
		// 箱の面の向き 三角形の面の向き 辺どうしの外積の順に安い物から調べる
		for (const Vector3& axis : boxAxes)
		{
			if (IsSeparated(axis, points, _half)) return false;
		}
		if (IsSeparated(Vector3::Cross(edges[0], edges[1]), points, _half)) return false;
		for (const Vector3& edge : edges)
		{
			for (const Vector3& axis : boxAxes)
			{
				if (IsSeparated(Vector3::Cross(axis, edge), points, _half)) return false;
			}
		}
		return true;
	}

	// 箱が飛べる範囲から少しでもはみ出しているかを調べる
	bool IsOutside(const NavAirData& _air, const NavAirCell& _cell)
	{
		const Vector3 center{ NavAirTree::GetCenter(_air, _cell) };
		const float half{ NavAirTree::GetLength(_air, _cell) * 0.5f };
		return center.x + half > _air.desc.boundsMax.x || center.y + half > _air.desc.boundsMax.y || center.z + half > _air.desc.boundsMax.z;
	}

	// 箱に重なる三角形だけを残しながら細かく分けていく
	void BuildNode(BuildContext& _context, std::uint32_t _node, const NavAirCell& _cell, const std::vector<std::uint32_t>& _triangles)
	{
		// この箱に触れている三角形だけを集める
		const Vector3 center{ NavAirTree::GetCenter(_context.air, _cell) };

		// 箱を体の半径だけ太らせてしらべる 物の中心が箱の端にいたときのために半径を考慮して調べる必要がある
		const float half{ NavAirTree::GetLength(_context.air, _cell) * 0.5f + _context.air.desc.radius };
		std::vector<std::uint32_t> triangles{};
		for (const std::uint32_t triangle : _triangles)
		{
			// 親が触れた三角形だけが渡ってくるので 下の段ほど調べる数が減る
			if (IsOverlapped(_context.geometry, triangle, center, half)) triangles.push_back(triangle);
		}
		// 飛べる範囲の外にはみ出した箱も このまま空きにはできない
		const bool isOutside{ IsOutside(_context.air, _cell) };
		// 何も触れていないなら切らずに大きい箱のまま空きとして残す
		if (triangles.empty() && !isOutside) return; // 節は最初からFreeなので書き換えなくてよい

		// 葉の段まで降りたら4x4の64マスを1つの64bitにまとめる
		if (_cell.level == NAV_AIR_LEAF_LEVEL)
		{
			std::uint64_t leaf{ 0 }; // 1のビットが埋まったマス 最初は全部が空き
			for (int i{ 0 }; i < LEAF_CELL_COUNT; i++)
			{
				// 番号iを2ビットずつに分けてマスの位置にする 例 i=27は 01 10 11 なので X=3 Y=2 Z=1
				const NavAirCell cell{ 0, _cell.x * 4 + (i & 3), _cell.y * 4 + (i >> 2 & 3), _cell.z * 4 + (i >> 4) };
				bool isSolid{ IsOutside(_context.air, cell) }; // 範囲の外のマスは埋まりにして飛ばせない
				const Vector3 cellCenter{ NavAirTree::GetCenter(_context.air, cell) };
				const float cellHalf{ _context.air.desc.cellSize * 0.5f + _context.air.desc.radius }; // マスも体の半径だけ太らせる
				// 1枚でも触れたら埋まりと決まるので そこで調べるのをやめる
				for (std::size_t j{ 0 }; j < triangles.size() && !isSolid; j++)
				{
					isSolid = IsOverlapped(_context.geometry, triangles[j], cellCenter, cellHalf);
				}
				if (isSolid) leaf |= 1ull << i; // i番目のビットを1にする
			}
			// 64マスの結果で3つに分ける 全部空きと全部埋まりなら64ビットの数を持たずに済む
			if (leaf == 0) return; // 全部空き Freeのまま
			NavAirNode& node{ _context.air.nodes[_node] };
			if (leaf == LEAF_FULL)
			{
				node.kind = NavAirNodeKind::Solid; // 全部埋まり
				return;
			}
			node.kind = NavAirNodeKind::Leaf; // 混ざっている時だけ64ビットの数を並びに足して その番号を覚える
			node.index = static_cast<std::uint32_t>(_context.air.leaves.size());
			_context.air.leaves.push_back(leaf);
			return;
		}

		// まだ大きい箱なら8つに切って 1つずつ同じ関数で調べる
		const std::uint32_t first{ static_cast<std::uint32_t>(_context.air.nodes.size()) }; // 子の先頭の番号
		_context.air.nodes.resize(_context.air.nodes.size() + CHILD_COUNT); // 広げると中身が引っ越すので節の参照は持ち続けない
		for (int i{ 0 }; i < CHILD_COUNT; i++)
		{
			// 子の番号iの1の位がX 2の位がY 4の位がZの大きい側 モートンと同じビットの取り方
			const NavAirCell child{ _cell.level - 1, _cell.x * 2 + (i & 1), _cell.y * 2 + (i >> 1 & 1), _cell.z * 2 + (i >> 2) };
			BuildNode(_context, first + i, child, triangles); // 自分を呼ぶ 子がまた触れていれば その子も8つに切られる
		}

		// 子が8つとも埋まりなら 分けておく意味が無いので1つの埋まりへ戻す
		bool isAllSolid{ true };
		for (int i{ 0 }; i < CHILD_COUNT; i++)
		{
			isAllSolid = isAllSolid && _context.air.nodes[static_cast<std::size_t>(first) + i].kind == NavAirNodeKind::Solid;
		}
		if (isAllSolid)
		{
			_context.air.nodes.resize(first); // 全部が埋まりの子は孫を持たず 一番後ろに並んでいるので 縮めるだけで消せる
			_context.air.nodes[_node].kind = NavAirNodeKind::Solid;
			return;
		}
		// 空きと埋まりが混ざっているので 子の先頭の番号を覚えて枝にする
		_context.air.nodes[_node].kind = NavAirNodeKind::Branch;
		_context.air.nodes[_node].index = first;
	}

	// 箱に印を付ける 既に付いているならfalse
	bool Visit(BuildContext& _context, const NavAirCell& _cell)
	{
		const NavAirData& air{ _context.air };
		const int x{ _cell.x << _cell.level };
		const int y{ _cell.y << _cell.level };
		const int z{ _cell.z << _cell.level };
		std::uint32_t index{ 0 };
		int level{ air.rootLevel };
		while (air.nodes[index].kind == NavAirNodeKind::Branch)
		{
			level--;
			const std::uint32_t child{ static_cast<std::uint32_t>((x >> level & 1) | (y >> level & 1) << 1 | (z >> level & 1) << 2) };
			index = air.nodes[index].index + child;
		}
		if (air.nodes[index].kind == NavAirNodeKind::Free)
		{
			if (_context.isNodeVisited[index]) return false;
			_context.isNodeVisited[index] = 1;
			return true;
		}

		// 葉の中は マス1つか2x2x2の塊の分のビットをまとめて付ける
		std::uint64_t mask{ 0 };
		const int length{ 1 << _cell.level };
		for (int i{ 0 }; i < length * length * length; i++)
		{
			const int bit{ ((x & 3) + (i & 1)) | ((y & 3) + (i >> 1 & 1)) << 2 | ((z & 3) + (i >> 2)) << 4 };
			mask |= 1ull << bit;
		}
		std::uint64_t& visited{ _context.visitedCells[air.nodes[index].index] };
		if (visited & mask) return false;
		visited |= mask;
		return true;
	}

	// 上空から塗り広げて たどり着けない空き(岩の内側や地面の下)を埋まりにする
	bool SealUnreachable(BuildContext& _context)
	{
		NavAirData& air{ _context.air };
		_context.isNodeVisited.assign(air.nodes.size(), 0);
		_context.visitedCells.assign(air.leaves.size(), 0);
		const Vector3 size{ (air.desc.boundsMax - air.desc.boundsMin) / air.desc.cellSize };
		const int countX{ static_cast<int>(size.x) };
		const int topY{ static_cast<int>(size.y) - 1 };
		const int countZ{ static_cast<int>(size.z) };

		std::vector<NavAirCell> stack{};
		for (int z{ 0 }; z < countZ; z++)
		{
			for (int x{ 0 }; x < countX; x++)
			{
				NavAirCell cell{};
				if (NavAirTree::FindFreeCell(air, x, topY, z, cell) && Visit(_context, cell)) stack.push_back(cell);
			}
		}
		if (stack.empty()) return false;

		std::vector<NavAirCell> neighbors{};
		while (!stack.empty())
		{
			const NavAirCell cell{ stack.back() };
			stack.pop_back();
			NavAirTree::CollectNeighbors(air, cell, neighbors);
			for (const NavAirCell& neighbor : neighbors)
			{
				if (Visit(_context, neighbor)) stack.push_back(neighbor);
			}
		}

		for (std::size_t i{ 0 }; i < air.nodes.size(); i++)
		{
			if (air.nodes[i].kind == NavAirNodeKind::Free && !_context.isNodeVisited[i]) air.nodes[i].kind = NavAirNodeKind::Solid;
		}
		for (std::size_t i{ 0 }; i < air.leaves.size(); i++)
		{
			air.leaves[i] = ~_context.visitedCells[i]; // たどり着いたマスだけを空きとして残す
		}
		return true;
	}
}

bool NavAirBuilder::Build(const NavGeometry& _geometry, const NavAirDesc& _desc, NavAirData& _outData, std::string& _outError)
{
	if (_geometry.indices.size() % 3 != 0)
	{
		_outError = "地形の三角形が無効です";
		return false;
	}
	for (const std::uint32_t index : _geometry.indices)
	{
		if (index >= _geometry.vertices.size() || !Vector3::IsFinite(_geometry.vertices[index]))
		{
			_outError = "地形の頂点か番号が無効です";
			return false;
		}
	}
	const Vector3 size{ _desc.boundsMax - _desc.boundsMin };
	if (!Vector3::IsFinite(size) || !(_desc.radius >= 0.0f) || !(_desc.cellSize > 0.0f) || !(std::min({ size.x, size.y, size.z }) >= _desc.cellSize))
	{
		_outError = "飛べる範囲かマスの大きさが無効です";
		return false;
	}

	// 範囲が全部収まるまで根の箱を2倍ずつ大きくする はみ出した所は埋まりにする
	BuildContext context{ _geometry };
	context.air.desc = _desc;
	context.air.rootLevel = NAV_AIR_LEAF_LEVEL + 1;
	const float cellCount{ std::max({ size.x, size.y, size.z }) / _desc.cellSize };
	while (static_cast<float>(1 << context.air.rootLevel) < cellCount && context.air.rootLevel <= MAX_NAV_AIR_LEVEL)
	{
		context.air.rootLevel++;
	}
	if (context.air.rootLevel > MAX_NAV_AIR_LEVEL)
	{
		_outError = "飛べる範囲に対してマスが細かすぎます";
		return false;
	}

	std::vector<std::uint32_t> triangles(_geometry.indices.size() / 3);
	for (std::size_t i{ 0 }; i < triangles.size(); i++)
	{
		triangles[i] = static_cast<std::uint32_t>(i);
	}
	context.air.nodes.resize(1);
	BuildNode(context, 0, NavAirCell{ context.air.rootLevel, 0, 0, 0 }, triangles);
	if (!SealUnreachable(context))
	{
		_outError = "飛べる範囲の一番上に空きがありません";
		return false;
	}
	_outData = std::move(context.air);
	return true;
}
