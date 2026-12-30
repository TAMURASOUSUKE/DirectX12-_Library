#include <algorithm>
#include "../Debug/DebugLogs.h"
#include "../Graphics/VFXPlaySystem.h"
#include "../Param/ParamSystem.h"
#include "Layer/VFXLayerRegistry.h"
#include "VFXMaterialTable.h"
#include "VFXEffectLayer.h"

VFXEffectLayer::VFXEffectLayer(int _id, const std::string& _directory, ParamSystem& _paramSystem, VFXPlaySystem& _playSystem) : paramSystem{ _paramSystem }, playSystem{ _playSystem }, id{ _id }, directory{ _directory }
{}

void VFXEffectLayer::Load()
{
	paramSystem.Register(Param::Detail::Table<VFXLayerParam>(), &param, directory + std::to_string(id) + "_" + VFX_LAYER_FILE_NAME);
	if (paramSystem.GetFileState(&param) == ParamFileState::None) DEBUG_LOG_WARNING("{} の層 {} のファイルがありません 最初の値で続けます\n", directory, id);
	ChangeBody();
}

void VFXEffectLayer::Create(const std::string& _kind)
{
	// 前に消した層のファイルが残っていると登録した時に古い値が入るので 最初の値へ戻す
	paramSystem.Register(Param::Detail::Table<VFXLayerParam>(), &param, directory + std::to_string(id) + "_" + VFX_LAYER_FILE_NAME);
	paramSystem.ResetToInitial(&param);
	param.kind = _kind;
	ChangeBody();
	if (body) paramSystem.ResetToInitial(body->GetParam());
}

void VFXEffectLayer::Release()
{
	ReleaseBody();
	paramSystem.Unregister(&param);
}

bool VFXEffectLayer::Save()
{
	if (!paramSystem.Save(&param)) return false;
	return !body || paramSystem.Save(body->GetParam());
}

void VFXEffectLayer::CopyFrom(VFXEffectLayer& _other)
{
	CopyValues(Param::Detail::Table<VFXLayerParam>(), &param, &_other.param);
	if (body && _other.body) CopyValues(_other.body->GetParamTable(), body->GetParam(), _other.body->GetParam());
}

void VFXEffectLayer::Sync(int _effectMax, const VFXMaterialTable& _materials, float _deltaTime, bool _isImmediate)
{
	// 種類の名前が選び直されたか書き換えられた
	if (bodyKind != param.kind) ChangeBody();
	if (!body) return;
	offsetRotation = Quaternion::FromEuler(param.offsetRotation * Math::DEG_TO_RAD);

	const VFXMaterialEntry* material{ _materials.Find(param.material) };
	VFXLayerBuildKey key{};
	if (material) key.material = material->material;
	key.instanceCount = ResolveInstanceCount(_effectMax, param.instanceOverride);
	key.bufferElementCount = body->GetBufferElementCount();

	if (key == seenKey) stableTime += _deltaTime;
	else
	{
		seenKey = key;
		stableTime = 0.0f;
	}

	// 作り直しはBufferとMaterialの確保が枠の数だけ起きるので つまみを動かしている間は前の枠のまま待つ
	const bool isChanged{ key != builtKey };
	const bool isFirst{ builtKey.instanceCount == 0 }; // まだ1回も作っていない
	const bool isReady{ _isImmediate || isFirst || stableTime >= VFX_REBUILD_WAIT };
	// 枠が足りずに作れなかった層は 他の層が枠を返した時だけ試し直す 毎フレーム試すとログが埋まる
	const bool isRetry{ problem == VFXLayerProblem::RegisterFailed && playSystem.GetUsedSlotCount() < failedSlotCount };

	if ((isChanged && isReady) || isRetry || (_isImmediate && !isBuilt)) BuildSlots(key, _materials);
	else if (isBuilt && !isChanged) body->Apply(VFXLayerSetting{ *material, ResolveDuration(param.duration), key.instanceCount });
}

bool VFXEffectLayer::IsBroken()
{
	if (paramSystem.GetFileState(&param) == ParamFileState::Broken) return true;
	return body && paramSystem.GetFileState(body->GetParam()) == ParamFileState::Broken;
}

std::uint32_t VFXEffectLayer::ResolveInstanceCount(int _effectMax, int _layerOverride)
{
	return static_cast<std::uint32_t>((std::max)(1, _layerOverride > 0 ? _layerOverride : _effectMax));
}

float VFXEffectLayer::ResolveDuration(float _duration)
{
	return (std::max)(_duration, MIN_VFX_LAYER_DURATION);
}

void VFXEffectLayer::ChangeBody()
{
	ReleaseBody();
	bodyKind = param.kind;
	body = VFXLayerRegistry::Create(bodyKind, playSystem);
	if (!body)
	{
		problem = VFXLayerProblem::UnknownKind;
		DEBUG_LOG_ERROR("{} の層 {} の種類 {} はありません この層だけ出さずに続けます\n", directory, id, bodyKind);
		return;
	}
	problem = VFXLayerProblem::None;
	paramSystem.Register(body->GetParamTable(), body->GetParam(), directory + std::to_string(id) + "_" + bodyKind);
}

void VFXEffectLayer::ReleaseBody()
{
	if (!body) return;
	ReleaseSlots();
	paramSystem.Unregister(body->GetParam());
	body.reset();
	builtKey = VFXLayerBuildKey{};
	seenKey = VFXLayerBuildKey{};
}

void VFXEffectLayer::BuildSlots(const VFXLayerBuildKey& _key, const VFXMaterialTable& _materials)
{
	ReleaseSlots();
	builtKey = _key;
	problem = VFXLayerProblem::None;

	const VFXMaterialEntry* material{ _materials.Find(param.material) };
	if (!material)
	{
		problem = VFXLayerProblem::UnknownMaterial;
		DEBUG_LOG_WARNING("{} の層 {} のMaterial {} は登録されていません この層だけ出さずに続けます\n", directory, id, param.material);
		return;
	}

	isBuilt = body->Register(VFXLayerSetting{ *material, ResolveDuration(param.duration), _key.instanceCount });
	if (isBuilt) return;
	problem = VFXLayerProblem::RegisterFailed;
	failedSlotCount = playSystem.GetUsedSlotCount();
	DEBUG_LOG_ERROR("{} の層 {} の枠を用意できませんでした この層だけ出さずに続けます\n", directory, id);
}

void VFXEffectLayer::ReleaseSlots()
{
	if (!isBuilt) return;
	body->Unregister();
	isBuilt = false;
	buildCount++; // 再生中の物が持っている番号を無効にする
}

void VFXEffectLayer::CopyValues(const ParamClassTable& _table, void* _to, const void* _from)
{
	for (const ParamEntry& entry : _table.entries)
	{
		if (entry.copy) entry.copy(_to, _from);
	}
}
