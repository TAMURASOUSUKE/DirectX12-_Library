#include <algorithm>
#include <cmath>
#include <cstddef>
#include "NavAirSystem.h"
#include "NavAirTree.h"
#include "NavRouteBuilder.h"

namespace
{
	constexpr int MAX_CURVE_SAMPLE_COUNT{ 256 }; // 1つの区間を分ける数の上限
}

namespace
{
	// Catmull-Romで2つ目と3つ目の点の間を補間する 点の間隔の平方根を時間の幅に使う(centripetal)ので 間隔がばらばらでも輪や尖りが出ない
	Vector3 Interpolate(const Vector3& _p0, const Vector3& _p1, const Vector3& _p2, const Vector3& _p3, float _rate)
	{
		const float t1{ std::sqrt(Vector3::Distance(_p0, _p1)) };
		const float t2{ t1 + std::sqrt(Vector3::Distance(_p1, _p2)) };
		const float t3{ t2 + std::sqrt(Vector3::Distance(_p2, _p3)) };
		const float t{ t1 + (t2 - t1) * _rate };
		const Vector3 a1{ Vector3::Lerp(_p0, _p1, t / t1) };
		const Vector3 a2{ Vector3::Lerp(_p1, _p2, (t - t1) / (t2 - t1)) };
		const Vector3 a3{ Vector3::Lerp(_p2, _p3, (t - t2) / (t3 - t2)) };
		const Vector3 b1{ a1 + (a2 - a1) * (t / t2) };
		const Vector3 b2{ a2 + (a3 - a2) * ((t - t1) / (t3 - t1)) };
		return b1 + (b2 - b1) * _rate;
	}
}

bool NavRouteBuilder::BuildAirRoute(NavAirSystem& _sky, NavAirHandle _airSpace, const std::vector<Vector3>& _controlPoints, bool _isLoop, NavPath& _outPath)
{
	_outPath.points.clear();
	_outPath.isReached = false;
	const NavAirData* air{ _sky.Lookup(_airSpace) };
	const int count{ static_cast<int>(_controlPoints.size()) };
	if (!air || count < 2) return false;
	for (int i{ 0 }; i < count; i++)
	{
		// 同じ点が続くと時間の幅が0になって割れない
		const bool hasNext{ _isLoop || i + 1 < count };
		if (!Vector3::IsFinite(_controlPoints[i]) || (hasNext && !(Vector3::DistanceSquared(_controlPoints[i], _controlPoints[(i + 1) % count]) > 0.0f))) return false;
	}

	_outPath.isReached = true;
	_outPath.points.push_back(_controlPoints[0]);
	const int segmentCount{ _isLoop ? count : count - 1 };
	for (int i{ 0 }; i < segmentCount; i++)
	{
		// 両端の外側の点は 輪なら反対側の点 そうでなければ折り返した点を使う
		const Vector3& start{ _controlPoints[i] };
		const Vector3& goal{ _controlPoints[(i + 1) % count] };
		const Vector3 before{ _isLoop ? _controlPoints[(i + count - 1) % count] : i > 0 ? _controlPoints[i - 1] : start * 2.0f - goal };
		const Vector3 after{ _isLoop ? _controlPoints[(i + 2) % count] : i + 2 < count ? _controlPoints[i + 2] : goal * 2.0f - start };

		const int sampleCount{ std::clamp(static_cast<int>(Vector3::Distance(start, goal) / air->desc.cellSize) + 1, 1, MAX_CURVE_SAMPLE_COUNT) };
		const std::size_t first{ _outPath.points.size() };
		bool isClear{ true };
		for (int j{ 1 }; j <= sampleCount && isClear; j++)
		{
			const Vector3 point{ j == sampleCount ? goal : Interpolate(before, start, goal, after, static_cast<float>(j) / static_cast<float>(sampleCount)) };
			isClear = NavAirTree::IsLineClear(*air, _outPath.points.back(), point);
			_outPath.points.push_back(point);
		}
		if (isClear) continue;

		// 地形に当たった区間は曲線を捨てて 避けて飛ぶ経路を入れる
		_outPath.points.resize(first);
		NavPath detour{};
		if (!_sky.FindPath(_airSpace, start, goal, detour) || !detour.isReached)
		{
			_outPath.isReached = false;
			return false;
		}
		_outPath.points.insert(_outPath.points.end(), detour.points.begin() + 1, detour.points.end());
	}
	return true;
}
