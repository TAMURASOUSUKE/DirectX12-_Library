#include "../Navigation/NavGeometryBuilder.h"
#include "../Navigation/NavigationSystem.h"
#include "NavigationInternal.h"
#include "Navigation.h"

namespace
{
	NavigationSystem navigationSystem{}; // 歩ける面と経路の検索の管理システム
}

void NavigationInternal::Initialize()
{
	navigationSystem.Setup();
}

void NavigationInternal::Finish()
{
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

NavMeshHandle Navigation::FindNavMeshForSize(float _radius, float _height)
{
	return navigationSystem.FindBySize(_radius, _height);
}

bool Navigation::CollectNavMeshLines(NavMeshHandle _handle, const Vector3& _center, float _range, std::vector<NavLine>& _outLines)
{
	return navigationSystem.CollectEdges(_handle, _center, _range, _outLines);
}
