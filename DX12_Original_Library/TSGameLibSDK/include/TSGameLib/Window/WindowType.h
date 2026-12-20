#pragma once

// ウィンドウ操作系のユーザーに提供する構造体など

// ウィンドウの状態選択
enum class WindowMode
{
	Windowed, // Windowモード
	BorderlessFullscreen // ボーダーレスフルスクリーン
};

// カーソルの状態選択
enum class CursorMode
{
	Normal, // 表示・自由移動
	Hidden, // 非表示・自由移動
	Locked  // 非表示・ウィンドウ中央へ固定
};
