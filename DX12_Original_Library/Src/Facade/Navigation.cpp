#include "../Navigation/NavAirSystem.h"
#include "../Navigation/NavGeometryBuilder.h"
#include "../Navigation/NavigationSystem.h"
#include "NavigationInternal.h"
#include "Navigation.h"

namespace
{
	NavigationSystem navigationSystem{}; // 歩ける面と経路の検索の管理システム
	NavAirSystem navAirSystem{}; // 飛べる空間と空の経路の検索の管理システム
}

void NavigationInternal::Initialize()
{
	navigationSystem.Setup();
	navAirSystem.Setup();
}

void NavigationInternal::Finish()
{
	// 初期化と逆の順で終了する
	navAirSystem.Shutdown();
	navigationSystem.Shutdown();
}

bool Navigation::AppendHeightField(NavGeometry& _geometry, int _countX, int _countZ, float _cellSize, const Vector3& _origin, const std::vector<float>& _heights)
{
	return NavGeometryBuilder::AppendHeightField(_geometry, _countX, _countZ, _cellSize, _origin, _heights);
}

bool Navigation::AppendBox(NavGeometry& _geometry, const Box& _box)
{
	return NavGeometryBuilder::AppendBox(_geometry, _box);
}

bool Navigation::AppendMesh(NavGeometry& _geometry, const std::vector<Vector3>& _vertices, const std::vector<std::uint32_t>& _indices)
{
	return NavGeometryBuilder::AppendMesh(_geometry, _vertices, _indices);
}

NavMeshHandle Navigation::CreateNavMesh(const NavGeometry& _geometry, const NavAgentDesc& _agent)
{
	return navigationSystem.Create(_geometry, _agent);
}

NavMeshHandle Navigation::CreateNavMesh(const std::vector<std::uint8_t>& _bytes)
{
	return navigationSystem.Create(_bytes);
}

bool Navigation::SaveNavMesh(NavMeshHandle _handle, std::vector<std::uint8_t>& _outBytes)
{
	return navigationSystem.Save(_handle, _outBytes);
}

bool Navigation::DestroyNavMesh(NavMeshHandle _handle)
{
	return navigationSystem.Destroy(_handle);
}

bool Navigation::FindNearestPoint(NavMeshHandle _handle, const Vector3& _position, const Vector3& _range, Vector3& _outPoint)
{
	return navigationSystem.FindNearestPoint(_handle, _position, _range, _outPoint);
}

bool Navigation::FindGround(NavMeshHandle _handle, const Vector3& _position, float _maxDistance, Vector3& _outPoint)
{
	return navigationSystem.FindGround(_handle, _position, _maxDistance, _outPoint);
}

bool Navigation::FindPath(NavMeshHandle _handle, const Vector3& _start, const Vector3& _goal, NavPath& _outPath)
{
	return navigationSystem.FindPath(_handle, _start, _goal, _outPath);
}

bool Navigation::IsStraightWalkable(NavMeshHandle _handle, const Vector3& _start, const Vector3& _goal, Vector3& _outPoint)
{
	return navigationSystem.IsStraightWalkable(_handle, _start, _goal, _outPoint);
}

NavAirHandle Navigation::CreateAirSpace(const NavGeometry& _geometry, const NavAirDesc& _desc)
{
	return navAirSystem.Create(_geometry, _desc);
}

NavAirHandle Navigation::CreateAirSpace(const std::vector<std::uint8_t>& _bytes)
{
	return navAirSystem.Create(_bytes);
}

bool Navigation::SaveAirSpace(NavAirHandle _handle, std::vector<std::uint8_t>& _outBytes)
{
	return navAirSystem.Save(_handle, _outBytes);
}

bool Navigation::DestroyAirSpace(NavAirHandle _handle)
{
	return navAirSystem.Destroy(_handle);
}

bool Navigation::FindNearestAirPoint(NavAirHandle _handle, const Vector3& _position, float _range, Vector3& _outPoint)
{
	return navAirSystem.FindNearestPoint(_handle, _position, _range, _outPoint);
}

bool Navigation::IsStraightFlyable(NavAirHandle _handle, const Vector3& _start, const Vector3& _goal)
{
	return navAirSystem.IsLineClear(_handle, _start, _goal);
}

bool Navigation::FindAirPath(NavAirHandle _handle, const Vector3& _start, const Vector3& _goal, NavPath& _outPath)
{
	return navAirSystem.FindPath(_handle, _start, _goal, _outPath);
}

NavMeshHandle Navigation::FindNavMeshForSize(float _radius, float _height)
{
	return navigationSystem.FindBySize(_radius, _height);
}

NavAirHandle Navigation::FindAirSpaceForSize(float _radius)
{
	return navAirSystem.FindBySize(_radius);
}

bool Navigation::CollectNavMeshLines(NavMeshHandle _handle, const Vector3& _center, float _range, std::vector<NavLine>& _outLines)
{
	return navigationSystem.CollectEdges(_handle, _center, _range, _outLines);
}

bool Navigation::CollectAirSolidBoxes(NavAirHandle _handle, const Vector3& _center, float _range, std::vector<Box>& _outBoxes)
{
	return navAirSystem.CollectSolidBoxes(_handle, _center, _range, _outBoxes);
}
