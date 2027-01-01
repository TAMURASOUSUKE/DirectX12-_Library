#pragma once
#include <string>
#include "../Component/Transform.h"
#include "../Core/Handle/ComputePipelineHandle.h"
#include "../Core/Handle/MaterialHandle.h"
#include "../Core/Handle/VFXEffectHandle.h"
#include "../Core/Handle/VFXEffectPlayHandle.h"

// 層をまとめた演出を ファイルの名前だけで再生する機能をユーザーに提供する
// 演出の中身はVFXのWindowで作って保存する 保存先はParam/VFX/演出の名前 のフォルダ
namespace VFX
{
	// 層から名前で選べるようにMaterialを登録する 演出を読み込む前に呼ぶ 同じ名前なら差し替える
	bool RegisterMaterial(const std::string& _name, MaterialHandle _material);
	// 粒子の層で使うMaterialを 粒子を動かすPipelineとカウンタを戻すPipelineと一緒に登録する
	bool RegisterMaterial(const std::string& _name, MaterialHandle _material, ComputePipelineHandle _updatePipeline, ComputePipelineHandle _resetPipeline);

	// 保存されている演出を全部読み込んで 枠まで用意する 戻り値は読み込み済みの演出の数
	int LoadAll();
	// 演出を名前で読み込む 読み込み済みなら同じハンドルを返す
	VFXEffectHandle Load(const std::string& _name);
	// 演出を破棄する 再生中の物はその場で終わる
	void Unload(VFXEffectHandle _effect);
	// 演出とMaterialの登録を全部破棄する 渡したMaterialの解放は呼んだ側が行う
	void UnloadAll();

	// 演出を再生する 進めるのも描画もライブラリが行うので 出しっぱなしでよい 同時再生数に達していたら この演出の一番古い再生をその場で止めて出し 止めた方のハンドルは無効になる
	VFXEffectPlayHandle Play(VFXEffectHandle _effect, const Transform& _transform);
	// 再生中の演出を動かす 剣や体に付ける時は毎フレーム呼ぶ
	bool SetTransform(VFXEffectPlayHandle _play, const Transform& _transform);
	// 再生中の演出の色を変える 層の色に掛かる rgbaの順で 既定は全部1
	bool SetColor(VFXEffectPlayHandle _play, const Vector4& _color);
	// 再生中の演出の光の強さを変える 層の強さに掛かる 1を超えるとBloomでにじみ 既定は1 不透明度は変わらない
	bool SetBrightness(VFXEffectPlayHandle _play, float _brightness);
	// 再生中の演出の進む速さを変える 0ならその場で止まる(ヒットストップ) Time::SetTimeScaleは別に掛かる
	bool SetSpeed(VFXEffectPlayHandle _play, float _speed);
	// 止める 既定は余韻を残す _immediateならすぐ消す どちらもまだ始まっていない層は出さない
	bool Stop(VFXEffectPlayHandle _play, bool _immediate = false);
	// 再生中か 余韻が残っている間もtrue
	bool IsPlaying(VFXEffectPlayHandle _play);
}
