#pragma once
#include <windows.h>
#include "../Math/Vector/Vector2Int.h"

// ユーザーが触れない入力関数を宣言する
namespace InputInternal
{
	bool Initialize(HWND _hwnd); // 初期化
	void BeginFrame(float _unscaledDeltaTime); // フレーム開始処理(抽象化処理のためunscaledDeltaTimeを受け取る)
	void EndFrame(); // フレーム終了処理
	void Finish(); // 終了処理

	// wheelが回された分だけ加算して積む : コールバック用関数
	void AddMouseWheelDelta(short _delta);
	// ライブラリによるカーソル移動後に追跡基準を合わせる
	bool ResetMouseCursorTracking();
	// 開発用の画面が使っている入力をゲームへ渡さないようにする
	void SetCaptured(bool _isMouseCaptured, bool _isKeyboardCaptured);
	// ゲームが描画されている座標を渡す 大きさが0なら画面全体の扱い
	void SetMouseView(const Vector2Int& _position, const Vector2Int& _size, const Vector2Int& _clientSize);
}
