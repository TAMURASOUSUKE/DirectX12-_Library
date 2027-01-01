#include "../DebugUI/DebugUISystem.h"
#include "../Param/ParamSystem.h"
#include "../Debug/FrameDebugProfiler.h"
#include "../AI/BehaviorTreeSystem.h"
#include "../Debug/DebugLogSystem.h"
#include "../Graphics/DrawDebug/RenderDebugSystem.h"
#include "../Graphics/ShaderReload/ShaderReloadSystem.h"
#include "../VFX/Editor/VFXEditor.h"
#include "DebugUIInternal.h"
#include "DebugUI.h"

// DebugとProfileだけで動かす Releaseでは何もしない
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)

namespace 
{
	DebugUISystem debugUISystem{}; // ユーザーにデバッグ画面の機能提供を行う機能を持ったクラス
}

bool DebugUIInternal::Initialize(HWND _hwnd)
{
	return debugUISystem.Setup(_hwnd);
}

void DebugUIInternal::Finish()
{
	debugUISystem.Shutdown();
}

void DebugUIInternal::BeginFrame(bool _isCursorLocked, const Vector2Int& _clientSize)
{
	debugUISystem.BeginFrame(_isCursorLocked, _clientSize);
}

void DebugUIInternal::DrawParam(ParamSystem& _paramSystem)
{
	_paramSystem.Draw(debugUISystem);
}

void DebugUIInternal::DrawLog()
{
	DebugLogSystem::Instance().Draw(debugUISystem);
}

void DebugUIInternal::DrawBehaviorTree(BehaviorTreeSystem& _behaviorTreeSystem)
{
	_behaviorTreeSystem.Draw(debugUISystem);
}

void DebugUIInternal::DrawProfiler(FrameDebugProfiler& _profiler)
{
	_profiler.Draw(debugUISystem);
}

bool DebugUIInternal::DrawRenderDebug(RenderDebugSystem& _renderDebugSystem, const Vector2Int& _screenSize, RenderPath& _renderPath)
{
	return _renderDebugSystem.Draw(debugUISystem, _screenSize, _renderPath);
}

void DebugUIInternal::DrawVFX(VFXEditor& _editor)
{
	_editor.Draw(debugUISystem);
}

void DebugUIInternal::DrawShaderReload(ShaderReloadSystem& _shaderReloadSystem)
{
	_shaderReloadSystem.Draw(debugUISystem);
}

void DebugUIInternal::Render()
{
	debugUISystem.Render();
}

bool DebugUIInternal::HandleMessage(HWND _hwnd, UINT _msg, WPARAM _wp, LPARAM _lp)
{
	return debugUISystem.HandleMessage(_hwnd, _msg, _wp, _lp);
}

bool DebugUIInternal::IsMouseCaptured()
{
	return debugUISystem.IsMouseCaptured();
}

bool DebugUIInternal::IsKeyboardCaptured()
{
	return debugUISystem.IsKeyboardCaptured();
}

D3D12_CPU_DESCRIPTOR_HANDLE DebugUIInternal::GetGameViewRTV()
{
	return debugUISystem.GetGameViewRTV();
}

Vector2Int DebugUIInternal::GetGameViewPosition()
{
	return debugUISystem.GetGameViewPosition();
}

Vector2Int DebugUIInternal::GetGameViewSize()
{
	return debugUISystem.GetGameViewSize();
}

void DebugUI::ShowDemoWindow()
{
	debugUISystem.ShowDemoWindow();
}

void DebugUI::Window(const std::string& _name, const std::function<void()>& _content)
{
	debugUISystem.Window(_name, _content);
}

void DebugUI::Text(const std::string& _text)
{
	debugUISystem.Text(_text);
}

bool DebugUI::Button(const std::string& _name)
{
	return debugUISystem.Button(_name);
}

bool DebugUI::Edit(const std::string& _name, int& _value)
{
	return debugUISystem.Edit(_name, _value);
}

bool DebugUI::Edit(const std::string& _name, float& _value)
{
	return debugUISystem.Edit(_name, _value);
}

bool DebugUI::Edit(const std::string& _name, bool& _value)
{
	return debugUISystem.Edit(_name, _value);
}

bool DebugUI::Edit(const std::string& _name, std::string& _value)
{
	return debugUISystem.Edit(_name, _value);
}

bool DebugUI::Edit(const std::string& _name, long& _value)
{
	return debugUISystem.Edit(_name, _value);
}

bool DebugUI::Edit(const std::string& _name, double& _value)
{
	return debugUISystem.Edit(_name, _value);
}

bool DebugUI::Edit(const std::string& _name, char& _value)
{
	return debugUISystem.Edit(_name, _value);
}

bool DebugUI::Edit(const std::string& _name, Vector2& _value)
{
	return debugUISystem.Edit(_name, _value);
}

