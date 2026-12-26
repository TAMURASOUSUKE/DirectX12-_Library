#include <algorithm>
#include <cfloat>
#include <cstddef>
#include <string>
#include <utility>
#include "../Core/Handle/HandlePacking.h"
#include "../Debug/DebugLogs.h"
#include "../External/recastnavigation/Detour/Include/DetourCommon.h"
#include "NavMeshBuilder.h"
#include "NavMeshSerializer.h"
#include "NavigationSystem.h"

namespace
{
	constexpr float SNAP_RADIUS_RATE{ 2.0f }; // 始点と目的地を面へ寄せる時に探す幅(体の半径の何倍か)
	constexpr float GROUND_PROBE_RADIUS{ 0.01f }; // 真下を調べる箱の幅
}

namespace
{
	// Detourの並びからVector3へ直す
	Vector3 ToVector3(const float* _value)
	{
		return Vector3{ _value[0], _value[1], _value[2] };
	}
}

void NavigationSystem::Setup()
{
	Shutdown();
	slots.reserve(MAX_NAV_MESH_COUNT);
	filter.setIncludeFlags(NAV_WALKABLE_FLAG);
	filter.setExcludeFlags(0);
}

void NavigationSystem::Shutdown()
{
	slots.clear();
	while (!freeList.empty())
	{
		freeList.pop();
	}
}

NavMeshHandle NavigationSystem::Create(const NavGeometry& _geometry, const NavAgentDesc& _agent)
{
	NavMeshBuildData source{};
	std::string error{};
	if (!NavMeshBuilder::Build(_geometry, _agent, source, error))
	{
		DEBUG_LOG_ERROR("歩ける面の作成に失敗しました Reason : {}\n", error);
		return NavMeshHandle{};
	}
	return Register(source);
}

NavMeshHandle NavigationSystem::Create(const std::vector<std::uint8_t>& _bytes)
{
	NavMeshBuildData source{};
	std::string error{};
	if (!NavMeshSerializer::Read(_bytes, source, error))
	{
		DEBUG_LOG_ERROR("歩ける面の読み込みに失敗しました Reason : {}\n", error);
		return NavMeshHandle{};
	}
	return Register(source);
}

bool NavigationSystem::Save(NavMeshHandle _handle, std::vector<std::uint8_t>& _outBytes)
{
	const NavMeshData* navMesh{ Lookup(_handle) };
	if (!navMesh) return false;
	NavMeshSerializer::Write(navMesh->source, _outBytes);
	return true;
}

bool NavigationSystem::Destroy(NavMeshHandle _handle)
{
	if (!Lookup(_handle)) return false;
	const int index{ UnpackIndex(_handle.GetRaw(PassKey{})) };
	slots[index].data = NavMeshData{};
	slots[index].generation = NextGeneration(slots[index].generation); // 世代を上げて破棄前のハンドルを使えなくする
	freeList.push(index);
	return true;
}

bool NavigationSystem::FindNearestPoint(NavMeshHandle _handle, const Vector3& _position, const Vector3& _range, Vector3& _outPoint)
{
	const NavMeshData* navMesh{ Lookup(_handle) };
	if (!navMesh || !Vector3::IsFinite(_position) || !Vector3::IsFinite(_range)) return false;
	dtPolyRef polygon{ 0 };
	float point[3]{};
	const dtStatus status{ navMesh->query->findNearestPoly(&_position.x, &_range.x, &filter, &polygon, point) };
	if (dtStatusFailed(status) || polygon == 0) return false;
	_outPoint = ToVector3(point);
	return true;
}

bool NavigationSystem::FindGround(NavMeshHandle _handle, const Vector3& _position, float _maxDistance, Vector3& _outPoint)
{
	const NavMeshData* navMesh{ Lookup(_handle) };
	if (!navMesh || !Vector3::IsFinite(_position) || !(_maxDistance > 0.0f)) return false;

	// 位置から真下へ細い箱を伸ばして 触れた多角形を集める
	const float center[3]{ _position.x, _position.y - _maxDistance * 0.5f, _position.z };
	const float halfSize[3]{ GROUND_PROBE_RADIUS, _maxDistance * 0.5f, GROUND_PROBE_RADIUS };
	std::array<dtPolyRef, MAX_NAV_COLUMN_COUNT> polygons{};
	int polygonCount{ 0 };
	if (dtStatusFailed(navMesh->query->queryPolygons(center, halfSize, &filter, polygons.data(), &polygonCount, MAX_NAV_COLUMN_COUNT))) return false;

	bool isFound{ false };
	float highest{ _position.y - _maxDistance };
	for (int i{ 0 }; i < polygonCount; i++)
	{
		// 集めた物は箱で比べただけなので 真下に無い多角形はここで失敗する
		float height{ 0.0f };
		if (dtStatusFailed(navMesh->query->getPolyHeight(polygons[i], &_position.x, &height))) continue;
		if (height > _position.y || height < highest) continue;
		highest = height;
		isFound = true;
	}
	if (isFound) _outPoint = Vector3{ _position.x, highest, _position.z };
	return isFound;
}

