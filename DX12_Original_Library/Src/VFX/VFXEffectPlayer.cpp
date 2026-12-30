#include <algorithm>
#include "../Core/Handle/HandlePacking.h"
#include "../Debug/DebugLogs.h"
#include "VFXEffect.h"
#include "VFXEffectPlayer.h"

void VFXEffectPlayer::Setup()
{
	slots.resize(MAX_VFX_EFFECT_PLAY_COUNT); // 再生中に確保しないようにここで全部用意する
}

void VFXEffectPlayer::Shutdown()
{
	slots.clear();
}

VFXEffectPlayHandle VFXEffectPlayer::Play(VFXEffect& _effect, const Transform& _transform)
{
	if (_effect.GetLayerCount() == 0) return VFXEffectPlayHandle{};

	// 同時再生数に達していたら古い物から止める 枠はここで返るので 新しい再生が同じフレームで借りられる
	// 普段は1つ 再生中に同時再生数を減らした直後だけ2つ以上になる
	const int maxCount{ static_cast<int>(VFXEffectLayer::ResolveInstanceCount(_effect.GetParam().maxInstances, 0)) };
	for (int overCount{ CountPlaying(_effect) - maxCount + 1 }; overCount > 0; overCount--)
	{
		StopSlot(*FindOldest(_effect), true);
	}

	// 全部の演出を合わせた上限 他の演出の再生は止めない
	const int freeIndex{ FindFreeSlot() };
	if (freeIndex < 0) return VFXEffectPlayHandle{};

	// ここでは席を取るだけ 層はこのフレームの更新から始める
	VFXEffectPlaySlot& slot{ slots[freeIndex] };
	slot.data = VFXEffectPlayData{};
	slot.data.effect = &_effect;
	slot.data.transform = _transform;
	slot.data.playOrder = playCount++;
	for (int i{ 0 }; i < _effect.GetLayerCount(); i++)
	{
		slot.data.layers[i].phase = VFXLayerPlayPhase::Waiting;
	}
	return VFXEffectPlayHandle{ PassKey{}, Pack(freeIndex, static_cast<int>(slot.generation)) };
}

bool VFXEffectPlayer::SetTransform(VFXEffectPlayHandle _handle, const Transform& _transform)
{
	VFXEffectPlaySlot* slot{ Lookup(_handle) };
	if (!slot) return false;
	slot->data.transform = _transform;
	return true;
}

bool VFXEffectPlayer::SetColor(VFXEffectPlayHandle _handle, const Vector4& _color)
{
	VFXEffectPlaySlot* slot{ Lookup(_handle) };
	if (!slot) return false;
	slot->data.color = _color;
	return true;
}

bool VFXEffectPlayer::SetBrightness(VFXEffectPlayHandle _handle, float _brightness)
{
	VFXEffectPlaySlot* slot{ Lookup(_handle) };
	if (!slot) return false;
	slot->data.brightness = (std::max)(0.0f, _brightness); // 負の光は無い
	return true;
}

bool VFXEffectPlayer::SetSpeed(VFXEffectPlayHandle _handle, float _speed)
{
	VFXEffectPlaySlot* slot{ Lookup(_handle) };
	if (!slot) return false;
	slot->data.speed = (std::max)(0.0f, _speed); // 粒子は巻き戻せない
	return true;
}

bool VFXEffectPlayer::Stop(VFXEffectPlayHandle _handle, bool _immediate)
{
	VFXEffectPlaySlot* slot{ Lookup(_handle) };
	if (!slot) return false;
	StopSlot(*slot, _immediate);
	return true;
}

void VFXEffectPlayer::Cancel(const VFXEffect& _effect)
{
	for (VFXEffectPlaySlot& slot : slots)
	{
		if (slot.data.effect == &_effect) StopSlot(slot, true);
	}
}

bool VFXEffectPlayer::IsPlaying(VFXEffectPlayHandle _handle)
{
	return Lookup(_handle) != nullptr;
}

