#pragma once
#include <string>
#include <vector>
#include "VFXEditorInternalType.h"

class DebugUISystem;
class ParamSystem;
class VFXEffect;
class VFXEffectLayer;
class VFXEffectSystem;

// 選んでいる演出か層の値を出して書き換えるWindow
class VFXInspectorWindow
{
public:
	VFXInspectorWindow() = default;
	~VFXInspectorWindow() = default;

	// コピー代入禁止
	VFXInspectorWindow(const VFXInspectorWindow& _other) = delete;
	VFXInspectorWindow& operator=(const VFXInspectorWindow& _other) = delete;

	// Windowを出す
	void Draw(DebugUISystem& _debugUI, VFXEffectSystem& _effectSystem, ParamSystem& _paramSystem, const VFXSelection& _selection);

private:
	// 演出そのものの値を出す
	void DrawEffect(DebugUISystem& _debugUI, ParamSystem& _paramSystem, VFXEffect& _effect);
	// 層の値を 共通の値と枠の数と種類の値の順に出す
	void DrawLayer(DebugUISystem& _debugUI, const VFXEffectSystem& _effectSystem, ParamSystem& _paramSystem, VFXEffect& _effect, VFXEffectLayer& _layer);
	// 種類の名前を選ぶ欄を出す
	void DrawKind(DebugUISystem& _debugUI, VFXEffect& _effect, VFXEffectLayer& _layer);
	// Materialを付いている画像を見ながら選ぶ欄を出す
	void DrawMaterial(DebugUISystem& _debugUI, const VFXEffectSystem& _effectSystem, VFXEffect& _effect, VFXEffectLayer& _layer);
	// 枠の数と上書きの欄を出す
	void DrawInstanceCount(DebugUISystem& _debugUI, VFXEffect& _effect, VFXEffectLayer& _layer);
	// 演出の層ごとの負荷を表で出す
	void DrawEffectCost(DebugUISystem& _debugUI, VFXEffect& _effect);
	// 層1つの負荷を出す
	void DrawLayerCost(DebugUISystem& _debugUI, VFXEffectLayer& _layer);
	// 名前の並びから1つ選ぶ欄を出す 変わったフレームだけtrue
	bool SelectName(DebugUISystem& _debugUI, const std::string& _label, std::string& _name, const std::vector<std::string>& _names);
};