bool DebugUI::Edit(const std::string& _name, Vector3& _value)
{
	return debugUISystem.Edit(_name, _value);
}

bool DebugUI::Edit(const std::string& _name, Vector4& _value)
{
	return debugUISystem.Edit(_name, _value);
}

bool DebugUI::Edit(const std::string& _name, Transform& _transform)
{
	return debugUISystem.Edit(_name, _transform);
}

bool DebugUI::Edit(const std::string& _name, Curve& _curve)
{
	return debugUISystem.Edit(_name, _curve);
}

bool DebugUI::Edit(const std::string& _name, int& _value, int _min, int _max)
{
	return debugUISystem.Edit(_name, _value, _min, _max);
}

bool DebugUI::Edit(const std::string& _name, float& _value, float _min, float _max)
{
	return debugUISystem.Edit(_name, _value, _min, _max);
}

bool DebugUI::EditColor(const std::string& _name, Vector4& _color)
{
	return debugUISystem.EditColor(_name, _color);
}

bool DebugUI::Select(const std::string& _name, int& _index, const std::vector<std::string>& _items)
{
	return debugUISystem.Select(_name, _index, _items);
}

void DebugUI::Tree(const std::string& _name, const std::function<void()>& _content)
{
	debugUISystem.Tree(_name, _content);
}

void DebugUI::SameLine()
{
	debugUISystem.SameLine();
}

void DebugUI::Separator()
{
	debugUISystem.Separator();
}

#else

// Releaseでは使われない
bool DebugUIInternal::Initialize(HWND)
{
	return true;
}

void DebugUIInternal::Finish()
{}

void DebugUIInternal::BeginFrame(bool, const Vector2Int&)
{}

void DebugUIInternal::DrawParam(ParamSystem&)
{}

void DebugUIInternal::DrawLog()
{}

void DebugUIInternal::DrawBehaviorTree(BehaviorTreeSystem&)
{}

void DebugUIInternal::DrawProfiler(FrameDebugProfiler&)
{}

bool DebugUIInternal::DrawRenderDebug(RenderDebugSystem&, const Vector2Int&, RenderPath&)
{
	return false;
}

void DebugUIInternal::DrawVFX(VFXEditor&)
{}

void DebugUIInternal::Render()
{}

bool DebugUIInternal::HandleMessage(HWND, UINT, WPARAM, LPARAM)
{
	return false;
}

bool DebugUIInternal::IsMouseCaptured()
{
	return false;
}

bool DebugUIInternal::IsKeyboardCaptured()
{
	return false;
}

D3D12_CPU_DESCRIPTOR_HANDLE DebugUIInternal::GetGameViewRTV()
{
	return {};
}

Vector2Int DebugUIInternal::GetGameViewPosition()
{
	return Vector2Int::Zero;
}

Vector2Int DebugUIInternal::GetGameViewSize()
{
	return Vector2Int::Zero;
}

void DebugUI::ShowDemoWindow()
{}

void DebugUI::Window(const std::string&, const std::function<void()>&)
{}

void DebugUI::Text(const std::string&)
{}

bool DebugUI::Button(const std::string&)
{
	return false;
}

bool DebugUI::Edit(const std::string&, int&)
{
	return false;
}

bool DebugUI::Edit(const std::string&, float&)
{
	return false;
}

bool DebugUI::Edit(const std::string&, bool&)
{
	return false;
}

bool DebugUI::Edit(const std::string&, std::string&)
{
	return false;
}

bool DebugUI::Edit(const std::string& _name, long& _value)
{
	return false;
}

bool DebugUI::Edit(const std::string& _name, double& _value)
{
	return false;
}

bool DebugUI::Edit(const std::string& _name, char& _value)
{
	return false;
}

bool DebugUI::Edit(const std::string& _name, Vector2& _value)
{
	return false;
}

bool DebugUI::Edit(const std::string& _name, Vector3& _value)
{
	return false;
}

bool DebugUI::Edit(const std::string& _name, Vector4& _value)
{
	return false;
}

bool DebugUI::Edit(const std::string& _name, Transform& _transform)
{
	return false;
}

bool DebugUI::Edit(const std::string&, Curve&)
{
	return false;
}

bool DebugUI::Edit(const std::string& _name, int& _value, int _min, int _max)
{
	return false;
}

bool DebugUI::Edit(const std::string& _name, float& _value, float _min, float _max)
{
	return false;
}

bool DebugUI::EditColor(const std::string& _name, Vector4& _color)
{
	return false;
}

bool DebugUI::Select(const std::string& _name, int& _index, const std::vector<std::string>& _items)
{
	return false;
}

void DebugUI::Tree(const std::string& _name, const std::function<void()>& _content)
{}

void DebugUI::SameLine()
{}

void DebugUI::Separator()
{}

#endif
