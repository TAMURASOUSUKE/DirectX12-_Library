#include "../Core/Handle/HandlePacking.h"
#include "../Debug/DebugLogs.h"
#include "../Graphics/VFXPlaySystem.h"
#include "VFXEffectDirectory.h"
#include "VFXEffectSystem.h"

bool VFXEffectSystem::Setup(VFXPlaySystem& _playSystem, ParamSystem& _paramSystem)
{
	if (playSystem)
	{
		DEBUG_LOG_WARNING("VFXEffectSystemはすでに初期化されています\n");
		return false;
	}
	playSystem = &_playSystem;
	paramSystem = &_paramSystem;
	player.Setup();
	return true;
}

void VFXEffectSystem::Shutdown()
{
	UnloadAll();
	player.Shutdown();
	playSystem = nullptr;
	paramSystem = nullptr;
}

bool VFXEffectSystem::RegisterMaterial(const VFXMaterialEntry& _entry)
{
	return materials.Register(_entry);
}

int VFXEffectSystem::LoadAll()
{
	for (const std::string& name : VFXEffectDirectory::GetNames())
	{
		Load(name);
	}
	return static_cast<int>(GetHandles().size());
}

VFXEffectHandle VFXEffectSystem::Load(const std::string& _name)
{
	if (!playSystem) return VFXEffectHandle{};

	const int found{ FindEffect(_name) };
	if (found >= 0) return MakeHandle(found);
	if (!VFXEffectDirectory::Exists(_name))
	{
		DEBUG_LOG_ERROR("演出 {} が見つかりません\n", _name);
		return VFXEffectHandle{};
	}

	const int index{ AllocateSlot(_name) };
	slots[index].effect->Load();
	slots[index].effect->SyncLayers(materials, 0.0f, true); // 再生の時に待たせないように読み込みの中で枠まで作る
	return MakeHandle(index);
}

VFXEffectHandle VFXEffectSystem::Create(const std::string& _name)
{
	if (!playSystem || !VFXEffectDirectory::IsValidName(_name) || FindEffect(_name) >= 0 || VFXEffectDirectory::Exists(_name)) return VFXEffectHandle{};

	const int index{ AllocateSlot(_name) };
	slots[index].effect->Create();
	return MakeHandle(index);
}

bool VFXEffectSystem::Unload(VFXEffectHandle _handle)
{
	VFXEffect* effect{ Lookup(_handle) };
	if (!effect) return false;

	player.Cancel(*effect);
	effect->Release();
	VFXEffectSlot& slot{ slots[UnpackIndex(_handle.GetRaw(PassKey{}))] };
	slot.effect.reset();
	slot.generation = NextGeneration(slot.generation);
	return true;
}

bool VFXEffectSystem::Delete(VFXEffectHandle _handle)
{
	VFXEffect* effect{ Lookup(_handle) };
	if (!effect) return false;
	if (!VFXEffectDirectory::Delete(effect->GetName()))
	{
		effect->SetModified(); // 途中まで消えたかもしれないので もう1回保存できるようにする
		return false;
	}
	return Unload(_handle);
}

void VFXEffectSystem::UnloadAll()
{
	for (VFXEffectHandle handle : GetHandles())
	{
		Unload(handle);
	}
	materials.Clear();
}

VFXEffectPlayHandle VFXEffectSystem::Play(VFXEffectHandle _handle, const Transform& _transform)
{
	VFXEffect* effect{ Lookup(_handle) };
	if (!effect)
	{
		DEBUG_LOG_ERROR("無効なVFXEffectHandleです\n");
		return VFXEffectPlayHandle{};
	}
	return player.Play(*effect, _transform);
}

void VFXEffectSystem::Update(float _deltaTime, float _unscaledDeltaTime)
{
	SyncEffects(_unscaledDeltaTime);
	player.Update(_deltaTime);
}

VFXEffect* VFXEffectSystem::Lookup(VFXEffectHandle _handle)
{
	if (!_handle.IsValid()) return nullptr;
	const int packed{ _handle.GetRaw(PassKey{}) };
	const int index{ UnpackIndex(packed) };
	if (index >= static_cast<int>(slots.size()) || UnpackGen(packed) != static_cast<int>(slots[index].generation)) return nullptr;
	return slots[index].effect.get();
}

std::vector<VFXEffectHandle> VFXEffectSystem::GetHandles() const
{
	std::vector<VFXEffectHandle> handles{};
	for (int i{ 0 }; i < static_cast<int>(slots.size()); i++)
	{
		if (slots[i].effect) handles.push_back(MakeHandle(i));
	}
	return handles;
}

std::size_t VFXEffectSystem::GetUsedSlotCount() const
{
	return playSystem ? playSystem->GetUsedSlotCount() : 0;
}

int VFXEffectSystem::FindEffect(const std::string& _name) const
{
	for (int i{ 0 }; i < static_cast<int>(slots.size()); i++)
	{
		if (slots[i].effect && VFXEffectDirectory::IsSameName(slots[i].effect->GetName(), _name)) return i;
	}
	return -1;
}

int VFXEffectSystem::AllocateSlot(const std::string& _name)
{
	int index{ 0 };
	while (index < static_cast<int>(slots.size()) && slots[index].effect)
	{
		index++;
	}
	if (index == static_cast<int>(slots.size())) slots.emplace_back();
	slots[index].effect = std::make_unique<VFXEffect>(_name, *paramSystem, *playSystem);
	return index;
}

VFXEffectHandle VFXEffectSystem::MakeHandle(int _index) const
{
	return VFXEffectHandle{ PassKey{}, Pack(_index, static_cast<int>(slots[_index].generation)) };
}

void VFXEffectSystem::SyncEffects(float _unscaledDeltaTime)
{
	const bool isMaterialChanged{ syncedRevision != materials.GetRevision() };
	syncedRevision = materials.GetRevision();

#if !defined(_DEBUG) && !defined(TSLIB_ENABLE_PROFILING)
	if (!isMaterialChanged) return; // Releaseでは値がWindowからもファイルからも変わらない
#endif

	for (VFXEffectSlot& slot : slots)
	{
		if (!slot.effect) continue;
		if (slot.effect->IsStructureChanged())
		{
			player.Cancel(*slot.effect); // 再生中の物は層を並びの番号で覚えている
			slot.effect->SyncStructure();
		}
		slot.effect->SyncLayers(materials, _unscaledDeltaTime, isMaterialChanged);
	}
}
