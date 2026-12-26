#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include "../Core/Handle/HandlePacking.h"
#include "../Debug/DebugLogs.h"
#include "NavigationInternalConstant.h"
#include "NavAirBuilder.h"
#include "NavAirSerializer.h"
#include "NavAirTree.h"
#include "NavAirSystem.h"

void NavAirSystem::Setup()
{
	Shutdown();
	slots.reserve(MAX_NAV_AIR_COUNT);
}

void NavAirSystem::Shutdown()
{
	slots.clear();
	while (!freeList.empty())
	{
		freeList.pop();
	}
}

NavAirHandle NavAirSystem::Create(const NavGeometry& _geometry, const NavAirDesc& _desc)
{
	NavAirData air{};
	std::string error{};
	if (!NavAirBuilder::Build(_geometry, _desc, air, error))
	{
		DEBUG_LOG_ERROR("飛べる空間の作成に失敗しました Reason : {}\n", error);
		return NavAirHandle{};
	}
	return Register(air);
}

NavAirHandle NavAirSystem::Create(const std::vector<std::uint8_t>& _bytes)
{
	NavAirData air{};
	std::string error{};
	if (!NavAirSerializer::Read(_bytes, air, error))
	{
		DEBUG_LOG_ERROR("飛べる空間の読み込みに失敗しました Reason : {}\n", error);
		return NavAirHandle{};
	}
	return Register(air);
}

bool NavAirSystem::Save(NavAirHandle _handle, std::vector<std::uint8_t>& _outBytes)
{
	const NavAirData* air{ Lookup(_handle) };
	if (!air) return false;
	NavAirSerializer::Write(*air, _outBytes);
	return true;
}

bool NavAirSystem::Destroy(NavAirHandle _handle)
{
	if (!Lookup(_handle)) return false;
	const int index{ UnpackIndex(_handle.GetRaw(PassKey{})) };
	slots[index].data = NavAirData{};
	slots[index].generation = NextGeneration(slots[index].generation); // 世代を上げて破棄前のハンドルを使えなくする
	freeList.push(index);
	return true;
}

bool NavAirSystem::FindNearestPoint(NavAirHandle _handle, const Vector3& _position, float _range, Vector3& _outPoint)
{
	const NavAirData* air{ Lookup(_handle) };
	if (!air || !Vector3::IsFinite(_position) || !(_range >= 0.0f)) return false;
	return NavAirTree::FindNearestPoint(*air, _position, _range, _outPoint);
}

bool NavAirSystem::IsLineClear(NavAirHandle _handle, const Vector3& _start, const Vector3& _goal)
{
	const NavAirData* air{ Lookup(_handle) };
	if (!air || !Vector3::IsFinite(_start) || !Vector3::IsFinite(_goal)) return false;
	return NavAirTree::IsLineClear(*air, _start, _goal);
}

bool NavAirSystem::FindPath(NavAirHandle _handle, const Vector3& _start, const Vector3& _goal, NavPath& _outPath)
{
	_outPath.points.clear();
	_outPath.isReached = false;
	const NavAirData* air{ Lookup(_handle) };
	if (!air || !Vector3::IsFinite(_start) || !Vector3::IsFinite(_goal)) return false;
	if (!search.Begin(*air, _start, _goal)) return false;
	while (!search.Step(*air, MAX_NAV_AIR_OPEN_COUNT))
	{
		// 終わるまで続ける
	}
	search.Finish(*air, _outPath);
	return true;
}

NavAirHandle NavAirSystem::FindBySize(float _radius) const
{
	int found{ -1 };
	for (int i{ 0 }; i < static_cast<int>(slots.size()); i++)
	{
		const float radius{ slots[i].data.desc.radius };
		if (slots[i].data.nodes.empty() || radius < _radius) continue; // 空いた席か 体が入らない小さい種類
		if (found < 0 || radius < slots[found].data.desc.radius) found = i;
	}
	if (found < 0) return NavAirHandle{};
	return NavAirHandle{ PassKey{}, Pack(found, static_cast<int>(slots[found].generation)) };
}

bool NavAirSystem::CollectSolidBoxes(NavAirHandle _handle, const Vector3& _center, float _range, std::vector<Box>& _outBoxes)
{
	const NavAirData* air{ Lookup(_handle) };
	if (!air || !Vector3::IsFinite(_center) || !(_range > 0.0f)) return false;
	NavAirCell center{};
	if (!NavAirTree::ToCell(*air, _center, center)) return false;
	const int count{ static_cast<int>(std::ceil(_range / air->desc.cellSize)) };
	const int cellCount{ 1 << air->rootLevel };
	const Vector3 halfSize{ Vector3::One * (air->desc.cellSize * 0.5f) };
	for (int y{ std::max(center.y - count, 0) }; y <= std::min(center.y + count, cellCount - 1); y++)
	{
		for (int z{ std::max(center.z - count, 0) }; z <= std::min(center.z + count, cellCount - 1); z++)
		{
			for (int x{ std::max(center.x - count, 0) }; x <= std::min(center.x + count, cellCount - 1); x++)
			{
				NavAirCell cell{};
				if (NavAirTree::FindFreeCell(*air, x, y, z, cell)) continue;
				// 隣が全部埋まっている中身のマスは見えないので 空きに触れている表面だけを足す
				const bool isSurface{ NavAirTree::FindFreeCell(*air, x - 1, y, z, cell) || NavAirTree::FindFreeCell(*air, x + 1, y, z, cell)
					|| NavAirTree::FindFreeCell(*air, x, y - 1, z, cell) || NavAirTree::FindFreeCell(*air, x, y + 1, z, cell)
					|| NavAirTree::FindFreeCell(*air, x, y, z - 1, cell) || NavAirTree::FindFreeCell(*air, x, y, z + 1, cell) };
				if (isSurface) _outBoxes.push_back(Box{ NavAirTree::GetCenter(*air, NavAirCell{ 0, x, y, z }), halfSize });
			}
		}
	}
	return true;
}

NavAirData* NavAirSystem::Lookup(NavAirHandle _handle)
{
	if (!_handle.IsValid())
	{
		DEBUG_LOG_ERROR("無効なハンドルです\n");
		return nullptr;
	}

	const int packed{ _handle.GetRaw(PassKey{}) };
	const int index{ UnpackIndex(packed) };
	if (index < 0 || index >= static_cast<int>(slots.size()))
	{
		DEBUG_LOG_ERROR("ハンドルに範囲外のサイズが渡されました\n");
		return nullptr;
	}

	NavAirSlot& slot{ slots[index] };
	if (UnpackGen(packed) != static_cast<int>(slot.generation))
	{
		DEBUG_LOG_WARNING("世代が異なります\n");
		return nullptr;
	}
	return &slot.data;
}

NavAirHandle NavAirSystem::Register(NavAirData& _air)
{
	// 新しく確保できるか再利用できるか
	const bool canRegister{ !freeList.empty() || slots.size() < MAX_NAV_AIR_COUNT };
	DEBUG_ASSERT(canRegister && "飛べる空間の登録上限に達しました\n");
	if (!canRegister) return NavAirHandle{};

	int index{ 0 };
	if (!freeList.empty())
	{
		index = freeList.top(); // 破棄された席を再利用する
		freeList.pop();
		slots[index].data = std::move(_air);
	}
	else
	{
		index = static_cast<int>(slots.size()); // 空きがないなら新しく作る
		slots.push_back({ std::move(_air), 0 });
	}
	return NavAirHandle{ PassKey{}, Pack(index, static_cast<int>(slots[index].generation)) };
}
