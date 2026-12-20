#include <array>
#include <cstddef>
#include <utility>
#include "NavGeometryBuilder.h"

namespace
{
	constexpr int BOX_CORNER_COUNT{ 8 }; // 箱の角の数
	// 箱の面を作る角の番号(角の番号は 1の位がX 2の位がY 4の位がZの正の側 外から見た向きに並べる)
	constexpr std::array<std::uint32_t, 36> BOX_INDICES
	{
		0, 4, 6, 0, 6, 2, // Xの負の面
		1, 3, 7, 1, 7, 5, // Xの正の面
		0, 1, 5, 0, 5, 4, // Yの負の面
		2, 6, 7, 2, 7, 3, // Yの正の面
		0, 2, 3, 0, 3, 1, // Zの負の面
		4, 5, 7, 4, 7, 6, // Zの正の面
	};
}

bool NavGeometryBuilder::AppendHeightField(NavGeometry& _geometry, int _countX, int _countZ, float _cellSize, const Vector3& _origin, const std::vector<float>& _heights)
{
	if (_countX < 2 || _countZ < 2 || !(_cellSize > 0.0f)) return false;
	if (_heights.size() != static_cast<std::size_t>(_countX) * static_cast<std::size_t>(_countZ)) return false;

	// 既に入っている頂点の後ろへ足すので番号をその分ずらす
	const std::uint32_t base{ static_cast<std::uint32_t>(_geometry.vertices.size()) };
	for (int z{ 0 }; z < _countZ; z++)
	{
		for (int x{ 0 }; x < _countX; x++)
		{
			const float height{ _heights[static_cast<std::size_t>(z) * _countX + x] };
			_geometry.vertices.push_back(_origin + Vector3{ x * _cellSize, height, z * _cellSize });
		}
	}
	for (int z{ 0 }; z + 1 < _countZ; z++)
	{
		for (int x{ 0 }; x + 1 < _countX; x++)
		{
			// 物理と同じ対角線で割らないと当たりと歩ける面の高さがずれる
			const std::uint32_t corner00{ base + static_cast<std::uint32_t>(z * _countX + x) };
			const std::uint32_t corner10{ corner00 + 1 };
			const std::uint32_t corner01{ corner00 + static_cast<std::uint32_t>(_countX) };
			const std::uint32_t corner11{ corner01 + 1 };
			_geometry.indices.insert(_geometry.indices.end(), { corner00, corner01, corner11, corner00, corner11, corner10 });
		}
	}
	return true;
}

bool NavGeometryBuilder::AppendBox(NavGeometry& _geometry, const Box& _box)
{
	if (!_box.IsValid()) return false;
	const std::uint32_t base{ static_cast<std::uint32_t>(_geometry.vertices.size()) };
	for (int i{ 0 }; i < BOX_CORNER_COUNT; i++)
	{
		// 番号の1 2 4の位を見て角の向きを決める
		const Vector3 local
		{
			(i & 1) ? _box.halfSize.x : -_box.halfSize.x,
			(i & 2) ? _box.halfSize.y : -_box.halfSize.y,
			(i & 4) ? _box.halfSize.z : -_box.halfSize.z,
		};
		_geometry.vertices.push_back(_box.center + _box.rotation.RotateVector(local));
	}
	for (const std::uint32_t index : BOX_INDICES)
	{
		_geometry.indices.push_back(base + index);
	}
	return true;
}

bool NavGeometryBuilder::AppendMesh(NavGeometry& _geometry, const std::vector<Vector3>& _vertices, const std::vector<std::uint32_t>& _indices)
{
	if (_vertices.empty() || _indices.empty() || _indices.size() % 3 != 0) return false;
	for (const std::uint32_t index : _indices)
	{
		if (index >= _vertices.size()) return false;
	}

	// 三角形と基準の点で作る四面体の体積を向き付きで足す 閉じた形なら合計が負の時に面が内側を向いている
	const Vector3 origin{ _vertices[0] };
	double volume{ 0.0 };
	for (std::size_t i{ 0 }; i < _indices.size(); i += 3)
	{
		const Vector3 a{ _vertices[_indices[i]] - origin };
		const Vector3 b{ _vertices[_indices[i + 1]] - origin };
		const Vector3 c{ _vertices[_indices[i + 2]] - origin };
		volume += Vector3::Dot(a, Vector3::Cross(b, c));
	}

	const std::uint32_t base{ static_cast<std::uint32_t>(_geometry.vertices.size()) };
	_geometry.vertices.insert(_geometry.vertices.end(), _vertices.begin(), _vertices.end());
	for (std::size_t i{ 0 }; i < _indices.size(); i += 3)
	{
		std::uint32_t second{ base + _indices[i + 1] };
		std::uint32_t third{ base + _indices[i + 2] };
		if (volume < 0.0) std::swap(second, third); // 2つを入れ替えると面の向きが反対になる
		_geometry.indices.insert(_geometry.indices.end(), { base + _indices[i], second, third });
	}
	return true;
}
