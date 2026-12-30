#pragma once
#include "Curve.h"
#include "CurveType.h"

// キーの傾きを前後のキーから決める関数群
namespace CurveTangent
{
	// 2つのキーを結ぶ直線の傾きを返す 同じ時間の時は0
	float ComputeSlope(const CurveKey& _from, const CurveKey& _to);
	// 番号のキーの傾きを種類に合わせて決める 隣が片方しか無い時はそちらだけを使う
	bool Apply(Curve& _curve, int _index, CurveTangentKind _kind, CurveTangentSide _side);
}
