#include <algorithm>
#include <limits>
#include "../../Debug/DebugLogs.h"
#include "CurveTangent.h"
#include "CurvePreset.h"

namespace
{
	constexpr float FAST_SLOPE_SCALE{ 2.0f }; // 速い側の傾きが直線の何倍か 2倍なら反対側の傾き0とつり合い行き過ぎない
}

Curve CurvePreset::Create(CurvePresetKind _kind, const Vector2& _start, const Vector2& _end)
{
	if (!(_start.x < _end.x))
	{
		DEBUG_LOG_WARNING("カーブの始点の時間 {} が終点の時間 {} より前ではありません\n", _start.x, _end.x);
		return Curve{};
	}

	CurveKey first{ _start.x, _start.y };
	CurveKey last{ _end.x, _end.y };
	const float slope{ CurveTangent::ComputeSlope(first, last) }; // 直線で結んだ時の傾き
	const float limit{ (std::numeric_limits<float>::max)() };
	const float fastSlope{ std::clamp(slope * FAST_SLOPE_SCALE, -limit, limit) };

	switch (_kind)
	{
	case CurvePresetKind::Linear:
		first.outTangent = slope;
		last.inTangent = slope;
		break;
	case CurvePresetKind::Smooth:
		break; // 両端とも傾き0
	case CurvePresetKind::FastStart:
		first.outTangent = fastSlope;
		break;
	case CurvePresetKind::FastEnd:
		last.inTangent = fastSlope;
		break;
	}

	// 端の外側の傾きは使われないので 左右がつながって見えるように内側とそろえる
	first.inTangent = first.outTangent;
	last.outTangent = last.inTangent;
	return Curve{ first, last };
}
