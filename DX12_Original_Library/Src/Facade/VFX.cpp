#include "../VFX/Editor/VFXEditor.h"
#include "../VFX/VFXEffectSystem.h"
#include "VFXInternal.h"
#include "VFX.h"

namespace
{
	VFXEffectSystem vfxEffectSystem{}; // 演出の台帳と再生の進行を持ったクラス
	VFXEditor vfxEditor{}; // 演出を編集する画面を持ったクラス
}

bool VFXInternal::Initialize(VFXPlaySystem& _playSystem, ParamSystem& _paramSystem)
{
	vfxEditor.Setup(vfxEffectSystem, _paramSystem);
	return vfxEffectSystem.Setup(_playSystem, _paramSystem);
}

void VFXInternal::EndFrame(float _deltaTime, float _unscaledDeltaTime)
{
	vfxEditor.Update(_unscaledDeltaTime); // 画面で押された操作を先に行う
	vfxEffectSystem.Update(_deltaTime, _unscaledDeltaTime);
}

void VFXInternal::Finish()
{
	vfxEffectSystem.Shutdown();
}

VFXEditor& VFXInternal::GetEditor()
{
	return vfxEditor;
}

#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
Vector4 VFXInternal::GetPreviewBackground()
{
	return vfxEditor.GetBackground();
}
#endif

bool VFX::RegisterMaterial(const std::string& _name, MaterialHandle _material)
{
	return vfxEffectSystem.RegisterMaterial(VFXMaterialEntry{ _name, _material });
}

bool VFX::RegisterMaterial(const std::string& _name, MaterialHandle _material, ComputePipelineHandle _updatePipeline, ComputePipelineHandle _resetPipeline)
{
	return vfxEffectSystem.RegisterMaterial(VFXMaterialEntry{ _name, _material, _updatePipeline, _resetPipeline });
}

int VFX::LoadAll()
{
	return vfxEffectSystem.LoadAll();
}

VFXEffectHandle VFX::Load(const std::string& _name)
{
	return vfxEffectSystem.Load(_name);
}

void VFX::Unload(VFXEffectHandle _effect)
{
	vfxEffectSystem.Unload(_effect);
}

void VFX::UnloadAll()
{
	vfxEffectSystem.UnloadAll();
}

VFXEffectPlayHandle VFX::Play(VFXEffectHandle _effect, const Transform& _transform)
{
	return vfxEffectSystem.Play(_effect, _transform);
}

bool VFX::SetTransform(VFXEffectPlayHandle _play, const Transform& _transform)
{
	return vfxEffectSystem.GetPlayer().SetTransform(_play, _transform);
}

bool VFX::SetColor(VFXEffectPlayHandle _play, const Vector4& _color)
{
	return vfxEffectSystem.GetPlayer().SetColor(_play, _color);
}

bool VFX::SetBrightness(VFXEffectPlayHandle _play, float _brightness)
{
	return vfxEffectSystem.GetPlayer().SetBrightness(_play, _brightness);
}

bool VFX::SetSpeed(VFXEffectPlayHandle _play, float _speed)
{
	return vfxEffectSystem.GetPlayer().SetSpeed(_play, _speed);
}

bool VFX::Stop(VFXEffectPlayHandle _play, bool _immediate)
{
	return vfxEffectSystem.GetPlayer().Stop(_play, _immediate);
}

bool VFX::IsPlaying(VFXEffectPlayHandle _play)
{
	return vfxEffectSystem.GetPlayer().IsPlaying(_play);
}
