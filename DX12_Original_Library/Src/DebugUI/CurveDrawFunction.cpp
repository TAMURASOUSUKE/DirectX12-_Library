#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include "../External/imgui/imgui.h"
#include "CurveEditorInternalConstant.h"
#include "CurveDrawFunction.h"

namespace
{
	// 位置をImGuiの型に直す
	ImVec2 ToImVec2(const Vector2& _position)
	{
		return ImVec2(_position.x, _position.y);
	}

	// 目盛りの間隔を1か2か5に10を何回か掛けた数から選ぶ
	double ComputeGridStep(double _length, float _pixels)
	{
		const double minimum{ _length * CURVE_GRID_MIN_SPACING / _pixels }; // 線が混み合わない一番狭い間隔
		const double power{ std::pow(10.0, std::floor(std::log10(minimum))) };
		if (minimum <= power * 2.0) return power * 2.0;
		if (minimum <= power * 5.0) return power * 5.0;
		return power * 10.0;
	}

	// 時間の範囲の線を画面に映っている分だけ描く
	void DrawSection(ImDrawList& _drawList, const CurveView& _view, const Curve& _curve, double _from, double _to, float _pixelStep, unsigned int _color)
	{
		const double from{ (std::max)(_from, _view.GetTimeRange().min) };
		const double to{ (std::min)(_to, _view.GetTimeRange().max) };
		if (from >= to) return;

		// 区間の両端を必ず通るように分ける キーの所の角がずれない
		const float width{ _view.ToScreen(to, 0.0).x - _view.ToScreen(from, 0.0).x };
		const int count{ (std::max)(1, static_cast<int>(std::ceil(width / _pixelStep))) };
		for (int i{ 0 }; i <= count; i++)
		{
			const double time{ from + (to - from) * i / count };
			const float value{ _curve.Evaluate(static_cast<float>(time)) };
			if (std::isfinite(value)) _drawList.PathLineTo(ToImVec2(_view.ToScreen(time, value)));
		}
		_drawList.PathStroke(_color, CURVE_LINE_THICKNESS);
	}
}

void CurveDrawFunction::DrawGrid(ImDrawList& _drawList, const CurveView& _view)
{
	const Vector2 start{ _view.GetPosition() };
	const Vector2 end{ start.x + _view.GetSize().x, start.y + _view.GetSize().y };
	const unsigned int gridColor{ ToColor(CURVE_GRID_COLOR) };
	const unsigned int axisColor{ ToColor(CURVE_AXIS_COLOR) };
	const unsigned int labelColor{ ToColor(CURVE_LABEL_COLOR) };

	// 縦の線は時間 数は下の端に出す
	const CurveRange& timeRange{ _view.GetTimeRange() };
	const double timeStep{ ComputeGridStep(timeRange.GetLength(), _view.GetSize().x) };
	const double firstTime{ std::ceil(timeRange.min / timeStep) };
	for (int i{ 0 }; i < CURVE_GRID_MAX_LINES; i++)
	{
		const double time{ (firstTime + i) * timeStep };
		if (time > timeRange.max) break;
		const float x{ _view.ToScreen(time, 0.0).x };
		_drawList.AddLine(ImVec2(x, start.y), ImVec2(x, end.y), time == 0.0 ? axisColor : gridColor);
		const std::string label{ std::format("{:.6g}", time) };
		_drawList.AddText(ImVec2(x + CURVE_LABEL_MARGIN, end.y - ImGui::GetFontSize() - CURVE_LABEL_MARGIN), labelColor, label.c_str());
	}

	// 横の線は値 数は左の端に出す
	const CurveRange& valueRange{ _view.GetValueRange() };
	const double valueStep{ ComputeGridStep(valueRange.GetLength(), _view.GetSize().y) };
	const double firstValue{ std::ceil(valueRange.min / valueStep) };
	for (int i{ 0 }; i < CURVE_GRID_MAX_LINES; i++)
	{
		const double value{ (firstValue + i) * valueStep };
		if (value > valueRange.max) break;
		const float y{ _view.ToScreen(0.0, value).y };
		_drawList.AddLine(ImVec2(start.x, y), ImVec2(end.x, y), value == 0.0 ? axisColor : gridColor);
		const std::string label{ std::format("{:.6g}", value) };
		_drawList.AddText(ImVec2(start.x + CURVE_LABEL_MARGIN, y - ImGui::GetFontSize()), labelColor, label.c_str());
	}
}

void CurveDrawFunction::DrawLine(ImDrawList& _drawList, const CurveView& _view, const Curve& _curve, float _pixelStep)
{
	const int count{ _curve.GetKeyCount() };
	if (count == 0) return;

	// 端より外は値が変わらない所なので薄い色で描く
	const unsigned int lineColor{ ToColor(CURVE_LINE_COLOR) };
	const unsigned int holdColor{ ToColor(CURVE_HOLD_COLOR) };
	DrawSection(_drawList, _view, _curve, _view.GetTimeRange().min, _curve.GetKey(0).time, _pixelStep, holdColor);
	for (int i{ 1 }; i < count; i++)
	{
		DrawSection(_drawList, _view, _curve, _curve.GetKey(i - 1).time, _curve.GetKey(i).time, _pixelStep, lineColor);
	}
	DrawSection(_drawList, _view, _curve, _curve.GetKey(count - 1).time, _view.GetTimeRange().max, _pixelStep, holdColor);
}

void CurveDrawFunction::DrawKeys(ImDrawList& _drawList, const CurveView& _view, const Curve& _curve, int _selectedKey)
{
	const unsigned int handleColor{ ToColor(CURVE_HANDLE_COLOR) };
	for (int i{ 0 }; i < _curve.GetKeyCount(); i++)
	{
		const CurveKey& key{ _curve.GetKey(i) };
		const ImVec2 center{ ToImVec2(_view.ToScreen(key.time, key.value)) };
		if (i == _selectedKey)
		{
			// 取っ手はキーの点の下に隠れる順で描く
			for (const CurveDragKind side : { CurveDragKind::InTangent, CurveDragKind::OutTangent })
			{
				if (!HasHandle(_curve, i, side)) continue;
				const ImVec2 handle{ ToImVec2(_view.ToHandle(key, side)) };
				_drawList.AddLine(center, handle, handleColor);
				_drawList.AddCircleFilled(handle, CURVE_HANDLE_RADIUS, handleColor);
			}
		}
		_drawList.AddCircleFilled(center, CURVE_KEY_RADIUS, ToColor(i == _selectedKey ? CURVE_SELECTED_COLOR : CURVE_KEY_COLOR));
	}
}

bool CurveDrawFunction::HasHandle(const Curve& _curve, int _index, CurveDragKind _side)
{
	if (!_curve.IsValidIndex(_index)) return false;
	if (_side == CurveDragKind::InTangent) return _curve.IsValidIndex(_index - 1);
	return _side == CurveDragKind::OutTangent && _curve.IsValidIndex(_index + 1);
}

unsigned int CurveDrawFunction::ToColor(const Vector4& _color)
{
	return ImGui::ColorConvertFloat4ToU32(ImVec4(_color.x, _color.y, _color.z, _color.w));
}
