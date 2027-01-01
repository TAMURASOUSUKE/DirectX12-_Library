#pragma once
#include "../Facade/Param.h"

// モデル描画の調整する値 1行足すとParamのWindowの欄と保存が付く
struct ModelRenderParam
{
	TS_CLASS(ModelRenderParam)

	TS_PARAM_RANGE(float, normalStrength, 0.0f, 2.0f, 1.0f) // 全モデル共通の法線マップの強さ glTFのmaterialの強さに掛ける
};
