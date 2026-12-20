#pragma once
#include <cstdint>
#include <stack>
#include <vector>
#include "../Collision/Collider.h"
#include "NavAirInternalType.h"
#include "NavAirSearch.h"

// 飛べる空間の登録と空の経路の検索を管理する(検索の作業場所を使い回すので複数のスレッドから同時に呼ばない)
class NavAirSystem
{
public:
	NavAirSystem() = default;
	~NavAirSystem() = default;

	NavAirSystem(const NavAirSystem& _other) = delete;
	NavAirSystem& operator=(const NavAirSystem& _other) = delete;

	// 台帳の初期化
	void Setup();

	// 台帳と全部の飛べる空間を破棄する
	void Shutdown();

	// 地形の三角形から飛べる空間を作る
	NavAirHandle Create(const NavGeometry& _geometry, const NavAirDesc& _desc);

	// 保存したバイト列から飛べる空間を作る
	NavAirHandle Create(const std::vector<std::uint8_t>& _bytes);

	// 飛べる空間を保存できるバイト列へ直す
	bool Save(NavAirHandle _handle, std::vector<std::uint8_t>& _outBytes);

	// 飛べる空間を破棄する
	bool Destroy(NavAirHandle _handle);

	// 一番近い空いている点を探す
	bool FindNearestPoint(NavAirHandle _handle, const Vector3& _position, float _range, Vector3& _outPoint);

	// まっすぐ飛べるかを調べる
	bool IsLineClear(NavAirHandle _handle, const Vector3& _start, const Vector3& _goal);

	// 始点から目的地までの空の経路を探す
	bool FindPath(NavAirHandle _handle, const Vector3& _start, const Vector3& _goal, NavPath& _outPath);

	// 体の半径が入る種類のうち一番小さい飛べる空間を探す
	NavAirHandle FindBySize(float _radius) const;

	// 中心から指定した範囲にある埋まったマスを集める
	bool CollectSolidBoxes(NavAirHandle _handle, const Vector3& _center, float _range, std::vector<Box>& _outBoxes);

	// 世代付きハンドルから飛べる空間のデータを取り出す
	NavAirData* Lookup(NavAirHandle _handle);

private:
	// 作ったデータを台帳へ入れる
	NavAirHandle Register(NavAirData& _air);

private:
	NavAirSearch search{}; // その場で最後まで探す時の作業場所
	std::vector<NavAirSlot> slots{}; // 飛べる空間の台帳
	std::stack<int> freeList{}; // 破棄されて空いた席
};
