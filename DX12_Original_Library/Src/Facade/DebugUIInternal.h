#pragma once
#include <windows.h>

// 開発用の画面のユーザーに提供しない部分を作成する
namespace DebugUIInternal
{
	// 初期化 描画機能の初期化の後に呼ぶ
	bool Initialize(HWND _hwnd);
	// 終了処理 GPUの待機の後に呼ぶ
	void Finish();
	// フレームの最初の処理 入力の更新より前に呼ぶ
	void BeginFrame(bool _isCursorLocked);
	// 溜めた窓を描く
	void Render();
	// ウィンドウのメッセージを渡す 処理し終えたらtrue
	bool HandleMessage(HWND _hwnd, UINT _msg, WPARAM _wp, LPARAM _lp);
	// 開発用の画面がマウスを使っているか
	bool IsMouseCaptured();
	// 開発用の画面がキーボードを使っているか
	bool IsKeyboardCaptured();
}
