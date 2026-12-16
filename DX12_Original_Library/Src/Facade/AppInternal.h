#pragma once
#include <windows.h>
#include <functional>
#include "App.h"
#include "../Math/Vector/Vector2Int.h"

// Sysytem機能のユーザーに公開しない物
namespace AppInternal
{
	// Windowを生成する
	bool Initialize(const wchar_t* _title, int _width, int _height, App::WindowMode _mode);
	// Windowを破棄する
	void Finish();

	// カーソルを中央固定し続ける
	void UpdateCursorLock();

	// マウスホイール入力の通知先を登録する
	void SetOnWheel(std::function<void(short)> _func);
	// クライアント領域のサイズ変更通知先を登録する
	void SetOnResize(std::function<void(int, int)> _func);
	// カーソル中央移動の通知先の登録
	void SetOnCursorWarp(std::function<void()> _func);
	// 届いたメッセージを先に渡す相手を登録する
	void SetOnMessage(std::function<bool(HWND, UINT, WPARAM, LPARAM)> _func);
	// GfxとInputへ渡す内部用Windowハンドル
	HWND GetHWND();
	// 実際のクライアント領域を取得する
	Vector2Int GetClientSize();
}
