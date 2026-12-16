#pragma once
#include <d3d12.h>
#include <windows.h>
#include "../Graphics/GraphicsInternalType.h"

// ImGUIを直接触るクラス
class DebugUISystem
{
public:
	DebugUISystem() = default;
	~DebugUISystem() = default;

	// コピー代入禁止
	DebugUISystem(const DebugUISystem& _other) = delete;
	DebugUISystem& operator=(const DebugUISystem& _other) = delete;

	// 初期化
	bool Setup(HWND _hwnd);

	// 終了
	void Shutdown();

	// フレームの最初の処理 カーソル固定中はマウスをImGuiへ渡さない
	void BeginFrame(bool _isCursorLocked);
	// 溜めた窓をバックバッファへ描く
	void Render();

	// ウィンドウのメッセージをImGuiへ渡す
	bool HandleMessage(HWND _hwnd, UINT _msg, WPARAM _wp, LPARAM _lp);

	// ImGuiがマウスを使っているか
	bool IsMouseCaptured() const;
	// ImGuiがキーボードを使っているか
	bool IsKeyboardCaptured() const;

	// ImGuiの見本の窓を出す
	void ShowDemoWindow();

private:
	// 日本語フォントを読み込む
	void LoadFont();

private:
	DescriptorHandle backBufferRTV{}; // バックバッファへ色変換なしで描くためのRTV
	bool isInitialized{ false }; // 初期化済みか
	bool isFrameStarted{ false }; // BeginFrameを呼んでまだ描いていないか
};
