#include <algorithm>
#include <utility>
#include "../Debug/DebugLogs.h"
#include "../Param/ParamSystem.h"
#include "VFXEffect.h"

VFXEffect::VFXEffect(const std::string& _name, ParamSystem& _paramSystem, VFXPlaySystem& _playSystem) : paramSystem{ _paramSystem }, playSystem{ _playSystem }, name{ _name }, directory{ VFX_EFFECT_DIRECTORY + _name + "/" }
{}

void VFXEffect::Load()
{
	paramSystem.Register(Param::Detail::Table<VFXEffectParam>(), &param, directory + VFX_EFFECT_FILE_NAME);
	SyncStructure();
	isModified = false;
}

void VFXEffect::Create()
{
	// 同じ名前の演出を消した後だと Paramが覚えている前の値が入るので最初の値へ戻す
	paramSystem.Register(Param::Detail::Table<VFXEffectParam>(), &param, directory + VFX_EFFECT_FILE_NAME);
	paramSystem.ResetToInitial(&param);
	isModified = true;
}

void VFXEffect::Release()
{
	for (std::unique_ptr<VFXEffectLayer>& layer : layers)
	{
		layer->Release();
	}
	layers.clear();
	paramSystem.Unregister(&param);
}

bool VFXEffect::Save()
{
	// 読めなかったファイルへ今の値を書くと 手で書いた中身が消える
	bool isBroken{ paramSystem.GetFileState(&param) == ParamFileState::Broken };
	for (std::unique_ptr<VFXEffectLayer>& layer : layers)
	{
		if (layer->IsBroken()) isBroken = true;
	}
	if (isBroken)
	{
		DEBUG_LOG_ERROR("演出 {} に読めなかったファイルがあるので保存しません 直すか消してください\n", name);
		return false;
	}

	// 層の値を先に書き 並びを最後に書く 途中で失敗しても 並びが無いファイルを指さない
	for (std::unique_ptr<VFXEffectLayer>& layer : layers)
	{
		if (!layer->Save()) return false;
	}
	if (!paramSystem.Save(&param)) return false;
	isModified = false;
	return true;
}

void VFXEffect::CopyFrom(VFXEffect& _other)
{
	while (!layers.empty())
	{
		RemoveLayer(layers.back()->GetID());
	}
	param.maxInstances = _other.param.maxInstances;
	for (std::unique_ptr<VFXEffectLayer>& source : _other.layers)
	{
		VFXEffectLayer* layer{ InsertLayer(GetLayerCount(), source->GetParam().kind) };
		if (!layer) return;
		layer->CopyFrom(*source);
	}
	isModified = true;
}

int VFXEffect::AddLayer(const std::string& _kind)
{
	const VFXEffectLayer* layer{ InsertLayer(GetLayerCount(), _kind) };
	return layer ? layer->GetID() : 0;
}

bool VFXEffect::RemoveLayer(int _layerID)
{
	const int index{ FindLayer(_layerID) };
	if (index < 0) return false;

	layers[index]->Release();
	layers.erase(layers.begin() + index);
	WriteLayerIDs();
	return true;
}

int VFXEffect::DuplicateLayer(int _layerID)
{
	const int index{ FindLayer(_layerID) };
	if (index < 0) return 0;

	VFXEffectLayer& source{ *layers[index] }; // 実体は並びの外にあるので 並びが伸びても動かない
	VFXEffectLayer* layer{ InsertLayer(index + 1, source.GetParam().kind) };
	if (!layer) return 0;
	layer->CopyFrom(source);
	return layer->GetID();
}

bool VFXEffect::MoveLayer(int _layerID, int _targetID)
{
	const int index{ FindLayer(_layerID) };
	const int target{ FindLayer(_targetID) };
	if (index < 0 || target < 0 || index == target) return false;

	std::unique_ptr<VFXEffectLayer> layer{ std::move(layers[index]) };
	layers.erase(layers.begin() + index);
	layers.insert(layers.begin() + target, std::move(layer));
	WriteLayerIDs();
	return true;
}

