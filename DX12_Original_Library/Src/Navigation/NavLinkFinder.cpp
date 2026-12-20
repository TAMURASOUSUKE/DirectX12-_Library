#include <cmath>
#include "NavAirSystem.h"
#include "NavAirTree.h"
#include "NavigationSystem.h"
#include "NavLinkFinder.h"

namespace
{
	constexpr float LINK_RADIUS_RATE{ 2.0f }; // 真上の空きを探す高さ(体の半径の何倍か)
	constexpr float LINK_CELL_COUNT{ 3.0f }; // 真上の空きを探す高さに足すマスの数
	constexpr float LINK_STEP_RATE{ 0.25f }; // 真上へ調べる細かさ(マスの1辺に対する割合)
	constexpr float DROP_STEP_RATE{ 0.5f }; // 縁の先へ調べる細かさ(体の半径に対する割合)
	constexpr float DROP_LOOK_RATE{ 4.0f }; // 縁を探す長さ(体の半径の何倍か)
	constexpr int LINK_RING_COUNT{ 4 }; // 候補の輪の数
	constexpr int LINK_ANGLE_COUNT{ 8 }; // 1つの輪の候補の数
	constexpr int DROP_STEP_COUNT{ 8 }; // 縁の先へ調べる回数
}

namespace
{
	// 歩ける点の真上で一番低い空きを探す
	bool FindAirAbove(NavigationSystem& _ground, const NavAirData& _air, NavMeshHandle _navMesh, const Vector3& _point, Vector3& _outPoint)
	{
		// 空間は地面を体の半径だけ太らせてあるので その厚みを抜けた所に空きがある それより上まで探すと橋の上などの別の場所を拾う
		const float limit{ _air.desc.radius * LINK_RADIUS_RATE + _air.desc.cellSize * LINK_CELL_COUNT };
		const float step{ _air.desc.cellSize * LINK_STEP_RATE };
		for (float height{ _air.desc.radius }; height <= limit; height += step)
		{
			const Vector3 point{ _point.x, _point.y + height, _point.z };
			NavAirCell cell{};
			if (!NavAirTree::ToCell(_air, point, cell) || !NavAirTree::FindFreeCell(_air, cell.x, cell.y, cell.z, cell)) continue;

			// 間に別の歩ける面があるなら そこは天井の上なので使わない
			Vector3 ground{};
			if (!_ground.FindGround(_navMesh, point, height + step, ground) || ground.y - _point.y > step) return false;
			_outPoint = point;
			return true;
		}
		return false;
	}
}

bool NavLinkFinder::FindLink(NavigationSystem& _ground, NavAirSystem& _sky, NavMeshHandle _navMesh, NavAirHandle _airSpace, const Vector3& _position, float _range, NavLink& _outLink)
{
	const NavMeshData* navMesh{ _ground.Lookup(_navMesh) };
	const NavAirData* air{ _sky.Lookup(_airSpace) };
	if (!navMesh || !air || !Vector3::IsFinite(_position) || !(_range > 0.0f)) return false;

	// 近い輪から順に調べて最初に見つかった点を使う
	const float ringStep{ _range / LINK_RING_COUNT };
	for (int ring{ 0 }; ring <= LINK_RING_COUNT; ring++)
	{
		const int angleCount{ ring == 0 ? 1 : LINK_ANGLE_COUNT };
		for (int i{ 0 }; i < angleCount; i++)
		{
			const float angle{ Math::PI * 2.0f * static_cast<float>(i) / static_cast<float>(angleCount) };
			const Vector3 candidate{ _position + Vector3{ std::cos(angle), 0.0f, std::sin(angle) } * (ringStep * ring) };
			// 高低差のある地形でも拾えるように 縦は横の範囲と同じだけ見る
			const Vector3 range{ ringStep, _range, ringStep };
			NavLink link{};
			if (!_ground.FindNearestPoint(_navMesh, candidate, range, link.ground)) continue;
			if (!FindAirAbove(_ground, *air, _navMesh, link.ground, link.air)) continue;
			_outLink = link;
			return true;
		}
	}
	return false;
}

bool NavLinkFinder::FindDropPoint(NavigationSystem& _ground, NavMeshHandle _navMesh, const Vector3& _position, const Vector3& _direction, float _maxDrop, Vector3& _outPoint)
{
	const NavMeshData* navMesh{ _ground.Lookup(_navMesh) };
	const Vector3 flat{ _direction.x, 0.0f, _direction.z };
	if (!navMesh || !Vector3::IsFinite(_position) || !Vector3::IsFinite(flat) || !(flat.LengthSquared() > 0.0f) || !(_maxDrop > 0.0f)) return false;
	const Vector3 direction{ Vector3::Normalized(flat) };
	const NavAgentDesc& agent{ navMesh->source.agent };

	// 面の上をまっすぐ進んで縁を見つける 最後まで進めたなら縁は近くに無い
	Vector3 edge{};
	if (_ground.IsStraightWalkable(_navMesh, _position, _position + direction * (agent.radius * DROP_LOOK_RATE), edge)) return false;

	// 縁から少しずつ先へ出て 登れる段より低い面が真下にある所を探す
	for (int i{ 1 }; i <= DROP_STEP_COUNT; i++)
	{
		const Vector3 probe{ edge + direction * (agent.radius * DROP_STEP_RATE * i) + Vector3::Up * agent.stepHeight };
		Vector3 ground{};
		if (!_ground.FindGround(_navMesh, probe, _maxDrop + agent.stepHeight, ground)) continue;
		if (edge.y - ground.y <= agent.stepHeight) return false; // 同じ高さの面に続いているので飛び降りる所ではない
		_outPoint = ground;
		return true;
	}
	return false;
}
