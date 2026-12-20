#pragma once
#include <cstdint>
#include <vector>
#include "../Collision/Collider.h"
#include "NavigationType.h"

// 地形の形を歩ける面の元になる三角形へ直して足す
namespace NavGeometryBuilder
{
	// 高さの格子を足す(高さはheights[z * countX + x]の並び)
	bool AppendHeightField(NavGeometry& _geometry, int _countX, int _countZ, float _cellSize, const Vector3& _origin, const std::vector<float>& _heights);

	// 箱を足す
	bool AppendBox(NavGeometry& _geometry, const Box& _box);

	// 閉じた形のメッシュを足す(三角形の向きが内側なら外側へそろえる)
	bool AppendMesh(NavGeometry& _geometry, const std::vector<Vector3>& _vertices, const std::vector<std::uint32_t>& _indices);
}
