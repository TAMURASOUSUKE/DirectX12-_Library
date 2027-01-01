#pragma once
#include <string>
#include <vector>
#include "../Param/ParamMacro.h"

// 演出と層の調整する値 種類ごとの値はLayerのフォルダの種類の名前のファイルに書く

// 演出1つが持つ値
struct VFXEffectParam
{
	TS_CLASS(VFXEffectParam)

	TS_PARAM_RANGE(int, maxInstances, 1, 64, 4) // 同時に再生できる数 層はこの数だけ枠を用意する 超えると一番古い再生を止めて新しい方を出す
	TS_PARAM(std::vector<int>, layerIDs) // 層の番号 並んでいる順 番号がファイルの名前になる
	TS_PARAM(int, nextLayerID, 1) // 次に足す層の番号 消した層の番号は使い回さない
};

// どの種類の層も持つ値 種類の値とは別の変数として並べて持つ
// Paramは先頭のアドレスで個体を見分けるので 種類の値の最初のメンバや土台のクラスにはしない
struct VFXLayerParam
{
	TS_CLASS(VFXLayerParam)

	TS_PARAM(std::string, kind) // 種類の名前 VFXLayerRegistry.cppに並べた物
	TS_PARAM(std::string, material) // VFX::RegisterMaterialで付けた名前
	TS_PARAM(bool, isEnabled, true) // 出すか
	TS_PARAM_RANGE(float, startDelay, 0.0f, 30.0f, 0.0f) // Playから始まるまでの秒数
	TS_PARAM_RANGE(float, duration, 0.01f, 60.0f, 1.0f) // 続ける秒数
	TS_PARAM(Vector3, offsetPosition) // 演出から見た位置のずれ
	TS_PARAM(Vector3, offsetRotation) // 演出から見た回転のずれ 度
	TS_PARAM_RANGE(int, instanceOverride, 0, 64, 0) // この層だけの枠の数 0なら演出の同時再生数を使う
};
