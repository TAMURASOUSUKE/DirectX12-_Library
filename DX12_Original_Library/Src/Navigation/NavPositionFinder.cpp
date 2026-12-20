#include <algorithm>
#include <cmath>
#include <vector>
#include "NavAirSystem.h"
#include "NavigationSystem.h"
#include "NavPositionFinder.h"

namespace
{
	constexpr float SNAP_RATE{ 0.5f }; // 候補を面や空きへ寄せる時に探す幅(輪の間隔に対する割合)
	constexpr float MIN_SNAP_RANGE{ 0.5f }; // 寄せる幅の下限
}

namespace
{
	// 点数を付けた候補
	struct PositionCandidate
	{
		Vector3 point{}; // 位置
		float score{ 0.0f }; // 小さいほどよい
	};

	// 輪の番号を下限から上限までの値へ直す 1つだけなら下限を使う
	float ToStepValue(float _min, float _max, int _index, int _count)
	{
		if (_count <= 1) return _min;
		return _min + (_max - _min) * static_cast<float>(_index) / static_cast<float>(_count - 1);
	}

	// 設定が使える値かを調べる
	bool IsValidDesc(const NavPositionDesc& _desc)
	{
		if (!Vector3::IsFinite(_desc.center) || !Vector3::IsFinite(_desc.from)) return false;
		if (!(_desc.minDistance >= 0.0f) || !(_desc.maxDistance >= _desc.minDistance) || !(_desc.maxHeight >= _desc.minHeight)) return false;
		return _desc.ringCount > 0 && _desc.angleCount > 0 && _desc.layerCount > 0;
	}

	// 寄せる時に探す幅を返す
	float GetSnapRange(const NavPositionDesc& _desc)
	{
		return std::max((_desc.maxDistance - _desc.minDistance) / static_cast<float>(_desc.ringCount) * SNAP_RATE, MIN_SNAP_RANGE);
	}

	// 寄せた後の点が距離の条件を守っていれば点数を付けて足す
	void AddCandidate(const NavPositionDesc& _desc, const Vector3& _point, std::vector<PositionCandidate>& _outCandidates)
	{
		const Vector3 offset{ _point - _desc.center };
		const float distance{ std::sqrt(offset.x * offset.x + offset.z * offset.z) };
		if (distance < _desc.minDistance || distance > _desc.maxDistance) return;
		const float score{ std::abs(distance - _desc.idealDistance) * _desc.idealWeight + Vector3::Distance(_point, _desc.from) * _desc.travelWeight };
		_outCandidates.push_back(PositionCandidate{ _point, score });
	}

	// よい順にゲームの条件を確かめて 最初に通った候補を使う 重い判定は必要な回数だけで済む
	bool SelectBest(std::vector<PositionCandidate>& _candidates, const NavPositionTest& _test, Vector3& _outPoint)
	{
		std::sort(_candidates.begin(), _candidates.end(), [](const PositionCandidate& _a, const PositionCandidate& _b) { return _a.score < _b.score; });
		for (const PositionCandidate& candidate : _candidates)
		{
			if (_test && !_test(candidate.point)) continue;
			_outPoint = candidate.point;
			return true;
		}
		return false;
	}

	// 輪の上の点を返す
	Vector3 ToRingPoint(const NavPositionDesc& _desc, int _ring, int _angle)
	{
		const float distance{ ToStepValue(_desc.minDistance, _desc.maxDistance, _ring, _desc.ringCount) };
		const float angle{ Math::PI * 2.0f * static_cast<float>(_angle) / static_cast<float>(_desc.angleCount) };
		return _desc.center + Vector3{ std::cos(angle), 0.0f, std::sin(angle) } * distance;
	}
}

bool NavPositionFinder::FindGroundPosition(NavigationSystem& _ground, NavMeshHandle _navMesh, const NavPositionDesc& _desc, const NavPositionTest& _test, Vector3& _outPoint)
{
	if (!IsValidDesc(_desc)) return false;
	const float snap{ GetSnapRange(_desc) };
	std::vector<PositionCandidate> candidates{};
	for (int ring{ 0 }; ring < _desc.ringCount; ring++)
	{
		for (int angle{ 0 }; angle < _desc.angleCount; angle++)
		{
			Vector3 point{};
			// 坂の上でも拾えるように 縦は囲む距離の上限まで見る
			if (_ground.FindNearestPoint(_navMesh, ToRingPoint(_desc, ring, angle), Vector3{ snap, _desc.maxDistance, snap }, point)) AddCandidate(_desc, point, candidates);
		}
	}
	return SelectBest(candidates, _test, _outPoint);
}

bool NavPositionFinder::FindAirPosition(NavAirSystem& _sky, NavAirHandle _airSpace, const NavPositionDesc& _desc, const NavPositionTest& _test, Vector3& _outPoint)
{
	if (!IsValidDesc(_desc)) return false;
	const float snap{ GetSnapRange(_desc) };
	std::vector<PositionCandidate> candidates{};
	for (int layer{ 0 }; layer < _desc.layerCount; layer++)
	{
		const float height{ ToStepValue(_desc.minHeight, _desc.maxHeight, layer, _desc.layerCount) };
		for (int ring{ 0 }; ring < _desc.ringCount; ring++)
		{
			for (int angle{ 0 }; angle < _desc.angleCount; angle++)
			{
				Vector3 point{};
				if (_sky.FindNearestPoint(_airSpace, ToRingPoint(_desc, ring, angle) + Vector3::Up * height, snap, point)) AddCandidate(_desc, point, candidates);
			}
		}
	}
	return SelectBest(candidates, _test, _outPoint);
}
