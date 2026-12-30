#pragma once
#include "../../Param/ParamMacro.h"

// 帯の層が持つ値
struct VFXTrailLayerParam
{
	TS_CLASS(VFXTrailLayerParam)

	TS_PARAM_RANGE(float, width, 0.0f, 100.0f, 1.0f) // 帯の幅
	TS_PARAM_RANGE(int, pointCount, 2, 256, 32) // 覚えておく点の数 変えると枠を作り直す
	TS_PARAM_RANGE(float, pointLife, 0.01f, 10.0f, 0.35f) // 点が消えるまでの秒数
	TS_PARAM_COLOR(color, 1.0f, 1.0f, 1.0f, 1.0f) // 色 Shaderが頂点色を掛ける時だけ効く
	TS_PARAM_RANGE(float, brightness, 0.0f, 50.0f, 1.0f) // 色に掛ける強さ 1を超えるとBloomでにじむ
};