bool NavigationSystem::FindPath(NavMeshHandle _handle, const Vector3& _start, const Vector3& _goal, NavPath& _outPath)
{
	_outPath.points.clear();
	_outPath.isReached = false;
	const NavMeshData* navMesh{ Lookup(_handle) };
	if (!navMesh || !Vector3::IsFinite(_start) || !Vector3::IsFinite(_goal)) return false;

	float start[3]{};
	float goal[3]{};
	const dtPolyRef startPolygon{ FindPolygon(*navMesh, _start, start) };
	const dtPolyRef goalPolygon{ FindPolygon(*navMesh, _goal, goal) };
	if (startPolygon == 0 || goalPolygon == 0) return false;

	// 先に通る多角形の並びを探す 着けない時は一番近くまで行ける並びが返る
	int polygonCount{ 0 };
	const dtStatus pathStatus{ navMesh->query->findPath(startPolygon, goalPolygon, start, goal, &filter, pathPolygons.data(), &polygonCount, MAX_NAV_PATH_COUNT) };
	if (dtStatusFailed(pathStatus) || polygonCount == 0) return false;
	return BuildCorners(*navMesh, start, goal, goalPolygon, polygonCount, _outPath);
}

bool NavigationSystem::IsStraightWalkable(NavMeshHandle _handle, const Vector3& _start, const Vector3& _goal, Vector3& _outPoint)
{
	const NavMeshData* navMesh{ Lookup(_handle) };
	if (!navMesh || !Vector3::IsFinite(_start) || !Vector3::IsFinite(_goal)) return false;
	float start[3]{};
	const dtPolyRef startPolygon{ FindPolygon(*navMesh, _start, start) };
	if (startPolygon == 0) return false;

	float hitRate{ 0.0f }; // 縁に当たるまでに進めた割合 最後まで進めた時はFLT_MAXが入る
	float hitNormal[3]{};
	int polygonCount{ 0 };
	const dtStatus status{ navMesh->query->raycast(startPolygon, start, &_goal.x, &filter, &hitRate, hitNormal, pathPolygons.data(), &polygonCount, MAX_NAV_PATH_COUNT) };
	if (dtStatusFailed(status)) return false;
	const bool isClear{ hitRate == FLT_MAX && !dtStatusDetail(status, DT_BUFFER_TOO_SMALL) };
	_outPoint = Vector3::Lerp(ToVector3(start), _goal, std::min(hitRate, 1.0f));
	// 割合は平面で求めた物なので高さは止まった多角形から取り直す
	if (polygonCount > 0) navMesh->query->getPolyHeight(pathPolygons[polygonCount - 1], &_outPoint.x, &_outPoint.y);
	return isClear;
}

bool NavigationSystem::BeginPath(NavMeshHandle _handle, const Vector3& _start, const Vector3& _goal)
{
	slicedPath = NavSlicedPath{};
	const NavMeshData* navMesh{ Lookup(_handle) };
	if (!navMesh || !Vector3::IsFinite(_start) || !Vector3::IsFinite(_goal)) return false;
	const dtPolyRef startPolygon{ FindPolygon(*navMesh, _start, slicedPath.start) };
	slicedPath.goalPolygon = FindPolygon(*navMesh, _goal, slicedPath.goal);
	if (startPolygon == 0 || slicedPath.goalPolygon == 0) return false;
	if (dtStatusFailed(navMesh->slicedQuery->initSlicedFindPath(startPolygon, slicedPath.goalPolygon, slicedPath.start, slicedPath.goal, &filter))) return false;
	slicedPath.navMesh = _handle;
	return true;
}

