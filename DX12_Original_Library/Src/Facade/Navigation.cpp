#include "../Navigation/NavAirSystem.h"
#include "../Navigation/NavGeometryBuilder.h"
#include "../Navigation/NavigationSystem.h"
#include "../Navigation/NavLinkFinder.h"
#include "../Navigation/NavMoverSystem.h"
#include "../Navigation/NavPositionFinder.h"
#include "../Navigation/NavRouteBuilder.h"
#include "NavigationInternal.h"
#include "Navigation.h"

namespace
{
	NavigationSystem navigationSystem{}; // 歩ける面と経路の検索の管理システム
	NavAirSystem navAirSystem{}; // 飛べる空間と空の経路の検索の管理システム
	NavMoverSystem navMoverSystem{}; // 経路に沿って動く体の管理システム
}

void NavigationInternal::Initialize()
{
	navigationSystem.Setup();
	navAirSystem.Setup();
	navMoverSystem.Setup(navigationSystem, navAirSystem);
}

void NavigationInternal::Finish()
{
	// 初期化と逆の順で終了する
	navMoverSystem.Shutdown();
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

bool Navigation::FindLink(NavMeshHandle _navMesh, NavAirHandle _airSpace, const Vector3& _position, float _range, NavLink& _outLink)
{
	return NavLinkFinder::FindLink(navigationSystem, navAirSystem, _navMesh, _airSpace, _position, _range, _outLink);
}

bool Navigation::FindDropPoint(NavMeshHandle _handle, const Vector3& _position, const Vector3& _direction, float _maxDrop, Vector3& _outPoint)
{
	return NavLinkFinder::FindDropPoint(navigationSystem, _handle, _position, _direction, _maxDrop, _outPoint);
}

bool Navigation::FindPosition(NavMeshHandle _handle, const NavPositionDesc& _desc, const NavPositionTest& _test, Vector3& _outPoint)
{
	return NavPositionFinder::FindGroundPosition(navigationSystem, _handle, _desc, _test, _outPoint);
}

bool Navigation::FindAirPosition(NavAirHandle _handle, const NavPositionDesc& _desc, const NavPositionTest& _test, Vector3& _outPoint)
{
	return NavPositionFinder::FindAirPosition(navAirSystem, _handle, _desc, _test, _outPoint);
}

bool Navigation::BuildAirRoute(NavAirHandle _handle, const std::vector<Vector3>& _controlPoints, bool _isLoop, NavPath& _outPath)
{
	return NavRouteBuilder::BuildAirRoute(navAirSystem, _handle, _controlPoints, _isLoop, _outPath);
}

NavMoverHandle Navigation::CreateMover(const NavMoverDesc& _desc, const Vector3& _position)
{
	return navMoverSystem.Create(_desc, _position);
}

bool Navigation::DestroyMover(NavMoverHandle _handle)
{
	return navMoverSystem.Destroy(_handle);
}

bool Navigation::SetMoverTransform(NavMoverHandle _handle, const Vector3& _position, const Vector3& _velocity)
{
	return navMoverSystem.SetTransform(_handle, _position, _velocity);
}

bool Navigation::SetMoverGoal(NavMoverHandle _handle, const Vector3& _goal, NavMoveMode _mode)
{
	return navMoverSystem.SetGoal(_handle, _goal, _mode);
}

bool Navigation::SetMoverRoute(NavMoverHandle _handle, const NavPath& _route, bool _isLoop)
{
	return navMoverSystem.SetRoute(_handle, _route, _isLoop);
}

bool Navigation::SetMoverWaypoints(NavMoverHandle _handle, const std::vector<NavWaypoint>& _waypoints, bool _isLoop)
{
	return navMoverSystem.SetWaypoints(_handle, _waypoints, _isLoop);
}

bool Navigation::ResumeMoverWaypoints(NavMoverHandle _handle)
{
	return navMoverSystem.ResumeWaypoints(_handle);
}

bool Navigation::StopMover(NavMoverHandle _handle)
{
	return navMoverSystem.Stop(_handle);
}

void Navigation::UpdateMovers(float _deltaTime, const std::vector<NavObstacle>& _obstacles)
{
	navMoverSystem.Update(_deltaTime, _obstacles);
}

bool Navigation::GetMoverState(NavMoverHandle _handle, NavMoverState& _outState)
{
	return navMoverSystem.GetState(_handle, _outState);
}

bool Navigation::GetMoverPath(NavMoverHandle _handle, NavPath& _outPath)
{
	return navMoverSystem.GetPath(_handle, _outPath);
}

bool Navigation::CollectNavMeshLines(NavMeshHandle _handle, const Vector3& _center, float _range, std::vector<NavLine>& _outLines)
{
	return navigationSystem.CollectEdges(_handle, _center, _range, _outLines);
}

bool Navigation::CollectAirSolidBoxes(NavAirHandle _handle, const Vector3& _center, float _range, std::vector<Box>& _outBoxes)
{
	return navAirSystem.CollectSolidBoxes(_handle, _center, _range, _outBoxes);
}
