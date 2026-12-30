#include "../../DebugUI/DebugUISystem.h"
#include "../VFXEffect.h"
#include "../VFXEffectSystem.h"
#include "VFXEditorInternalConstant.h"
#include "VFXEditor.h"

void VFXEditor::Setup(VFXEffectSystem& _effectSystem, ParamSystem& _paramSystem)
{
	effectSystem = &_effectSystem;
	paramSystem = &_paramSystem;
}

// DebugとProfileだけで動かす Releaseでは何もしない
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)

void VFXEditor::Draw(DebugUISystem& _debugUI)
{
	if (!effectSystem) return;

	_debugUI.ArrangeWindows(VFX_EDITOR_NAME,
		{
			{ VFX_PREVIEW_WINDOW_NAME, DebugUISide::Top, VFX_PREVIEW_RATIO },
			{ VFX_HIERARCHY_WINDOW_NAME, DebugUISide::Left, VFX_HIERARCHY_RATIO },
			{ VFX_INSPECTOR_WINDOW_NAME },
		}, Vector2Int{ VFX_EDITOR_WIDTH, VFX_EDITOR_HEIGHT });
	preview.Draw(_debugUI, selection, command);
	hierarchy.Draw(_debugUI, *effectSystem, selection, command, message);
	inspector.Draw(_debugUI, *effectSystem, *paramSystem, selection);
}

void VFXEditor::Update(float _deltaTime)
{
	if (!effectSystem) return;

	Execute(command);
	command = VFXEditCommand{};
	preview.Update(*effectSystem, selection.effect, _deltaTime);
}

void VFXEditor::Execute(const VFXEditCommand& _command)
{
	if (_command.kind == VFXEditCommandKind::None) return;
	if (_command.kind == VFXEditCommandKind::CreateEffect)
	{
		CreateEffect(_command.text, nullptr);
		return;
	}

	VFXEffect* effect{ effectSystem->Lookup(_command.effect) };
	if (!effect)
	{
		message = "先に演出を選んでください";
		return;
	}
	switch (_command.kind)
	{
	case VFXEditCommandKind::DuplicateEffect:
		CreateEffect(_command.text, effect);
		break;
	case VFXEditCommandKind::DeleteEffect:
		DeleteEffect(_command.effect);
		break;
	case VFXEditCommandKind::SaveEffect:
		message = effect->Save() ? "保存しました" : "保存できません 理由はConsoleを見てください";
		break;
	default:
		EditLayer(_command, *effect);
		break;
	}
}

void VFXEditor::CreateEffect(const std::string& _name, VFXEffect* _source)
{
	const VFXEffectHandle created{ effectSystem->Create(_name) };
	if (!created.IsValid())
	{
		message = "作れません 名前が空か 使えない文字があるか もう使われています";
		return;
	}
	if (_source) effectSystem->Lookup(created)->CopyFrom(*_source);
	selection = VFXSelection{ created, 0 };
	message.clear();
}

void VFXEditor::DeleteEffect(VFXEffectHandle _handle)
{
	if (!effectSystem->Delete(_handle))
	{
		message = "消せません 理由はConsoleを見てください";
		return;
	}
	selection = VFXSelection{};
	message = "消しました";
}

void VFXEditor::EditLayer(const VFXEditCommand& _command, VFXEffect& _effect)
{
	effectSystem->GetPlayer().Cancel(_effect); // 再生中の物は層を並びの番号で覚えている
	message.clear();

	int selectedID{ _command.layerID };
	switch (_command.kind)
	{
	case VFXEditCommandKind::AddLayer:
		selectedID = _effect.AddLayer(_command.text);
		break;
	case VFXEditCommandKind::DuplicateLayer:
		selectedID = _effect.DuplicateLayer(_command.layerID);
		break;
	case VFXEditCommandKind::RemoveLayer:
		_effect.RemoveLayer(_command.layerID);
		selectedID = 0;
		break;
	case VFXEditCommandKind::MoveLayer:
		_effect.MoveLayer(_command.layerID, _command.targetID);
		break;
	default:
		break;
	}
	selection = VFXSelection{ _command.effect, selectedID };
}

#else

void VFXEditor::Draw(DebugUISystem&)
{}

void VFXEditor::Update(float)
{}

#endif