bool NavigationSystem::StepPath(int _count, int& _outCount)
{
	_outCount = 0;
	const NavMeshData* navMesh{ Lookup(slicedPath.navMesh) };
	if (!navMesh) return true; // 途中で面が破棄された時は終わりにして FinishPathで失敗させる
	return !dtStatusInProgress(navMesh->slicedQuery->updateSlicedFindPath(_count, &_outCount));
}

bool NavigationSystem::FinishPath(NavPath& _outPath)
{
	_outPath.points.clear();
	_outPath.isReached = false;
	const NavMeshData* navMesh{ Lookup(slicedPath.navMesh) };
	if (!navMesh) return false;
	int polygonCount{ 0 };
	const dtStatus status{ navMesh->slicedQuery->finalizeSlicedFindPath(pathPolygons.data(), &polygonCount, MAX_NAV_PATH_COUNT) };
	if (dtStatusFailed(status) || polygonCount == 0) return false;
	return BuildCorners(*navMesh, slicedPath.start, slicedPath.goal, slicedPath.goalPolygon, polygonCount, _outPath);
}

NavMeshHandle NavigationSystem::FindBySize(float _radius, float _height) const
{
	int found{ -1 };
	for (int i{ 0 }; i < static_cast<int>(slots.size()); i++)
	{
		const NavAgentDesc& agent{ slots[i].data.source.agent };
		if (!slots[i].data.mesh || agent.radius < _radius || agent.height < _height) continue; // 空いた席か 体が入らない小さい種類
		if (found < 0 || agent.radius < slots[found].data.source.agent.radius) found = i;
	}
	if (found < 0) return NavMeshHandle{};
	return NavMeshHandle{ PassKey{}, Pack(found, static_cast<int>(slots[found].generation)) };
}

bool NavigationSystem::CollectEdges(NavMeshHandle _handle, const Vector3& _center, float _range, std::vector<NavLine>& _outLines)
{
	const NavMeshData* navMesh{ Lookup(_handle) };
	if (!navMesh || !Vector3::IsFinite(_center) || !(_range > 0.0f)) return false;
	_outLines.clear(); // 毎フレーム呼ばれても前の線が残らないようにする
	const dtNavMesh& mesh{ *navMesh->mesh };
	for (int i{ 0 }; i < mesh.getMaxTiles(); i++)
	{
		// 範囲に触れていないタイルは飛ばす
		const dtMeshTile* tile{ mesh.getTile(i) };
		if (!tile || !tile->header) continue;
		const dtMeshHeader& header{ *tile->header };
		if (header.bmin[0] > _center.x + _range || header.bmax[0] < _center.x - _range) continue;
		if (header.bmin[2] > _center.z + _range || header.bmax[2] < _center.z - _range) continue;
		for (int j{ 0 }; j < header.polyCount; j++)
		{
			const dtPoly& polygon{ tile->polys[j] };
			for (int k{ 0 }; k < polygon.vertCount; k++)
			{
				const int next{ (k + 1) % polygon.vertCount };
				// 隣とつながる辺は両側から2回出てくるので 番号が小さい側の時だけ足す(タイルの外とつながる印は番号が大きいので残る)
				const std::uint16_t neighbor{ polygon.neis[k] };
				if (neighbor != 0 && neighbor <= j) continue;
				const NavLine line{ ToVector3(&tile->verts[polygon.verts[k] * 3]), ToVector3(&tile->verts[polygon.verts[next] * 3]) };
				if (Vector3::DistanceSquared(Vector3::Lerp(line.start, line.end, 0.5f), _center) <= _range * _range) _outLines.push_back(line);
			}
		}
	}
	return true;
}

NavMeshData* NavigationSystem::Lookup(NavMeshHandle _handle)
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

	NavMeshSlot& slot{ slots[index] };
	if (UnpackGen(packed) != static_cast<int>(slot.generation))
	{
		DEBUG_LOG_WARNING("世代が異なります\n");
		return nullptr;
	}
	return &slot.data;
}

