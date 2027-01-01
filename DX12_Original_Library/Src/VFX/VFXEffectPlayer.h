#pragma once
#include <cstdint>
#include <vector>
#include "../Component/Transform.h"
#include "../Core/Handle/VFXEffectPlayHandle.h"
#include "VFXEffectInternalType.h"

class VFXEffect;
class VFXEffectLayer;

// 再生中の演出の進行を持つ 演出の実体は持たない
class VFXEffectPlayer
{
public:
	VFXEffectPlayer() = default;
	~VFXEffectPlayer() = default;

	// コピー代入禁止
	VFXEffectPlayer(const VFXEffectPlayer& _other) = delete;
	VFXEffectPlayer& operator=(const VFXEffectPlayer& _other) = delete;

	// 再生の席を上限まで用意する
	void Setup();
	// 再生の席を破棄する
	void Shutdown();

	// 演出を再生する 同時再生数に達していたら この演出の一番古い再生をその場で止めて出す 全部の演出を合わせた上限なら無効ハンドル
	VFXEffectPlayHandle Play(VFXEffect& _effect, const Transform& _transform);
	// 再生中の演出を動かす
	bool SetTransform(VFXEffectPlayHandle _handle, const Transform& _transform);
	// 再生中の演出の色を変える 層の色に掛かる
	bool SetColor(VFXEffectPlayHandle _handle, const Vector4& _color);
	// 再生中の演出の強さを変える 不透明度には掛からない
	bool SetBrightness(VFXEffectPlayHandle _handle, float _brightness);
	// 再生中の演出の進む速さを変える
	bool SetSpeed(VFXEffectPlayHandle _handle, float _speed);
	// 止める まだ始まっていない層は出さない
	bool Stop(VFXEffectPlayHandle _handle, bool _immediate);
	// 演出の再生中の物を全部その場で終わらせる 演出を破棄する前と層の並びを変える前に呼ぶ
	void Cancel(const VFXEffect& _effect);
	// 再生中か 余韻が残っている間もtrue
	bool IsPlaying(VFXEffectPlayHandle _handle);
	// 再生中の演出を全部進める
	void Update(float _deltaTime);

#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	// この再生だけ 次の更新で進む秒数を直接決める 一度呼ぶと速さとUpdateの秒数は使わなくなる 見本を遅くする時と止めてコマ送りする時に使う
	bool SetFrameTime(VFXEffectPlayHandle _handle, float _seconds);
	// 今の再生を止めずにもう1つ出せるか
	bool HasRoom(VFXEffect& _effect) const;
#endif

	// 演出の位置へ層のずれを足す
	static Transform ComposeTransform(const Transform& _effect, const Vector3& _offsetPosition, const Quaternion& _offsetRotation);

private:
	// ハンドルから再生の席を引く 無効と古いハンドルならnullptr
	VFXEffectPlaySlot* Lookup(VFXEffectPlayHandle _handle);
	// この演出の再生中の数を数える 余韻が残っている物も入る
	int CountPlaying(const VFXEffect& _effect) const;
	// この演出の再生中の物から 一番先にPlayした席を返す 無ければnullptr
	VFXEffectPlaySlot* FindOldest(const VFXEffect& _effect);
	// 空いている席の番号を返す 無ければ-1
	int FindFreeSlot() const;
	// 再生の席を空けて世代を進める
	void Release(VFXEffectPlaySlot& _slot);
	// 再生1回分を止める 余韻が残らなければ席を空ける
	void StopSlot(VFXEffectPlaySlot& _slot, bool _immediate);
	// 再生1回分を進める 全部の層が終わったらfalse
	bool UpdatePlay(VFXEffectPlayData& _play, float _deltaTime);
	// 再生1回分の層1つを進める
	void UpdateLayer(const VFXEffectPlayData& _play, VFXLayerPlayData& _layerPlay, VFXEffectLayer& _layer, float _deltaTime);
	// 遅れを待っている層を始める _outDeltaTimeは始まる時刻を過ぎた分の秒数 出せなければfalse
	bool StartLayer(const VFXEffectPlayData& _play, VFXLayerPlayData& _layerPlay, VFXEffectLayer& _layer, float& _outDeltaTime);

private:
	std::vector<VFXEffectPlaySlot> slots{}; // 再生の席 Setupで上限まで確保する
	std::uint64_t playCount{ 0 }; // 今までのPlayの回数 古さを比べる番号に使う
};
