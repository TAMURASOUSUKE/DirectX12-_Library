#pragma once
#include <windows.h>
#include "InputBase.h"

// keyboardの入力を簡易化するクラス
class KeyboardInput : public InputBase
{
public:
	void Update() override; // 入力更新

	bool IsPress(int _key) override; // 押している間
	bool IsPushed(int _key) override; // 押した瞬間
	bool IsReleased(int _key) override; // 離した瞬間

	// このフレーム操作が発生したか
	bool IsInputActiveThisFrame();

	// ほかの画面が使っている間は押されていない扱いにする
	void SetCaptured(bool _isCaptured) { isCaptured = _isCaptured; }

private:
	BYTE currentKeys[256]{};
	BYTE prevKeys[256]{};
	bool isCaptured{ false }; // ほかの画面がキーボードを使っている
};