bool VFXEffect::IsStructureChanged() const
{
	if (param.layerIDs.size() != layers.size()) return true;
	for (std::size_t i{ 0 }; i < layers.size(); i++)
	{
		if (param.layerIDs[i] != layers[i]->GetID()) return true;
	}
	return false;
}

void VFXEffect::SyncStructure()
{
	const std::size_t writtenCount{ param.layerIDs.size() };
	NormalizeLayerIDs(param.layerIDs);
	if (param.layerIDs.size() != writtenCount) DEBUG_LOG_WARNING("演出 {} の層の番号に使えない物か重なりか上限({}個)を超えた分があるので外しました\n", name, MAX_VFX_LAYER_COUNT);

	// 残る層はそのまま使い 増えた層だけ読み込む
	std::vector<std::unique_ptr<VFXEffectLayer>> next{};
	for (int id : param.layerIDs)
	{
		param.nextLayerID = (std::max)(param.nextLayerID, id + 1); // 手で書き足した番号とぶつからないようにする
		const int index{ FindLayer(id) };
		if (index >= 0)
		{
			next.push_back(std::move(layers[index]));
			layers.erase(layers.begin() + index);
			continue;
		}
		next.push_back(std::make_unique<VFXEffectLayer>(id, directory, paramSystem, playSystem));
		next.back()->Load();
	}

	// 並びから消えた層を片付ける
	for (std::unique_ptr<VFXEffectLayer>& layer : layers)
	{
		layer->Release();
	}
	layers = std::move(next);
}

void VFXEffect::SyncLayers(const VFXMaterialTable& _materials, float _deltaTime, bool _isImmediate)
{
	for (std::unique_ptr<VFXEffectLayer>& layer : layers)
	{
		layer->Sync(param.maxInstances, _materials, _deltaTime, _isImmediate);
	}
}

int VFXEffect::FindLayer(int _layerID) const
{
	for (int i{ 0 }; i < GetLayerCount(); i++)
	{
		if (layers[i]->GetID() == _layerID) return i;
	}
	return -1;
}

VFXEffectLayer* VFXEffect::InsertLayer(int _index, const std::string& _kind)
{
	if (layers.size() >= MAX_VFX_LAYER_COUNT)
	{
		DEBUG_LOG_ERROR("演出 {} の層が上限の{}個に達しています\n", name, MAX_VFX_LAYER_COUNT);
		return nullptr;
	}
	if (paramSystem.GetFileState(&param) == ParamFileState::Broken)
	{
		// 今の番号は読めなかったファイルの中の番号と重なるかもしれない 直した時に別の層の値が入る
		DEBUG_LOG_ERROR("演出 {} のファイルを読めていないので層を足しません 直すか消してください\n", name);
		return nullptr;
	}

	std::unique_ptr<VFXEffectLayer> layer{ std::make_unique<VFXEffectLayer>(param.nextLayerID, directory, paramSystem, playSystem) };
	param.nextLayerID++;
	layer->Create(_kind);
	layers.insert(layers.begin() + _index, std::move(layer));
	WriteLayerIDs();
	return layers[_index].get();
}

void VFXEffect::WriteLayerIDs()
{
	param.layerIDs.clear();
	for (const std::unique_ptr<VFXEffectLayer>& layer : layers)
	{
		param.layerIDs.push_back(layer->GetID());
	}
	isModified = true;
}

void VFXEffect::NormalizeLayerIDs(std::vector<int>& _layerIDs)
{
	std::vector<int> accepted{};
	for (int id : _layerIDs)
	{
		if (id <= 0 || std::find(accepted.begin(), accepted.end(), id) != accepted.end()) continue;
		if (accepted.size() >= MAX_VFX_LAYER_COUNT) break;
		accepted.push_back(id);
	}
	_layerIDs = accepted;
}
