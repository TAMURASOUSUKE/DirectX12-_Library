#include <format>
#include "../../DebugUI/DebugUISystem.h"
#include "../Layer/VFXLayerRegistry.h"
#include "../VFXEffect.h"
#include "../VFXEffectSystem.h"
#include "VFXEditorInternalConstant.h"
#include "VFXHierarchyWindow.h"

// DebugとProfileだけで動かす ReleaseではVFXEditorが呼ばない
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)

void VFXHierarchyWindow::Draw(DebugUISystem& _debugUI, VFXEffectSystem& _effectSystem, VFXSelection& _selection, VFXEditCommand& _outCommand, const std::string& _message)
{
	_debugUI.Window(VFX_HIERARCHY_WINDOW_NAME, [&]()
		{
			_debugUI.MenuButton("＋ 演出", [&]()
				{
					_debugUI.Edit("名前", newName);
					if (_debugUI.MenuItem("作る")) _outCommand = VFXEditCommand{ VFXEditCommandKind::CreateEffect, {}, 0, 0, newName };
				});
			_debugUI.SameLine();
			_debugUI.MenuButton("＋ 層", [&]() { DrawKindMenu(_debugUI, _selection.effect, _outCommand); });
			if (!_message.empty()) _debugUI.Text(_message, Vector4{ VFX_WARNING_COLOR[0], VFX_WARNING_COLOR[1], VFX_WARNING_COLOR[2], VFX_WARNING_COLOR[3] }, true);
			_debugUI.Separator();

			for (VFXEffectHandle handle : _effectSystem.GetHandles())
			{
				DrawEffect(_debugUI, *_effectSystem.Lookup(handle), handle, _selection, _outCommand);
			}

			// 確かめる窓は行の外で出す 行の中だと行が消えた時に開けない
			VFXEffect* target{ _effectSystem.Lookup(deleteTarget) };
			if (!target) return;
			const std::string message{ std::format("演出 {} を保存したファイルごと消します\n元には戻せません", target->GetName()) };
			if (_debugUI.Confirm("演出を消す", message, isDeleteRequested)) _outCommand = VFXEditCommand{ VFXEditCommandKind::DeleteEffect, deleteTarget };
		});
}

void VFXHierarchyWindow::DrawEffect(DebugUISystem& _debugUI, VFXEffect& _effect, VFXEffectHandle _handle, VFXSelection& _selection, VFXEditCommand& _outCommand)
{
	// ###の後ろだけがImGuiのしるしになるので 保存していない印が付いても折りたたみが閉じない
	const std::string label{ std::format("{}{}###{}", _effect.GetName(), _effect.IsModified() ? " *" : "", _effect.GetName()) };
	const bool isSelected{ _selection.effect == _handle && _selection.layerID == 0 };
	const bool isClicked{ _debugUI.SelectTree(label, isSelected, [&]() { DrawEffectMenu(_debugUI, _handle, _outCommand); }, [&]()
		{
			for (int i{ 0 }; i < _effect.GetLayerCount(); i++)
			{
				DrawLayer(_debugUI, _effect, _handle, _effect.GetLayer(i), _selection, _outCommand);
			}
		}) };
	if (isClicked) _selection = VFXSelection{ _handle, 0 };
}

void VFXHierarchyWindow::DrawEffectMenu(DebugUISystem& _debugUI, VFXEffectHandle _handle, VFXEditCommand& _outCommand)
{
	if (_debugUI.MenuItem("保存")) _outCommand = VFXEditCommand{ VFXEditCommandKind::SaveEffect, _handle };
	_debugUI.Menu("層を足す", [&]() { DrawKindMenu(_debugUI, _handle, _outCommand); });
	_debugUI.Menu("増やす", [&]()
		{
			_debugUI.Edit("名前", newName);
			if (_debugUI.MenuItem("この名前で増やす")) _outCommand = VFXEditCommand{ VFXEditCommandKind::DuplicateEffect, _handle, 0, 0, newName };
		});
	_debugUI.Separator();
	if (!_debugUI.MenuItem("消す")) return;
	deleteTarget = _handle;
	isDeleteRequested = true;
}

void VFXHierarchyWindow::DrawLayer(DebugUISystem& _debugUI, VFXEffect& _effect, VFXEffectHandle _handle, VFXEffectLayer& _layer, VFXSelection& _selection, VFXEditCommand& _outCommand)
{
	const int id{ _layer.GetID() };
	VFXLayerParam& param{ _layer.GetParam() };
	if (_debugUI.Edit(std::format("##enabled{}", id), param.isEnabled)) _effect.SetModified();
	_debugUI.SameLine();

	const char* mark{ _layer.GetProblem() != VFXLayerProblem::None ? " (出ません)" : "" };
	const std::string cost{ _layer.IsBuilt() ? std::format("  {:.3f} ms", _layer.GetBody()->MeasureCost().gpuMilliseconds) : "" };
	const bool isSelected{ _selection.effect == _handle && _selection.layerID == id };
	const bool isClicked{ _debugUI.SelectTree(std::format("{} {}{}{}###layer{}", param.kind, param.material, mark, cost, id), isSelected, [&]()
		{
			if (_debugUI.MenuItem("増やす")) _outCommand = VFXEditCommand{ VFXEditCommandKind::DuplicateLayer, _handle, id };
			if (_debugUI.MenuItem("消す")) _outCommand = VFXEditCommand{ VFXEditCommandKind::RemoveLayer, _handle, id };
		}, nullptr) };
	if (isClicked) _selection = VFXSelection{ _handle, id };

	// 行を掴んで同じ演出の別の行へ放すと その場所へ動く
	int draggedID{ 0 };
	if (_debugUI.DragItem("Layer", id, draggedID)) _outCommand = VFXEditCommand{ VFXEditCommandKind::MoveLayer, _handle, draggedID, id };
}

void VFXHierarchyWindow::DrawKindMenu(DebugUISystem& _debugUI, VFXEffectHandle _handle, VFXEditCommand& _outCommand)
{
	for (const VFXLayerKind& kind : VFXLayerRegistry::GetKinds())
	{
		if (_debugUI.MenuItem(kind.name)) _outCommand = VFXEditCommand{ VFXEditCommandKind::AddLayer, _handle, 0, 0, kind.name };
	}
}

#endif
