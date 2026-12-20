#pragma once
#include <cstdint>
#include <vector>
#include "../Math/TSMath.h"
#include "../Collision/Collider.h"
#include "../Navigation/NavigationType.h"

// 歩ける面を作る機能と経路を探す機能を提供する
namespace Navigation
{
	// 高さの格子を地形へ足す(高さはheights[z * countX + x]の並び)
	bool AppendHeightField(NavGeometry& _geometry, int _countX, int _countZ, float _cellSize, const Vector3& _origin, const std::vector<float>& _heights);
	// 箱を地形へ足す
	bool AppendBox(NavGeometry& _geometry, const Box& _box);
	// 閉じた形のメッシュを地形へ足す
	bool AppendMesh(NavGeometry& _geometry, const std::vector<Vector3>& _vertices, const std::vector<std::uint32_t>& _indices);

	// 地形から体の種類に合わせた歩ける面を作る(時間がかかるので先に作って保存しておく)
	NavMeshHandle CreateNavMesh(const NavGeometry& _geometry, const NavAgentDesc& _agent);
	// 保存したバイト列から歩ける面を作る
	NavMeshHandle CreateNavMesh(const std::vector<std::uint8_t>& _bytes);
	// 歩ける面を保存できるバイト列へ直す
	bool SaveNavMesh(NavMeshHandle _handle, std::vector<std::uint8_t>& _outBytes);
	// 歩ける面を破棄する
	bool DestroyNavMesh(NavMeshHandle _handle);

	// 指定した範囲の中で一番近い歩ける点を探す
	bool FindNearestPoint(NavMeshHandle _handle, const Vector3& _position, const Vector3& _range, Vector3& _outPoint);
	// 真下にある歩ける点のうち一番高い点を探す
	bool FindGround(NavMeshHandle _handle, const Vector3& _position, float _maxDistance, Vector3& _outPoint);
	// 始点から目的地までの経路を探す
	bool FindPath(NavMeshHandle _handle, const Vector3& _start, const Vector3& _goal, NavPath& _outPath);
	// 歩ける面の上をまっすぐ進めるかを調べる(進めない時は止まる点を返す)
	bool IsStraightWalkable(NavMeshHandle _handle, const Vector3& _start, const Vector3& _goal, Vector3& _outPoint);

	// 地形から体の種類に合わせた飛べる空間を作る(時間がかかるので先に作って保存しておく)
	NavAirHandle CreateAirSpace(const NavGeometry& _geometry, const NavAirDesc& _desc);
	// 保存したバイト列から飛べる空間を作る
	NavAirHandle CreateAirSpace(const std::vector<std::uint8_t>& _bytes);
	// 飛べる空間を保存できるバイト列へ直す
	bool SaveAirSpace(NavAirHandle _handle, std::vector<std::uint8_t>& _outBytes);
	// 飛べる空間を破棄する
	bool DestroyAirSpace(NavAirHandle _handle);

	// 一番近い空いている点を探す
	bool FindNearestAirPoint(NavAirHandle _handle, const Vector3& _position, float _range, Vector3& _outPoint);
	// まっすぐ飛べるかを調べる
	bool IsStraightFlyable(NavAirHandle _handle, const Vector3& _start, const Vector3& _goal);
	// 始点から目的地までの空の経路を探す
	bool FindAirPath(NavAirHandle _handle, const Vector3& _start, const Vector3& _goal, NavPath& _outPath);

	// 体が入る種類のうち一番小さい歩ける面を探す(無いなら無効なハンドル)
	NavMeshHandle FindNavMeshForSize(float _radius, float _height);
	// 体が入る種類のうち一番小さい飛べる空間を探す(無いなら無効なハンドル)
	NavAirHandle FindAirSpaceForSize(float _radius);

	// 位置の近くで離着陸できる点を探す
	bool FindLink(NavMeshHandle _navMesh, NavAirHandle _airSpace, const Vector3& _position, float _range, NavLink& _outLink);
	// 縁の先へ飛び降りた時に落ちる先を探す
	bool FindDropPoint(NavMeshHandle _handle, const Vector3& _position, const Vector3& _direction, float _maxDrop, Vector3& _outPoint);
	// 相手の周りで立つ場所を選ぶ(候補を使ってよいかは_testで決める)
	bool FindPosition(NavMeshHandle _handle, const NavPositionDesc& _desc, const NavPositionTest& _test, Vector3& _outPoint);
	// 相手の周りで飛ぶ場所を選ぶ(候補を使ってよいかは_testで決める)
	bool FindAirPosition(NavAirHandle _handle, const NavPositionDesc& _desc, const NavPositionTest& _test, Vector3& _outPoint);
	// 決まった点を滑らかにつないだ空の道筋を作る
	bool BuildAirRoute(NavAirHandle _handle, const std::vector<Vector3>& _controlPoints, bool _isLoop, NavPath& _outPath);

	// 経路に沿って動く体を登録する
	NavMoverHandle CreateMover(const NavMoverDesc& _desc, const Vector3& _position);
	// 動く体を破棄する
	bool DestroyMover(NavMoverHandle _handle);
	// ゲームが実際に動かした後の足元の位置と速度を伝える
	bool SetMoverTransform(NavMoverHandle _handle, const Vector3& _position, const Vector3& _velocity);
	// 目的地を足元の位置で決める(追いかける時は毎フレーム呼んでよい)
	bool SetMoverGoal(NavMoverHandle _handle, const Vector3& _goal, NavMoveMode _mode);
	// 決まった道筋に沿って飛ばす(飛んでいる時だけ)
	bool SetMoverRoute(NavMoverHandle _handle, const NavPath& _route, bool _isLoop);
	// 点を順に回らせる(歩く点と飛ぶ点を混ぜてよい SetMoverGoalやStopMoverで止まる)
	bool SetMoverWaypoints(NavMoverHandle _handle, const std::vector<NavWaypoint>& _waypoints, bool _isLoop);
	// 止めた巡回を向かっていた点から続ける(追いかけ終わった時など)
	bool ResumeMoverWaypoints(NavMoverHandle _handle);
	// 目的地を捨てて止まる
	bool StopMover(NavMoverHandle _handle);
	// 全部の動く体の次の速度を決める(固定更新の中で1回呼ぶ _obstaclesにはPlayerなど避けてくれない相手を入れる)
	void UpdateMovers(float _deltaTime, const std::vector<NavObstacle>& _obstacles);
	// 次の速度と今の段階を取得する
	bool GetMoverState(NavMoverHandle _handle, NavMoverState& _outState);
	// 進んでいる経路を取得する
	bool GetMoverPath(NavMoverHandle _handle, NavPath& _outPath);

	// 中心の近くにある歩ける面の辺を集める(確認の表示用)
	bool CollectNavMeshLines(NavMeshHandle _handle, const Vector3& _center, float _range, std::vector<NavLine>& _outLines);
	// 中心の近くにある埋まったマスを集める(確認の表示用)
	bool CollectAirSolidBoxes(NavAirHandle _handle, const Vector3& _center, float _range, std::vector<Box>& _outBoxes);
}
