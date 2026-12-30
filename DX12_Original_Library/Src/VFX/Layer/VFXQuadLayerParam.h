#pragma once
#include "../../Graphics/GraphicsType.h"
#include "../../Param/ParamMacro.h"

// 板の層が持つ値
struct VFXQuadLayerParam
{
	TS_CLASS(VFXQuadLayerParam)

	TS_PARAM_RANGE(float, width, 0.0f, 100.0f, 1.0f) // 板の幅
	TS_PARAM_RANGE(float, height, 0.0f, 100.0f, 1.0f) // 板の高さ
	TS_PARAM_ENUM(BillboardMode, billboardMode, BillboardMode::FaceCamera, "Transformの向き", "カメラの方", "Y軸だけカメラの方") // 向きの決め方
	TS_PARAM_COLOR(color, 1.0f, 1.0f, 1.0f, 1.0f) // 色 Shaderが頂点色を掛ける時だけ効く
	TS_PARAM_RANGE(float, brightness, 0.0f, 50.0f, 1.0f) // 色に掛ける強さ 1を超えるとBloomでにじむ
	TS_PARAM(Curve, sizeCurve) // 大きさの変化 時間が進み具合で値が倍率 キーが無ければ変えない
	TS_PARAM(Curve, alphaCurve) // 不透明度の変化 時間が進み具合で値が倍率 キーが無ければ変えない
};
