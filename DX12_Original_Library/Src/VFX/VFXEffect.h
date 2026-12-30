#pragma once
#include <memory>
#include <string>
#include <vector>
#include "VFXEffectLayer.h"
#include "VFXEffectParam.h"

class ParamSystem;
class VFXMaterialTable;
class VFXPlaySystem;

// 演出1つ分 層の並びを持つ 再生の進行はVFXEffectPlayerが持つ
class VFXEffect
{
public:
	// 名前と 所有しない依存先を受け取る
	VFXEffect(const std::string& _name, ParamSystem& _paramSystem, VFXPlaySystem& _playSystem);
	~VFXEffect() = default;

	// Paramへアドレスを渡すのでコピー代入禁止
	VFXEffect(const VFXEffect& _other) = delete;
	VFXEffect& operator=(const VFXEffect& _other) = delete;

	// Paramへ登録してファイルの値と層を読み込む
	void Load();
	// 層の無い新しい演出として始める
	void Create();
	// 枠とParamの登録を全部返す
	void Release();
	// 演出の値と全部の層の値を保存する 読めなかったファイルがある時は上書きせずfalse
	bool Save();
	// 別の演出の値と層を全部写す 今の層は消える
	void CopyFrom(VFXEffect& _other);

	// 層を末尾へ足して番号を返す 足せなければ0
	int AddLayer(const std::string& _kind);
	// 層を消す ファイルは残る
	bool RemoveLayer(int _layerID);
	// 層を値ごと増やしてすぐ後ろへ置き 番号を返す 増やせなければ0
	int DuplicateLayer(int _layerID);
	// 層を_targetIDの層がある場所へ動かす
	bool MoveLayer(int _layerID, int _targetID);

	// ファイルの読み直しなどで層の並びが変わったか
	bool IsStructureChanged() const;
	// 層の並びを値に合わせる 先に再生中の物を止めておく
	void SyncStructure();
	// 全部の層の値を枠へ届ける _isImmediateなら作り直しを待たない
	void SyncLayers(const VFXMaterialTable& _materials, float _deltaTime, bool _isImmediate);

	// 演出の名前を返す
	const std::string& GetName() const { return name; }
	// 演出そのものの値を返す
	VFXEffectParam& GetParam() { return param; }
	// 層の数を返す
	int GetLayerCount() const { return static_cast<int>(layers.size()); }
	// 並びの番号の層を返す
	VFXEffectLayer& GetLayer(int _index) { return *layers[_index]; }
	// 層の番号から並びの番号を返す 無ければ-1
	int FindLayer(int _layerID) const;
	// 保存していない変更があるか
	bool IsModified() const { return isModified; }
	// 保存していない変更がある事を覚える
	void SetModified() { isModified = true; }

private:
	// 新しい番号の層を_indexの場所へ作る 作れなければnullptr
	VFXEffectLayer* InsertLayer(int _index, const std::string& _kind);
	// 今の層の番号を値へ書き戻す
	void WriteLayerIDs();
	// 使えない番号と重なった番号と上限を超えた分を並びから外す
	static void NormalizeLayerIDs(std::vector<int>& _layerIDs);

private:
	// 所有しない依存先
	ParamSystem& paramSystem; // 値の登録と保存
	VFXPlaySystem& playSystem; // 再生枠の管理

	std::string name{}; // 演出の名前 フォルダの名前になる
	std::string directory{}; // Paramへ登録する名前の前に付けるフォルダ
	VFXEffectParam param{}; // 演出そのものの値
	std::vector<std::unique_ptr<VFXEffectLayer>> layers{}; // 層 並んでいる順
	bool isModified{ false }; // 保存していない変更があるか
};