void VFXEffectPlayer::Update(float _deltaTime)
{
	for (VFXEffectPlaySlot& slot : slots)
	{
		if (!slot.data.effect) continue;
		float deltaTime{ _deltaTime * slot.data.speed };
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
		if (slot.data.isFrameTimeFixed) deltaTime = slot.data.frameTime;
#endif
		if (!UpdatePlay(slot.data, deltaTime)) Release(slot);
	}
}

#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
bool VFXEffectPlayer::SetFrameTime(VFXEffectPlayHandle _handle, float _seconds)
{
	VFXEffectPlaySlot* slot{ Lookup(_handle) };
	if (!slot) return false;
	slot->data.isFrameTimeFixed = true;
	slot->data.frameTime = (std::max)(0.0f, _seconds); // 粒子は巻き戻せない
	return true;
}

bool VFXEffectPlayer::HasRoom(VFXEffect& _effect) const
{
	return CountPlaying(_effect) < static_cast<int>(VFXEffectLayer::ResolveInstanceCount(_effect.GetParam().maxInstances, 0)) && FindFreeSlot() >= 0;
}
#endif

Transform VFXEffectPlayer::ComposeTransform(const Transform& _effect, const Vector3& _offsetPosition, const Quaternion& _offsetRotation)
{
	const Vector3 scale{ _effect.GetScale() };
	const Vector3 offset{ _offsetPosition.x * scale.x, _offsetPosition.y * scale.y, _offsetPosition.z * scale.z };

	Transform transform{};
	transform.SetPosition(_effect.GetPosition() + _effect.GetRotation().RotateVector(offset));
	transform.SetRotation(_effect.GetRotation() * _offsetRotation); // 層の回転を先に掛ける
	transform.SetScale(scale);
	return transform;
}

VFXEffectPlaySlot* VFXEffectPlayer::Lookup(VFXEffectPlayHandle _handle)
{
	// 終わった演出のハンドルをゲームが持ち続けるのは普通の使い方なのでログは出さない
	if (!_handle.IsValid()) return nullptr;
	const int packed{ _handle.GetRaw(PassKey{}) };
	const int index{ UnpackIndex(packed) };
	if (index >= static_cast<int>(slots.size()) || UnpackGen(packed) != static_cast<int>(slots[index].generation) || !slots[index].data.effect) return nullptr;
	return &slots[index];
}

int VFXEffectPlayer::CountPlaying(const VFXEffect& _effect) const
{
	int count{ 0 };
	for (const VFXEffectPlaySlot& slot : slots)
	{
		if (slot.data.effect == &_effect) count++;
	}
	return count;
}

VFXEffectPlaySlot* VFXEffectPlayer::FindOldest(const VFXEffect& _effect)
{
	VFXEffectPlaySlot* oldest{ nullptr };
	for (VFXEffectPlaySlot& slot : slots)
	{
		if (slot.data.effect != &_effect) continue;
		if (!oldest || slot.data.playOrder < oldest->data.playOrder) oldest = &slot;
	}
	return oldest;
}

int VFXEffectPlayer::FindFreeSlot() const
{
	for (std::size_t i{ 0 }; i < slots.size(); i++)
	{
		if (!slots[i].data.effect) return static_cast<int>(i);
	}
	return -1;
}

void VFXEffectPlayer::Release(VFXEffectPlaySlot& _slot)
{
	_slot.data.effect = nullptr;
	_slot.generation = NextGeneration(_slot.generation);
}

void VFXEffectPlayer::StopSlot(VFXEffectPlaySlot& _slot, bool _immediate)
{
	VFXEffect& effect{ *_slot.data.effect };
	bool isAlive{ false };
	for (int i{ 0 }; i < effect.GetLayerCount(); i++)
	{
		VFXEffectLayer& layer{ effect.GetLayer(i) };
		VFXLayerPlayData& layerPlay{ _slot.data.layers[i] };

		// 遅れを待っている層は出さずに終わる 枠を返された層はもう番号が使えない
		const bool isUsable{ layerPlay.phase == VFXLayerPlayPhase::Playing && layerPlay.buildCount == layer.GetBuildCount() && layer.IsBuilt() };
		if (isUsable && layer.GetBody()->Stop(layerPlay.number, _immediate)) isAlive = true;
		else layerPlay.phase = VFXLayerPlayPhase::Finished;
	}
	if (!isAlive) Release(_slot);
}

