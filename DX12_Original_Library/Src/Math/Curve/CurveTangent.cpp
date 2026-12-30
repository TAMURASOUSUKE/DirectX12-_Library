#include <algorithm>
#include <limits>
#include "CurveTangent.h"

float CurveTangent::ComputeSlope(const CurveKey& _from, const CurveKey& _to)
{
	// 大きな数どうしの引き算がfloatの上限を超えないようにdoubleで計算する
	const double duration{ static_cast<double>(_to.time) - static_cast<double>(_from.time) };
	if (duration == 0.0) return 0.0f;

	constexpr double LIMIT{ (std::numeric_limits<float>::max)() };
	const double slope{ (static_cast<double>(_to.value) - static_cast<double>(_from.value)) / duration };
	return static_cast<float>(std::clamp(slope, -LIMIT, LIMIT));
}

bool CurveTangent::Apply(Curve& _curve, int _index, CurveTangentKind _kind, CurveTangentSide _side)
{
	if (!_curve.IsValidIndex(_index)) return false;

	CurveKey key{ _curve.GetKey(_index) };
	const bool hasPrevious{ _curve.IsValidIndex(_index - 1) };
	const bool hasNext{ _curve.IsValidIndex(_index + 1) };
	float inTangent{ 0.0f };
	float outTangent{ 0.0f };

	// 1つしか無い時は結ぶ相手がいないので0のまま
	if (_kind != CurveTangentKind::Flat && (hasPrevious || hasNext))
	{
		const CurveKey& previous{ hasPrevious ? _curve.GetKey(_index - 1) : key };
		const CurveKey& next{ hasNext ? _curve.GetKey(_index + 1) : key };
		if (_kind == CurveTangentKind::Smooth)
		{
			inTangent = ComputeSlope(previous, next);
			outTangent = inTangent;
		}
		else
		{
			// 端のキーは隣がいる側の傾きを両方に使う
			inTangent = hasPrevious ? ComputeSlope(previous, key) : ComputeSlope(key, next);
			outTangent = hasNext ? ComputeSlope(key, next) : inTangent;
		}
	}

	if (_side != CurveTangentSide::Out) key.inTangent = inTangent;
	if (_side != CurveTangentSide::In) key.outTangent = outTangent;
	return _curve.SetKey(_index, key) >= 0;
}
