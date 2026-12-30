#pragma once
#include "../Vector/Vector2.h"
#include "Curve.h"
#include "CurveType.h"

// よく使う形のカーブを作る関数群
namespace CurvePreset
{
	// 始点から終点へ向かうカーブを作る xが時間でyが値 始点の時間が終点より前でない時は空のカーブ
	Curve Create(CurvePresetKind _kind, const Vector2& _start = Vector2{ 0.0f, 0.0f }, const Vector2& _end = Vector2{ 1.0f, 1.0f });
}
