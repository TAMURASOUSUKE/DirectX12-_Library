#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include "../../Component/Transform.h"
#include "../../Core/Handle/ComputePipelineHandle.h"
#include "../../Core/Handle/MaterialHandle.h"
#include "../../Math/TSMath.h"

class VFXLayer;
class VFXPlaySystem;

// 層の種類のクラスと受け渡す型

// 名前で選べるMaterial1つ分
struct VFXMaterialEntry
{
	std::string name{}; // 層から選ぶ名前
	MaterialHandle material{}; // 見た目
	ComputePipelineHandle updatePipeline{}; // 粒子を動かすPSO 粒子の層で使わないなら空
	ComputePipelineHandle resetPipeline{}; // 粒子のカウンタを戻すPSO 粒子の層で使わないなら空
};

// 枠を用意する時に渡す 種類によらない値
struct VFXLayerSetting
{
	const VFXMaterialEntry& material; // 選ばれたMaterial
	float duration{ 0.0f }; // 続ける秒数
	std::uint32_t instanceCount{ 0 }; // 用意する枠の数
};

// 毎フレーム渡す値 Transformは1つだけで どう使うかは種類が決める
struct VFXLayerFrame
{
	Transform transform{}; // 層のずれを足した後の位置と回転と拡縮
	Vector4 color{ 1.0f, 1.0f, 1.0f, 1.0f }; // 再生ごとの色
	float progress{ 0.0f }; // 進み具合 始まりが0 続ける秒数で1
	float deltaTime{ 0.0f }; // 進める秒数 ヒットストップ中は0
};

// 層の種類1つ分の名前と作り方
struct VFXLayerKind
{
	const char* name{ nullptr }; // JSONとWindowに出す名前
	std::unique_ptr<VFXLayer>(*create)(VFXPlaySystem& _playSystem) { nullptr }; // 層を1つ作る
};
