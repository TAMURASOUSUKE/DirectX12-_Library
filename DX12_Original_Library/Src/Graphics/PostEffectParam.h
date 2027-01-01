#pragma once
#include "GraphicsType.h"
#include "../Param/ParamMacro.h"

// 露出とBloomと色調補正の調整する値 1行足すとParamのWindowの欄と保存が付く
// 最初の値はGraphicsType.hのDescに書いた物を使い、2か所に同じ数を書かない
struct PostEffectParam
{
	TS_CLASS(PostEffectParam)

	TS_PARAM_RANGE(float, exposure, -5.0f, 5.0f, 0.0f) // 露出の段 1段上げると明るさが2倍

	TS_PARAM(bool, bloomEnabled, BloomDesc{}.enabled) // Bloomを掛けるか
	TS_PARAM_RANGE(float, bloomThreshold, 0.0f, 8.0f, BloomDesc{}.threshold) // にじませ始める明るさ
	TS_PARAM_RANGE(float, bloomSoftness, 0.0f, 1.0f, BloomDesc{}.softness) // しきい値の境目をなめらかにする割合
	TS_PARAM_RANGE(float, bloomStrength, 0.0f, 2.0f, BloomDesc{}.strength) // にじむ光の強さ
	TS_PARAM_RANGE(float, bloomSpread, 0.0f, 1.0f, BloomDesc{}.spread) // 光の広がり

	TS_PARAM(bool, gradingEnabled, ColorGradingDesc{}.enabled) // 色調補正を掛けるか
	TS_PARAM_COLOR(shadowColor, ColorGradingDesc{}.shadowColor) // 影を寄せる色
	TS_PARAM_COLOR(highlightColor, ColorGradingDesc{}.highlightColor) // 明るい所を寄せる色
	TS_PARAM_RANGE(float, gradingBalance, 0.01f, 1.0f, ColorGradingDesc{}.balance) // 2つの色が半分ずつ混ざる明るさ
	TS_PARAM_RANGE(float, gradingContrast, 0.01f, 2.0f, ColorGradingDesc{}.contrast) // 明暗の差
	TS_PARAM_RANGE(float, gradingSaturation, 0.0f, 2.0f, ColorGradingDesc{}.saturation) // 色の鮮やかさ
};
