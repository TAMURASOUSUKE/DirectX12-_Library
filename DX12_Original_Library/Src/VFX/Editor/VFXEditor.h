#pragma once
#include <string>
#include "VFXEditorInternalType.h"
#include "VFXHierarchyWindow.h"
#include "VFXInspectorWindow.h"
#include "VFXPreviewWindow.h"

class DebugUISystem;
class ParamSystem;
class VFXEffect;
class VFXEffectSystem;

// 演出を編集する3つのWindowをまとめて 押された操作を行う
// Windowはフレームの最初に描画の準備より前で出るので Drawでは値を書き換えて操作を覚えるだけにする
// 枠とBufferを触る操作はUpdateで行う
class VFXEditor
{
public:
	VFXEditor() = default;
	~VFXEditor() = default;

	// コピー代入禁止
	VFXEditor(const VFXEditor& _other) = delete;
	VFXEditor& operator=(const VFXEditor& _other) = delete;

	// 編集する演出の台帳と値の調整の実体を受け取る
	void Setup(VFXEffectSystem& _effectSystem, ParamSystem& _paramSystem);
	// 3つのWindowを出す
	void Draw(DebugUISystem& _debugUI);
	// 覚えた操作を行い 見本を動かす 演出の更新より前に呼ぶ
	void Update(float _deltaTime);
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	// 見本の後ろを塗る色を返す aが0なら塗らない
	Vector4 GetBackground() const { return preview.GetBackground(); }
#endif

private:
	// 覚えた操作を行う
	void Execute(const VFXEditCommand& _command);
	// 演出を作るか増やして選ぶ _sourceがnullptrなら空の演出
	void CreateEffect(const std::string& _name, VFXEffect* _source);
	// 演出を保存したファイルごと消す
	void DeleteEffect(VFXEffectHandle _handle);
	// 層の並びを変える操作を行う
	void EditLayer(const VFXEditCommand& _command, VFXEffect& _effect);

private:
	// 所有しない依存先
	VFXEffectSystem* effectSystem{ nullptr }; // 編集する演出の台帳
	ParamSystem* paramSystem{ nullptr }; // 値の欄を出す

	VFXHierarchyWindow hierarchy{}; // 演出と層の並び
	VFXInspectorWindow inspector{}; // 選んだ物の値
	VFXPreviewWindow preview{}; // 見本の再生
	VFXSelection selection{}; // 選んでいる物 3つのWindowで同じ物を見る
	VFXEditCommand command{}; // このフレームに押された操作
	std::string message{}; // 最後の操作の結果
};
