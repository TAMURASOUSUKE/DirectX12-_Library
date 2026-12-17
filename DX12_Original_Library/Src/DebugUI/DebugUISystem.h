#pragma once
#include <windows.h>
#include "../Graphics/GraphicsInternalType.h"
#include "GameView.h"

// ImGUIの初期から描画までの流れを管理するクラス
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
	void BeginFrame(bool _isCursorLocked, Vector2Int _clientSize);
	// 溜めた窓をバックバッファへ描く
	void Render();

	// ウィンドウのメッセージをImGuiへ渡す
	bool HandleMessage(HWND _hwnd, UINT _msg, WPARAM _wp, LPARAM _lp);

	// ImGuiがマウスを使っているか
	bool IsMouseCaptured() const;
	// ImGuiがキーボードを使っているか
	bool IsKeyboardCaptured() const;

	// ゲームの最後の描き先 Gameのwindowを使わない時は空
	D3D12_CPU_DESCRIPTOR_HANDLE GetGameViewRTV() const;
	// GameのWindowへ絵を貼った左上の位置
	Vector2Int GetGameViewPosition() const { return gameView.GetPosition(); }
	// GameのWindowへ絵を貼った大きさ 使わない時は0
	Vector2Int GetGameViewSize() const { return gameView.GetSize(); }

	// ImGuiの見本の窓を出す
	void ShowDemoWindow();

private:
	// 日本語フォントを読み込む
	void LoadFont();
	// Windowを並べる台を出す 並びの記録が無い時はGameを中央に置く
	void ShowDockSpace();
	// 開発画面と全画面のゲームを切り替える
	void ToggleVisible();

private:
	GameView gameView{}; // ゲームの絵を貼るWindow
	DescriptorHandle backBufferRTV{}; // バックバッファへ色変換なしで描くためのRTV
	bool isInitialized{ false }; // 初期化済みか
	bool isFrameStarted{ false }; // BeginFrameを呼んでまだ描いていないか
	bool isVisible{ true }; // 開発画面を出しているか falseなら全画面のゲーム
};
