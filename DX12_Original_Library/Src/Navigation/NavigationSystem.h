#pragma once
#include <array>
#include <cstdint>
#include <stack>
#include <vector>
#include "NavigationInternalConstant.h"
#include "NavigationInternalType.h"

// 歩ける面の登録と経路の検索を管理する(検索の作業場所を使い回すので複数のスレッドから同時に呼ばない)
class NavigationSystem
{
public:
	NavigationSystem() = default;
	~NavigationSystem() = default;

	NavigationSystem(const NavigationSystem& _other) = delete;
	NavigationSystem& operator=(const NavigationSystem& _other) = delete;

	// 台帳の初期化
	void Setup();

	// 台帳と全部の歩ける面を破棄する
	void Shutdown();

	// 地形の三角形から歩ける面を作る
	NavMeshHandle Create(const NavGeometry& _geometry, const NavAgentDesc& _agent);

	// 保存したバイト列から歩ける面を作る
	NavMeshHandle Create(const std::vector<std::uint8_t>& _bytes);

	// 歩ける面を保存できるバイト列へ直す
	bool Save(NavMeshHandle _handle, std::vector<std::uint8_t>& _outBytes);

	// 歩ける面を破棄する
	bool Destroy(NavMeshHandle _handle);

	// 指定した範囲の中で一番近い歩ける点を探す
	bool FindNearestPoint(NavMeshHandle _handle, const Vector3& _position, const Vector3& _range, Vector3& _outPoint);

	// 真下にある歩ける点のうち一番高い点を探す
	bool FindGround(NavMeshHandle _handle, const Vector3& _position, float _maxDistance, Vector3& _outPoint);

	// 始点から目的地までの経路を探す
	bool FindPath(NavMeshHandle _handle, const Vector3& _start, const Vector3& _goal, NavPath& _outPath);

	// 歩ける面の上をまっすぐ進めるかを調べる(進めない時は止まる点を返す)
	bool IsStraightWalkable(NavMeshHandle _handle, const Vector3& _start, const Vector3& _goal, Vector3& _outPoint);

	// 数フレームに分ける経路の検索を始める(同時に1本だけ)
	bool BeginPath(NavMeshHandle _handle, const Vector3& _start, const Vector3& _goal);

	// 指定した数の多角形だけ調べる 調べ終えたらtrueを返す
	bool StepPath(int _count, int& _outCount);

	// 分けて探した結果を経路へ直す
	bool FinishPath(NavPath& _outPath);

	// 体が入る種類のうち一番小さい歩ける面を探す
	NavMeshHandle FindBySize(float _radius, float _height) const;

	// 中心から指定した範囲にある多角形の辺を集める
	bool CollectEdges(NavMeshHandle _handle, const Vector3& _center, float _range, std::vector<NavLine>& _outLines);

	// 世代付きハンドルから歩ける面のデータを取り出す
	NavMeshData* Lookup(NavMeshHandle _handle);

private:
	// 元データからDetourの面を組み立てて台帳へ入れる
	NavMeshHandle Register(NavMeshBuildData& _source);

	// 体の大きさの範囲で一番近い多角形を探す
	dtPolyRef FindPolygon(const NavMeshData& _navMesh, const Vector3& _position, float* _outPoint) const;

	// pathPolygonsの多角形の並びを曲がり角だけの経路へ直す
	bool BuildCorners(const NavMeshData& _navMesh, const float* _start, const float* _goal, dtPolyRef _goalPolygon, int _polygonCount, NavPath& _outPath);

private:
	std::array<dtPolyRef, MAX_NAV_PATH_COUNT> pathPolygons{}; // 通る多角形の作業用の並び
	std::array<float, MAX_NAV_PATH_COUNT * 3> cornerPoints{}; // 曲がり角の作業用の並び(x y zの順)
	std::vector<NavMeshSlot> slots{}; // 歩ける面の台帳
	std::stack<int> freeList{}; // 破棄されて空いた席
	NavSlicedPath slicedPath{}; // 数フレームに分けて探している経路
	dtQueryFilter filter{}; // 歩ける印の付いた多角形だけを通す条件
};
