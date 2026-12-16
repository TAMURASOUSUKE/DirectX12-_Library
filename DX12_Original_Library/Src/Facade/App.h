#pragma once
#include "../Window/WindowType.h"

// OSやアプリケーション全体に関する機能を提供する
namespace App
{
	// タイトルバーを除いた、実際に描画できる領域を取得する
	Vector2Int GetClientSize();
	// カーソルモードの変更
	bool SetCursorMode(CursorMode _mode);
	// カーソルモードの取得
	CursorMode GetCursorMode();
	// ウィンドウタイトルを変更する
	void SetWindowTitle(const wchar_t* _title);
	// ウィンドウが現在操作対象になっているか
	bool IsWindowFocused();
	// 実行中にWindowModeを変更する
	bool SetWindowMode(WindowMode _mode);
	// 現在のWindowModeを取得する
	WindowMode GetWindowMode();
	// EXEへ埋め込まれたResourceIDのアイコンをWindowへ設定する
	bool SetWindowIcon(int _resourceID);
	// ゲームの終了を要求する
	void RequestQuit();
}