NavMeshHandle NavigationSystem::Register(NavMeshBuildData& _source)
{
	// 新しく確保できるか再利用できるか
	const bool canRegister{ !freeList.empty() || slots.size() < MAX_NAV_MESH_COUNT };
	DEBUG_ASSERT(canRegister && "歩ける面の登録上限に達しました\n");
	if (!canRegister) return NavMeshHandle{};

	NavMeshData navMesh{};
	navMesh.source = std::move(_source);
	navMesh.mesh.reset(dtAllocNavMesh());
	navMesh.query.reset(dtAllocNavMeshQuery());
	navMesh.slicedQuery.reset(dtAllocNavMeshQuery());
	if (!navMesh.mesh || !navMesh.query || !navMesh.slicedQuery || dtStatusFailed(navMesh.mesh->init(&navMesh.source.params)))
	{
		DEBUG_LOG_ERROR("歩ける面の初期化に失敗しました\n");
		return NavMeshHandle{};
	}
	for (std::vector<std::uint8_t>& tile : navMesh.source.tiles)
	{
		// 中身はsourceが持ち続けるのでDetourに解放させる印は付けない 隣のタイルとの縁はここでつながる
		if (dtStatusFailed(navMesh.mesh->addTile(tile.data(), static_cast<int>(tile.size()), 0, 0, nullptr)))
		{
			DEBUG_LOG_ERROR("タイルの登録に失敗しました\n");
			return NavMeshHandle{};
		}
	}
	const dtStatus queryStatus{ navMesh.query->init(navMesh.mesh.get(), MAX_NAV_SEARCH_NODE_COUNT) };
	const dtStatus slicedStatus{ navMesh.slicedQuery->init(navMesh.mesh.get(), MAX_NAV_SEARCH_NODE_COUNT) };
	if (dtStatusFailed(queryStatus) || dtStatusFailed(slicedStatus))
	{
		DEBUG_LOG_ERROR("経路の検索の初期化に失敗しました\n");
		return NavMeshHandle{};
	}

	int index{ 0 };
	if (!freeList.empty())
	{
		index = freeList.top(); // 破棄された席を再利用する
		freeList.pop();
		slots[index].data = std::move(navMesh);
	}
	else
	{
		index = static_cast<int>(slots.size()); // 空きがないなら新しく作る
		slots.push_back({ std::move(navMesh), 0 });
	}
	return NavMeshHandle{ PassKey{}, Pack(index, static_cast<int>(slots[index].generation)) };
}

dtPolyRef NavigationSystem::FindPolygon(const NavMeshData& _navMesh, const Vector3& _position, float* _outPoint) const
{
	// 壁から半径の分だけ削ってあるので 壁ぎわに立つ体は面の外に出ることがある
	const float width{ _navMesh.source.agent.radius * SNAP_RADIUS_RATE };
	const float range[3]{ width, _navMesh.source.agent.height, width };
	dtPolyRef polygon{ 0 };
	if (dtStatusFailed(_navMesh.query->findNearestPoly(&_position.x, range, &filter, &polygon, _outPoint))) return 0;
	return polygon;
}

bool NavigationSystem::BuildCorners(const NavMeshData& _navMesh, const float* _start, const float* _goal, dtPolyRef _goalPolygon, int _polygonCount, NavPath& _outPath)
{
	float goal[3]{ _goal[0], _goal[1], _goal[2] };
	const dtPolyRef lastPolygon{ pathPolygons[_polygonCount - 1] };
	const bool isPolygonReached{ lastPolygon == _goalPolygon };
	if (!isPolygonReached)
	{
		float nearest[3]{};
		if (dtStatusFailed(_navMesh.query->closestPointOnPoly(lastPolygon, goal, nearest, nullptr))) return false;
		dtVcopy(goal, nearest);
	}

	// 多角形の並びの中で糸をぴんと張って曲がり角だけを残す
	int cornerCount{ 0 };
	const dtStatus cornerStatus{ _navMesh.query->findStraightPath(_start, goal, pathPolygons.data(), _polygonCount, cornerPoints.data(), nullptr, nullptr, &cornerCount, MAX_NAV_PATH_COUNT) };
	if (dtStatusFailed(cornerStatus) || cornerCount == 0) return false;
	for (int i{ 0 }; i < cornerCount; i++)
	{
		_outPath.points.push_back(ToVector3(&cornerPoints[static_cast<std::size_t>(i) * 3]));
	}
	// 曲がり角が上限で切れた時は最後まで届いていない
	_outPath.isReached = isPolygonReached && !dtStatusDetail(cornerStatus, DT_BUFFER_TOO_SMALL);
	return true;
}
