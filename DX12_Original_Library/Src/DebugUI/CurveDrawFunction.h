#pragma once
#include "../Math/Curve/Curve.h"
#include "../Math/TSMath.h"
#include "CurveEditorInternalType.h"
#include "CurveView.h"

struct ImDrawList;

// カーブの絵をImGuiの線と点で描く関数群 値は変えない
namespace CurveDrawFunction
{
	// 目盛りの線と数を描く
	void DrawGrid(ImDrawList& _drawList, const CurveView& _view);
	// カーブの線を描く _pixelStepは計算する横の間隔
	void DrawLine(ImDrawList& _drawList, const CurveView& _view, const Curve& _curve, float _pixelStep);
	// キーの点と選んだキーの傾きの取っ手を描く 選んでいない時は_selectedKeyに-1を渡す
	void DrawKeys(ImDrawList& _drawList, const CurveView& _view, const Curve& _curve, int _selectedKey);
	// その側の取っ手を出すか 隣にキーが無い側の傾きは使われないので出さない
	bool HasHandle(const Curve& _curve, int _index, CurveDragKind _side);
	// 色をImGuiの色に直す
	unsigned int ToColor(const Vector4& _color);
}
