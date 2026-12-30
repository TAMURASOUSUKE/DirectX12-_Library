#pragma once
#include "../../Graphics/GraphicsType.h"
#include "../../Param/ParamMacro.h"

// 粒子の層が持つ値 最初の値はGraphicsType.hのParticleUpdateParameterに書いた物を使う
struct VFXParticleLayerParam
{
	TS_CLASS(VFXParticleLayerParam)

	TS_PARAM_RANGE(int, particleCount, 1, 65536, 1024) // 枠1つあたりの粒子の数 変えると枠を作り直す
	TS_PARAM_RANGE(int, emitPerFrame, 0, 4096, 16) // 1フレームに出す数
	TS_PARAM_RANGE(float, lifeMin, 0.01f, 30.0f, ParticleUpdateParameter{}.lifeMin) // 寿命の最短
	TS_PARAM_RANGE(float, lifeMax, 0.01f, 30.0f, ParticleUpdateParameter{}.lifeMax) // 寿命の最長
	TS_PARAM_RANGE(float, speedMin, 0.0f, 200.0f, ParticleUpdateParameter{}.speedMin) // 初速の下限
	TS_PARAM_RANGE(float, speedMax, 0.0f, 200.0f, ParticleUpdateParameter{}.speedMax) // 初速の上限
	TS_PARAM_RANGE(float, size, 0.0f, 50.0f, ParticleUpdateParameter{}.size) // 大きさ
	TS_PARAM_RANGE(float, sizeSpread, 0.0f, 1.0f, ParticleUpdateParameter{}.sizeSpread) // 大きさのばらつき
	TS_PARAM(Vector3, gravity, 0.0f, -9.8f, 0.0f) // 重力 上向きにすると煙の浮力になる
	TS_PARAM_RANGE(float, drag, 0.0f, 10.0f, ParticleUpdateParameter{}.drag) // 空気抵抗
	TS_PARAM_RANGE(float, swirl, 0.0f, 50.0f, ParticleUpdateParameter{}.swirl) // 渦の強さ
	TS_PARAM(Vector3, coneDirection, 0.0f, 1.0f, 0.0f) // 噴き出す向き 層の回転が掛かる
	TS_PARAM_RANGE(float, coneBias, 0.0f, 20.0f, ParticleUpdateParameter{}.coneBias) // 向きへ寄せる強さ 0なら全方向
	TS_PARAM_RANGE(float, spawnRadius, 0.0f, 50.0f, ParticleUpdateParameter{}.spawnRadius) // 発生する範囲の半径
	TS_PARAM(float, groundY, ParticleUpdateParameter{}.groundY) // 跳ね返る高さ
	TS_PARAM_RANGE(float, bounce, 0.0f, 1.0f, ParticleUpdateParameter{}.bounce) // 跳ね返りで残る速さ
	TS_PARAM_COLOR(color, 1.0f, 0.6f, 0.2f, 1.0f) // 色
	TS_PARAM_RANGE(float, brightness, 0.0f, 50.0f, 1.0f) // 色に掛ける強さ 1を超えるとBloomでにじむ
};
