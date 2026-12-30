#pragma once
#include <string>
#include "VFXEditorInternalType.h"

class DebugUISystem;
class VFXEffect;
class VFXEffectLayer;
class VFXEffectSystem;

// 演出と層の並びを出して 選ぶ事と並びの操作を受け取るWindow 操作は覚えるだけで行わない
class VFXHierarchyWindow
{
public:
	VFXHierarchyWindow() = default;
	~VFXHierarchyWindow() = default;

	// コピー代入禁止
	VFXHierarchyWindow(const VFXHierarchyWindow& _other) = delete;
	VFXHierarchyWindow& operator=(const VFXHierarchyWindow& _other) = delete;

	// Windowを出す 押された操作を_outCommandへ入れる _messageは最後の操作の結果
	void Draw(DebugUISystem& _debugUI, VFXEffectSystem& _effectSystem, VFXSelection& _selection, VFXEditCommand& _outCommand, const std::string& _message);

private:
	// 演出1つ分の行と その下の層の行を出す
	void DrawEffect(DebugUISystem& _debugUI, VFXEffect& _effect, VFXEffectHandle _handle, VFXSelection& _selection, VFXEditCommand& _outCommand);
	// 演出の右クリックのメニューを出す
	void DrawEffectMenu(DebugUISystem& _debugUI, VFXEffectHandle _handle, VFXEditCommand& _outCommand);
	// 層1つ分の行を出す
	void DrawLayer(DebugUISystem& _debugUI, VFXEffect& _effect, VFXEffectHandle _handle, VFXEffectLayer& _layer, VFXSelection& _selection, VFXEditCommand& _outCommand);
	// 足す層の種類のメニューを出す
	void DrawKindMenu(DebugUISystem& _debugUI, VFXEffectHandle _handle, VFXEditCommand& _outCommand);

private:
	VFXEffectHandle deleteTarget{}; // 消すか確かめている演出
	std::string newName{}; // 新しい演出の名前の欄
	bool isDeleteRequested{ false }; // 消すか確かめる窓を開くか
};
