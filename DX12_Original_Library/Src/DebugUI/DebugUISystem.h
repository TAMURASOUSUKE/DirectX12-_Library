#pragma once
#include <windows.h>
#include <vector>
#include "../Math/TSMath.h"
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

	// long型のパラメータの値設定
	bool Edit(const std::string& _name, long& _value);
	// double型のパラメータの値設定
	bool Edit(const std::string& _name, double& _value);
	// char型のパラメータの値設定
	bool Edit(const std::string& _name, char& _value);
	// Vector2型のパラメータの値設定
	bool Edit(const std::string& _name, Vector2& _value);
	// Vector3型のパラメータの値設定
	bool Edit(const std::string& _name, Vector3& _value);
	// Vector4型のパラメータの値設定
	bool Edit(const std::string& _name, Vector4& _value);
	// 最小と最大の間に収めて値を変える欄を出す int版
	bool Edit(const std::string& _name, int& _value, int _min, int _max);
	// 最小と最大の間に収めて値を変える欄を出す float版
	bool Edit(const std::string& _name, float& _value, float _min, float _max);
	// 色を変える欄を出す 値はrgbaの順で0から1
	bool EditColor(const std::string& _name, Vector4& _color);
	// 選択肢から1つ選ぶ欄を出す 変わったフレームだけtrue
	bool Select(const std::string& _name, int& _index, const std::vector<std::string>& _items);
	// 折りたためる見出しを出して開いている時だけ中身の関数を呼ぶ
	void Tree(const std::string& _name, const std::function<void()>& _content);
	// 次の部品を同じ行に並べる
	void SameLine();
	// 区切りの線を出す
	void Separator();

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
