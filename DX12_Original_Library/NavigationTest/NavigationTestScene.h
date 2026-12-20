#pragma once
#include <vector>
#include "NavigationTestType.h"
#include "../Src/Facade/Physics.h"

// 箱を並べた場面 見た目と物理とNavMeshを同じ箱から作る
class NavigationTestScene
{
public:
	NavigationTestScene() = default;
	~NavigationTestScene() = default;

	// 箱を並べて 物理のBodyとNavMeshと飛べる空間を作る
	bool Initialize();

	// 作った物を片付ける
	void Finish();

	// 箱を塗りつぶして描く
	void Draw() const;

	// 中心の近くのNavMeshの辺と 飛べる空間の埋まったマスを描く
	void DrawNavigation(const Vector3& _center, bool _isMeshVisible, bool _isAirVisible);

	// 点から一番近い箱の表面までの距離 NavMeshの結果を使わずに箱の式だけで求める
	float GetDistance(const Vector3& _point) const;

	NavMeshHandle GetNavMesh() const { return navMesh; }
	NavAirHandle GetAirSpace() const { return airSpace; }

private:
	// 箱を1つ足す
	void AddBox(const Box& _box, const Vector4& _color);

private:
	std::vector<SceneBox> boxes{}; // 場面に置いた箱
	std::vector<BodyHandle> bodies{}; // 箱のBody
	std::vector<NavLine> lines{}; // 表示するNavMeshの辺の作業用の並び
	std::vector<Box> solidBoxes{}; // 表示する埋まったマスの作業用の並び
	NavMeshHandle navMesh{}; // 歩ける面
	NavAirHandle airSpace{}; // 飛べる空間
};
