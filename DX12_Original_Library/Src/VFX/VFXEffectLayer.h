#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include "../Math/TSMath.h"
#include "Layer/VFXLayer.h"
#include "VFXEffectInternalType.h"
#include "VFXEffectParam.h"

class ParamSystem;
class VFXMaterialTable;
class VFXPlaySystem;

// 演出の中の層1つ分 値と種類のクラスと枠を持つ
class VFXEffectLayer
{
public:
	// _directoryはParamへ登録する名前の前に付ける演出のフォルダ
	VFXEffectLayer(int _id, const std::string& _directory, ParamSystem& _paramSystem, VFXPlaySystem& _playSystem);
	~VFXEffectLayer() = default;

	// Paramへアドレスを渡すのでコピー代入禁止
	VFXEffectLayer(const VFXEffectLayer& _other) = delete;
	VFXEffectLayer& operator=(const VFXEffectLayer& _other) = delete;

	// Paramへ登録してファイルの値を読み込む
	void Load();
	// 新しい層として始める 値はコードに書いた最初の値
	void Create(const std::string& _kind);
	// 枠とParamの登録を全部返す
	void Release();
	// 値を保存する
	bool Save();
	// 別の層の値を写す
	void CopyFrom(VFXEffectLayer& _other);
	// 値を枠へ届ける 作り直しが要る値は動きが止まってから作り直す _isImmediateなら待たない
	void Sync(int _effectMax, const VFXMaterialTable& _materials, float _deltaTime, bool _isImmediate);

	// 読めなかったファイルがあるか
	bool IsBroken();
	// 枠があるか
	bool IsBuilt() const { return isBuilt; }
	// 枠が足りずに出せなかった事を数える
	void CountDropped() { droppedCount++; }

	// 演出の中の番号を返す
	int GetID() const { return id; }
	// どの種類も持つ値を返す
	VFXLayerParam& GetParam() { return param; }
	// 種類のクラスを返す 知らない種類ならnullptr
	VFXLayer* GetBody() { return body.get(); }
	// 出ない理由を返す
	VFXLayerProblem GetProblem() const { return problem; }
	// 演出から見た回転のずれを返す
	const Quaternion& GetOffsetRotation() const { return offsetRotation; }
	// 枠を返した回数を返す
	std::uint32_t GetBuildCount() const { return buildCount; }
	// 枠が足りずに出せなかった回数を返す
	std::uint32_t GetDroppedCount() const { return droppedCount; }

	// 層が実際に使う枠の数を返す 上書きが無ければ演出の数
	static std::uint32_t ResolveInstanceCount(int _effectMax, int _layerOverride);
	// 層を続ける秒数を返す Paramは範囲の外の値もファイルからそのまま入れるので使う時に止める
	static float ResolveDuration(float _duration);

private:
	// 種類の名前に合わせて種類のクラスを作り直す
	void ChangeBody();
	// 枠と登録を返して種類のクラスを消す
	void ReleaseBody();
	// 枠を用意する
	void BuildSlots(const VFXLayerBuildKey& _key, const VFXMaterialTable& _materials);
	// 枠だけを返す
	void ReleaseSlots();
	// 同じ種類の値を写す
	static void CopyValues(const ParamClassTable& _table, void* _to, const void* _from);

private:
	// 所有しない依存先
	ParamSystem& paramSystem; // 値の登録と保存
	VFXPlaySystem& playSystem; // 再生枠の管理

	int id{ 0 }; // 演出の中の番号 並べ替えても変わらない
	std::string directory{}; // Paramへ登録する名前の前に付けるフォルダ
	VFXLayerParam param{}; // どの種類も持つ値
	std::unique_ptr<VFXLayer> body{}; // 種類のクラス 知らない種類ならnullptr
	std::string bodyKind{}; // bodyを作ろうとした時の種類の名前
	Quaternion offsetRotation{ Quaternion::Identity }; // 度の値から作った回転のずれ 再生中に毎回作らないために持つ

	VFXLayerBuildKey builtKey{}; // 最後に枠を作ろうとした時の値
	VFXLayerBuildKey seenKey{}; // 前に見た時の値 動かしている途中かを知るために持つ
	float stableTime{ 0.0f }; // seenKeyが変わらずに過ぎた秒数
	std::size_t failedSlotCount{ 0 }; // 枠を用意できなかった時に全体で使っていた枠の数

	std::uint32_t buildCount{ 0 }; // 枠を返すたびに進む 再生中の物が古い番号を使わないために見る
	std::uint32_t droppedCount{ 0 }; // 枠が足りずに出せなかった回数
	VFXLayerProblem problem{ VFXLayerProblem::None }; // 出ない理由
	bool isBuilt{ false }; // 枠があるか
};