bool VFXEffectPlayer::UpdatePlay(VFXEffectPlayData& _play, float _deltaTime)
{
	_play.elapsed += _deltaTime;

	bool isAlive{ false };
	for (int i{ 0 }; i < _play.effect->GetLayerCount(); i++)
	{
		UpdateLayer(_play, _play.layers[i], _play.effect->GetLayer(i), _deltaTime);
		if (_play.layers[i].phase != VFXLayerPlayPhase::Finished) isAlive = true;
	}
	return isAlive;
}

void VFXEffectPlayer::UpdateLayer(const VFXEffectPlayData& _play, VFXLayerPlayData& _layerPlay, VFXEffectLayer& _layer, float _deltaTime)
{
	if (_layerPlay.phase == VFXLayerPlayPhase::Finished) return;

	VFXLayerFrame frame{};
	frame.deltaTime = _deltaTime;
	if (_layerPlay.phase == VFXLayerPlayPhase::Waiting && !StartLayer(_play, _layerPlay, _layer, frame.deltaTime)) return;

	// 枠を作り直された層はもう番号が使えない
	if (_layerPlay.buildCount != _layer.GetBuildCount() || !_layer.IsBuilt())
	{
		_layerPlay.phase = VFXLayerPlayPhase::Finished;
		return;
	}
	// 再生中に切られた
	const VFXLayerParam& param{ _layer.GetParam() };
	if (!param.isEnabled)
	{
		_layer.GetBody()->Stop(_layerPlay.number, true);
		_layerPlay.phase = VFXLayerPlayPhase::Finished;
		return;
	}

	_layerPlay.elapsed += frame.deltaTime;
	frame.transform = ComposeTransform(_play.transform, param.offsetPosition, _layer.GetOffsetRotation());
	frame.color = Vector4{ _play.color.x * _play.brightness, _play.color.y * _play.brightness, _play.color.z * _play.brightness, _play.color.w }; // 強さはrgbだけに掛けて不透明度は変えない
	frame.progress = (std::min)(_layerPlay.elapsed / VFXEffectLayer::ResolveDuration(param.duration), 1.0f);
	if (!_layer.GetBody()->Update(_layerPlay.number, frame)) _layerPlay.phase = VFXLayerPlayPhase::Finished;
}

bool VFXEffectPlayer::StartLayer(const VFXEffectPlayData& _play, VFXLayerPlayData& _layerPlay, VFXEffectLayer& _layer, float& _outDeltaTime)
{
	const VFXLayerParam& param{ _layer.GetParam() };
	if (_play.elapsed < param.startDelay) return false;

	_layerPlay.phase = VFXLayerPlayPhase::Finished; // 出せなければこのまま終わる
	if (!param.isEnabled || !_layer.IsBuilt()) return false;

	_layerPlay.number = _layer.GetBody()->Play(ComposeTransform(_play.transform, param.offsetPosition, _layer.GetOffsetRotation()));
	if (_layerPlay.number < 0)
	{
		_layer.CountDropped(); // 枠が足りない層だけ抜いて 他の層はそのまま出す
		return false;
	}
	_layerPlay.phase = VFXLayerPlayPhase::Playing;
	_layerPlay.buildCount = _layer.GetBuildCount();
	_layerPlay.elapsed = 0.0f;
	_outDeltaTime = (std::min)(_outDeltaTime, _play.elapsed - param.startDelay); // 始まる時刻を過ぎた分だけ進める フレームの長さで始まりがずれない
	return true;
}
