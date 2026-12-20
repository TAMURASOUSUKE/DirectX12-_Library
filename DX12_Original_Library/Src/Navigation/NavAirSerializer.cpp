#include <cstddef>
#include <cstring>
#include <utility>
#include "NavigationInternalConstant.h"
#include "NavAirSerializer.h"

namespace
{
	// 節が指す番号が全部範囲の中にあり 木の深さが段の数に合うかを調べる 壊れたファイルで範囲の外を読まないようにする
	bool IsValidNode(const NavAirData& _air, std::uint32_t _index, int _level)
	{
		const NavAirNode& node{ _air.nodes[_index] };
		if (node.kind == NavAirNodeKind::Free || node.kind == NavAirNodeKind::Solid) return true;
		if (node.kind == NavAirNodeKind::Leaf) return _level == NAV_AIR_LEAF_LEVEL && node.index < _air.leaves.size();
		if (node.kind != NavAirNodeKind::Branch || _level <= NAV_AIR_LEAF_LEVEL) return false;
		// 子は必ず親より後ろにあるので 後ろ向きの番号は輪になる壊れ方として断る
		if (node.index <= _index || _air.nodes.size() < 8 || node.index > _air.nodes.size() - 8) return false;
		for (std::uint32_t i{ 0 }; i < 8; i++)
		{
			if (!IsValidNode(_air, node.index + i, _level - 1)) return false;
		}
		return true;
	}
}

void NavAirSerializer::Write(const NavAirData& _air, std::vector<std::uint8_t>& _outBytes)
{
	NavAirFileHeader header{};
	header.desc = _air.desc;
	header.magic = NAV_AIR_FILE_MAGIC;
	header.version = NAV_FILE_VERSION;
	header.nodeCount = static_cast<std::uint32_t>(_air.nodes.size());
	header.leafCount = static_cast<std::uint32_t>(_air.leaves.size());
	header.rootLevel = _air.rootLevel;

	// 並びは 先頭の情報 節 葉
	const std::size_t nodeSize{ _air.nodes.size() * sizeof(NavAirNode) };
	const std::size_t leafSize{ _air.leaves.size() * sizeof(std::uint64_t) };
	_outBytes.resize(sizeof(header) + nodeSize + leafSize);
	std::memcpy(_outBytes.data(), &header, sizeof(header));
	std::memcpy(_outBytes.data() + sizeof(header), _air.nodes.data(), nodeSize);
	if (leafSize > 0) std::memcpy(_outBytes.data() + sizeof(header) + nodeSize, _air.leaves.data(), leafSize);
}

bool NavAirSerializer::Read(const std::vector<std::uint8_t>& _bytes, NavAirData& _outAir, std::string& _outError)
{
	NavAirFileHeader header{};
	if (_bytes.size() < sizeof(header))
	{
		_outError = "データが短すぎます";
		return false;
	}
	std::memcpy(&header, _bytes.data(), sizeof(header));
	if (header.magic != NAV_AIR_FILE_MAGIC || header.version != NAV_FILE_VERSION)
	{
		_outError = "飛べる空間のデータではないか保存の形が古いです";
		return false;
	}
	const std::size_t nodeSize{ static_cast<std::size_t>(header.nodeCount) * sizeof(NavAirNode) };
	const std::size_t leafSize{ static_cast<std::size_t>(header.leafCount) * sizeof(std::uint64_t) };
	const bool isValidHeader{ header.nodeCount > 0 && header.rootLevel > NAV_AIR_LEAF_LEVEL && header.rootLevel <= MAX_NAV_AIR_LEVEL && header.desc.cellSize > 0.0f };
	if (!isValidHeader || _bytes.size() - sizeof(header) != nodeSize + leafSize)
	{
		_outError = "データの大きさが合っていません";
		return false;
	}

	NavAirData air{};
	air.desc = header.desc;
	air.rootLevel = header.rootLevel;
	air.nodes.resize(header.nodeCount);
	air.leaves.resize(header.leafCount);
	std::memcpy(air.nodes.data(), _bytes.data() + sizeof(header), nodeSize);
	if (leafSize > 0) std::memcpy(air.leaves.data(), _bytes.data() + sizeof(header) + nodeSize, leafSize);
	if (!IsValidNode(air, 0, air.rootLevel))
	{
		_outError = "八分木の中身が壊れています";
		return false;
	}
	_outAir = std::move(air);
	return true;
}
