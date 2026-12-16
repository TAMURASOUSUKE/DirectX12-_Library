#include <utility>
#include "../Window/Window.h"
#include "AppInternal.h"
#include "../Debug/DebugLogs.h"
#include "App.h"

namespace
{
	Window window{}; // ここを唯一の所有者とする
}

bool AppInternal::Initialize(const wchar_t* _title, int _width, int _height, App::WindowMode _mode)
{
	if (_width <= 0 || _height <= 0) return false;
	 // 生成前にタイトルを保存
	 if (!window.SetWindowTitle(_title)) return false;

	 bool generated{ false };
	 // モードによって分岐する
	 switch (_mode)
	 {
	 case App::WindowMode::Windowed:
		 generated = window.GenerateWindow(_width, _height);
		 break;
	 case App::WindowMode::BorderlessFullscreen:
		 generated = window.GenerateBorderlessFullscreen(_width, _height);
		 break;
	 default:
		 DEBUG_LOG_ERROR("不明なWindowModeが指定されました\n");
		 return false;
	 }

	 if (!generated)
	 {
		 // ウィンドウクラスの登録後に失敗している可能性を考慮してシャットダウンする
		 window.Shutdown();
		 return false;
	 }
	 return true;
}

 void AppInternal::Finish()
 {
	 window.Shutdown();
 }

 void AppInternal::UpdateCursorLock()
 {
	 window.UpdateCursorLock();
 }

 void AppInternal::SetOnWheel(std::function<void(short)> _func)
 {
	 window.SetOnWheel(std::move(_func));
 }

 void AppInternal::SetOnResize(std::function<void(int, int)> _func)
 {
	 window.SetOnResize(std::move(_func));
 }

 void AppInternal::SetOnCursorWarp(std::function<void()> _func)
 {
	 window.SetOnCursorWarp(std::move(_func));
 }

 void AppInternal::SetOnMessage(std::function<bool(HWND, UINT, WPARAM, LPARAM)> _func)
 {
	 window.SetOnMessage(std::move(_func));
 }

 HWND AppInternal::GetHWND()
 {
	 return window.GetHWND();
 }

 Vector2Int AppInternal::GetClientSize()
 {
	 return window.GetClientSize();
 }

 Vector2Int App::GetClientSize()
 {
	 return window.GetClientSize();
 }

 bool App::SetCursorMode(CursorMode _mode)
 {
	 switch (_mode)
	 {
	 case App::CursorMode::Normal:
		 return window.SetCursorState(true, false);
	 case App::CursorMode::Hidden:
		 return window.SetCursorState(false, false);
	 case App::CursorMode::Locked:
		 return window.SetCursorState(false, true);
	 default:
		 DEBUG_LOG_ERROR("不明なCursorModeが渡されました\n");
		 return false;
	 }
 }

 App::CursorMode App::GetCursorMode()
 {
	 if (window.IsCursorLocked()) return CursorMode::Locked;
	 if (!window.IsCursorVisible()) return CursorMode::Hidden;
	 return CursorMode::Normal;
 }

 void App::SetWindowTitle(const wchar_t* _title)
 {
	 window.SetWindowTitle(_title);
 }

 bool App::IsWindowFocused()
 {
	 return window.IsFocused();
 }

 bool App::SetWindowMode(WindowMode _mode)
 {
	 switch (_mode)
	 {
	 case App::WindowMode::Windowed:
		 return window.SetBorderlessFullscreen(false);
	 case App::WindowMode::BorderlessFullscreen:
		 return window.SetBorderlessFullscreen(true);
	 default:
		 DEBUG_LOG_ERROR("不明なWindowModeが指定されました\n");
		 return false;
	 }
 }

 App::WindowMode App::GetWindowMode()
 {
	 if (window.IsBorderlessFullscreen()) return WindowMode::BorderlessFullscreen;
	 return WindowMode::Windowed;
 }

 bool App::SetWindowIcon(int _resourceID)
 {
	 return window.SetWindowIcon(_resourceID);
 }

 void App::RequestQuit()
 {
	 window.RequestQuit();
 }


