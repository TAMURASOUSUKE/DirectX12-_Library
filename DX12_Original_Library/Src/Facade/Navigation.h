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

	// 中心の近くにある歩ける面の辺を集める(確認の表示用)
	bool CollectNavMeshLines(NavMeshHandle _handle, const Vector3& _center, float _range, std::vector<NavLine>& _outLines);
	// 中心の近くにある埋まったマスを集める(確認の表示用)
	bool CollectAirSolidBoxes(NavAirHandle _handle, const Vector3& _center, float _range, std::vector<Box>& _outBoxes);
}
