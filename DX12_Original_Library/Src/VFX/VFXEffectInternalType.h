#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include "../Component/Transform.h"
#include "../Core/Handle/MaterialHandle.h"
#include "../Math/TSMath.h"
#include "VFXEffectInternalConstant.h"

class VFXEffect;

// 演出の機能の内部で使う型

// 層が出ない理由
enum class VFXLayerProblem
{
	None, // 出る
	UnknownKind, // 種類の名前が表に無い
	UnknownMaterial, // Materialの名前が登録されていない
	RegisterFailed, // 枠を用意できなかった 上限か 種類に要る物が足りない
};

// 再生中の層の段階
enum class VFXLayerPlayPhase
{
	Waiting, // 始まりの遅れを待っている
	Playing, // 出ている
	Finished, // 終わったか 出さなかった
};

// 枠の作り直しが要るかを決める値 1つでも違えば今の枠は使えない
struct VFXLayerBuildKey
{
	MaterialHandle material{}; // 枠ごとに複製する元 未登録の名前なら無効
	std::uint32_t instanceCount{ 0 }; // 枠の数
	std::uint32_t bufferElementCount{ 0 }; // 粒子や帯の点の数

	bool operator==(const VFXLayerBuildKey& _other) const
	{
		return material == _other.material && instanceCount == _other.instanceCount && bufferElementCount == _other.bufferElementCount;
	}
	bool operator!=(const VFXLayerBuildKey& _other) const { return !(*this == _other); }
};

// 演出を管理するスロット
struct VFXEffectSlot
{
	std::unique_ptr<VFXEffect> effect{}; // 演出の実体 空きならnullptr
	std::uint32_t generation{ 0 }; // 古いハンドルを見分ける世代
};

// 再生中の層1つ分
struct VFXLayerPlayData
{
	VFXLayerPlayPhase phase{ VFXLayerPlayPhase::Finished }; // 今の段階
	int number{ -1 }; // 種類のクラスから受け取った番号
	std::uint32_t buildCount{ 0 }; // 始めた時の層のbuildCount
	float elapsed{ 0.0f }; // 層が始まってからの秒数
};

// 再生中の演出1回分 再生中に確保しないように層の数の上限まで先に持つ
struct VFXEffectPlayData
{
	VFXEffect* effect{ nullptr }; // どの演出か 非所有 空きならnullptr
	Transform transform{}; // 演出の位置と回転と拡縮
	Vector4 color{ 1.0f, 1.0f, 1.0f, 1.0f }; // 再生ごとの色 層の色に掛ける
	float brightness{ 1.0f }; // 再生ごとの強さ 色のrgbに掛ける
	float speed{ 1.0f }; // 進む速さ 0なら止まる
	float elapsed{ 0.0f }; // Playからの秒数
	std::uint64_t playOrder{ 0 }; // 何回目のPlayか 小さいほど古い 席の番号は使い回すので古さには使えない
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	bool isFrameTimeFixed{ false }; // 進む秒数をSetFrameTimeで決めるか 見本の再生だけが使う
	float frameTime{ 0.0f }; // 次の更新で進む秒数 isFrameTimeFixedの時だけ使う
#endif
	std::array<VFXLayerPlayData, MAX_VFX_LAYER_COUNT> layers{}; // 演出の層と同じ並び
};

// 再生中の演出を管理するスロット
struct VFXEffectPlaySlot
{
	VFXEffectPlayData data{}; // 再生の状態
	std::uint32_t generation{ 0 }; // 古いハンドルを見分ける世代
};
