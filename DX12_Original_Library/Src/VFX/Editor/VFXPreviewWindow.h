#pragma once
#include "../../Component/Transform.h"
#include "../../Core/Handle/VFXEffectPlayHandle.h"
#include "VFXEditorInternalType.h"

class DebugUISystem;
class VFXEffectSystem;

// 選んでいる演出の見本を再生するWindow 速さと一時停止とコマ送りは見本の再生にだけ効き ゲームが出した演出は変わらない
class VFXPreviewWindow
{
public:
	VFXPreviewWindow() = default;
	~VFXPreviewWindow() = default;

	// コピー代入禁止
	VFXPreviewWindow(const VFXPreviewWindow& _other) = delete;
	VFXPreviewWindow& operator=(const VFXPreviewWindow& _other) = delete;

	// Windowを出す 再生と停止は覚えるだけで Updateで行う
	void Draw(DebugUISystem& _debugUI, const VFXSelection& _selection, VFXEditCommand& _outCommand);
	// 覚えた再生と停止を行い 見本を動かす _deltaTimeはゲームの速さが掛かる前の秒数
	void Update(VFXEffectSystem& _effectSystem, VFXEffectHandle _selected, float _deltaTime);
	// 見本の後ろを塗る色を返す aが0なら塗らない
	Vector4 GetBackground() const;

private:
	// 再生の操作のボタンを1行で出す
	void DrawPlayback(DebugUISystem& _debugUI, const VFXSelection& _selection, VFXEditCommand& _outCommand);
	// 速さと背景の欄を1行で出す
	void DrawSpeedAndBackground(DebugUISystem& _debugUI);
	// 選んでいる演出の見本を始める ゲームの再生を止めないと出せない時は始めずfalse
	bool Start(VFXEffectSystem& _effectSystem, VFXEffectHandle _selected);
	// このフレームで見本を進める秒数を決める 止めている間は0
	float TakeFrameTime(float _deltaTime);
	// 見本の位置を進める
	Transform MakeTransform(float _deltaTime);

private:
	VFXEffectPlayHandle playing{}; // 再生中の見本
	Transform origin{}; // 見本を出す位置
	float radius{ 1.0f }; // 見本を動かす円の半径
	float turnSpeed{ 180.0f }; // 1秒に回る角度 度
	float angle{ 0.0f }; // 今の角度 度
	float speed{ 1.0f }; // 見本の速さ
	float waitedTime{ 0.0f }; // 遅くしている時に まだコマに使っていない秒数
	int background{ 0 }; // 選んでいる背景の番号 0はゲームの画面のまま

	bool isPlayRequested{ false }; // 再生が押されたか
	bool isStopRequested{ false }; // 停止が押されたか
	bool isStepRequested{ false }; // コマ送りが押されたか
	bool isPaused{ false }; // 一時停止しているか
	bool isActive{ false }; // 再生を押してから 停止を押すか終わるまでの間か
	bool isCrowded{ false }; // ゲームが同時再生数まで使っていて出せなかったか
	bool isLooping{ false }; // 見本が終わったらまた再生するか
	bool isMoving{ false }; // 見本を円の上で動かすか 帯は動かないと見えない
	bool isTrailStill{ false }; // 帯の層があるのに動かしていないか
};
