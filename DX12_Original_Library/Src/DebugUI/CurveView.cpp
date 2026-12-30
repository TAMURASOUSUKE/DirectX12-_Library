#include <algorithm>
#include <cmath>
#include <limits>
#include "CurveEditorInternalConstant.h"
#include "CurveView.h"

namespace
{
	// doubleをfloatの有限の範囲へ収める
	float ToFiniteFloat(double _value)
	{
		const double limit{ (std::numeric_limits<float>::max)() };
		return static_cast<float>(std::clamp(_value, -limit, limit));
	}

	// 広さを狭すぎず広すぎない長さに収める _centerは映す数の大きさ
	double LimitLength(double _length, double _center)
	{
		const double minimum{ (std::max)(CURVE_RANGE_MIN, std::abs(_center) * CURVE_RANGE_MIN_RATIO) };
		return std::clamp(_length, minimum, CURVE_RANGE_MAX);
	}

	// 端の数から外側に余白を足した範囲を作る 端どうしが同じ時は1の広さにする
	CurveRange MakeFitRange(double _min, double _max)
	{
		const double center{ (_min + _max) * 0.5 };
		const double length{ LimitLength(_max > _min ? _max - _min : 1.0, center) };
		const double half{ length * (0.5 + CURVE_FIT_MARGIN) };
		return CurveRange{ center - half, center + half };
	}

	// 画面の上の割合の所にある数を動かさずに範囲の広さを倍率で変える
	CurveRange ZoomRange(const CurveRange& _range, double _ratio, double _scale)
	{
		const double fixedValue{ _range.min + _range.GetLength() * _ratio };
		const double length{ LimitLength(_range.GetLength() * _scale, fixedValue) };
		const double min{ fixedValue - length * _ratio };
		return CurveRange{ min, min + length };
	}

	// 範囲を同じ広さのままずらす floatの端より遠くへは行かない
	CurveRange MoveRange(const CurveRange& _range, double _delta)
	{
		const double center{ (_range.min + _range.max) * 0.5 };
		const double moved{ std::clamp(center + _delta, -CURVE_RANGE_MAX, CURVE_RANGE_MAX) };
		const double half{ LimitLength(_range.GetLength(), moved) * 0.5 };
		return CurveRange{ moved - half, moved + half };
	}
}

void CurveView::SetArea(const Vector2& _position, const Vector2& _size)
{
	position = _position;
	size.x = (std::max)(1.0f, _size.x);
	size.y = (std::max)(1.0f, _size.y);
}

void CurveView::Fit(const Curve& _curve)
{
	if (_curve.GetKeyCount() == 0)
	{
		timeRange = MakeFitRange(0.0, 1.0);
		valueRange = MakeFitRange(0.0, 1.0);
		return;
	}

	const double firstTime{ _curve.GetKey(0).time };
	const double lastTime{ _curve.GetKey(_curve.GetKeyCount() - 1).time };
	double minValue{ _curve.GetKey(0).value };
	double maxValue{ minValue };
	for (const CurveKey& key : _curve.GetKeys())
	{
		minValue = (std::min)(minValue, static_cast<double>(key.value));
		maxValue = (std::max)(maxValue, static_cast<double>(key.value));
	}

	// 線はキーの高さを超えて膨らむことがあるので途中の値も調べる
	for (int i{ 0 }; i <= CURVE_FIT_SAMPLE_COUNT; i++)
	{
		const double ratio{ static_cast<double>(i) / CURVE_FIT_SAMPLE_COUNT };
		const float value{ _curve.Evaluate(ToFiniteFloat(firstTime + (lastTime - firstTime) * ratio)) };
		if (!std::isfinite(value)) continue;
		minValue = (std::min)(minValue, static_cast<double>(value));
		maxValue = (std::max)(maxValue, static_cast<double>(value));
	}
	timeRange = MakeFitRange(firstTime, lastTime);
	valueRange = MakeFitRange(minValue, maxValue);
}

void CurveView::Pan(const Vector2& _delta)
{
	// 右と下へ引いたら絵が右と下へ動く 値は上が大きいので縦は逆になる
	timeRange = MoveRange(timeRange, -timeRange.GetLength() * _delta.x / size.x);
	valueRange = MoveRange(valueRange, valueRange.GetLength() * _delta.y / size.y);
}

void CurveView::Zoom(const Vector2& _center, float _timeScale, float _valueScale)
{
	const double timeRatio{ static_cast<double>(_center.x - position.x) / size.x };
	const double valueRatio{ 1.0 - static_cast<double>(_center.y - position.y) / size.y };
	timeRange = ZoomRange(timeRange, timeRatio, _timeScale);
	valueRange = ZoomRange(valueRange, valueRatio, _valueScale);
}

Vector2 CurveView::ToScreen(double _time, double _value) const
{
	const double limit{ CURVE_SCREEN_LIMIT };
	const double x{ (_time - timeRange.min) / timeRange.GetLength() * size.x };
	const double y{ (valueRange.max - _value) / valueRange.GetLength() * size.y };
	return Vector2{ position.x + static_cast<float>(std::clamp(x, -limit, limit)), position.y + static_cast<float>(std::clamp(y, -limit, limit)) };
}

float CurveView::ToTime(float _screenX) const
{
	return ToFiniteFloat(timeRange.min + timeRange.GetLength() * (static_cast<double>(_screenX) - position.x) / size.x);
}

float CurveView::ToValue(float _screenY) const
{
	return ToFiniteFloat(valueRange.max - valueRange.GetLength() * (static_cast<double>(_screenY) - position.y) / size.y);
}

Vector2 CurveView::ToHandle(const CurveKey& _key, CurveDragKind _side) const
{
	// 出ていく側はキーの右 入ってくる側はキーの左に置く
	const bool isOut{ _side == CurveDragKind::OutTangent };
	const double tangent{ isOut ? _key.outTangent : _key.inTangent };
	const double distance{ isOut ? CURVE_HANDLE_LENGTH : -CURVE_HANDLE_LENGTH };

	// 時間が1ピクセル進む間に値が何ピクセル動くかへ直してからキーからの長さをそろえる
	const double timePerPixel{ timeRange.GetLength() / size.x };
	const double valuePerPixel{ valueRange.GetLength() / size.y };
	const double y{ -tangent * timePerPixel / valuePerPixel };
	const double length{ std::hypot(1.0, y) };
	const Vector2 center{ ToScreen(_key.time, _key.value) };
	return Vector2{ center.x + static_cast<float>(distance / length), center.y + static_cast<float>(y * distance / length) };
}

float CurveView::ToTangent(const Vector2& _delta) const
{
	const double timeDelta{ timeRange.GetLength() * _delta.x / size.x };
	const double valueDelta{ -valueRange.GetLength() * _delta.y / size.y };
	return ToFiniteFloat(valueDelta / timeDelta);
}
