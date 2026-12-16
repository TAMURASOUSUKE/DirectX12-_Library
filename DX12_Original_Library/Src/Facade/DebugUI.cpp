#include "../DebugUI/DebugUISystem.h"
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

void DebugUIInternal::BeginFrame(bool _isCursorLocked)
{
	debugUISystem.BeginFrame(_isCursorLocked);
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

void DebugUI::ShowDemoWindow()
{
	debugUISystem.ShowDemoWindow();
}

#else

// Releaseでは使われない
bool DebugUIInternal::Initialize(HWND)
{
	return true;
}

void DebugUIInternal::Finish()
{}

void DebugUIInternal::BeginFrame(bool)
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

void DebugUI::ShowDemoWindow()
{}

#endif
