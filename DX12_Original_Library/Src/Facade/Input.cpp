#include"../Debug/DebugLogs.h"
#include "../Input/KeyboardInput.h"
#include "../Input/MouseInput.h"
#include "../Input/GamePadInput.h"
#include "../Input/ActionInput.h"
#include "../Input/AxisInput.h"
#include "../Input/InputMethodTracker.h"
#include "InputInternal.h"
#include "Input.h"

namespace
{
	KeyboardInput keyboard{}; // キーボード入力クラス
	MouseInput mouse{}; // マウス入力クラス
	GamePadInput gamePad{}; // ゲームパッド入力クラス
	AxisInput axisInput{}; // 抽象化Axis入力クラス
	ActionInput actionInput{}; // 抽象化ボタン入力クラス
	InputMethodTracker inputMethodTracker{}; // 入力状態追跡クラス
}

bool InputInternal::Initialize(HWND _hwnd)
{
	DEBUG_ASSERT(_hwnd != nullptr && "InputInternalでnull状態のHWNDが渡されました\n");
	if (_hwnd != nullptr)
	{
		mouse.Setup(_hwnd);
		return true;
	}
	return false;
}

void InputInternal::Finish()
{

}

void InputInternal::BeginFrame(float _unscaledDeltaTime)
{
	keyboard.Update(); // キーボードの入力更新
	mouse.Update(); // マウスの更新
	gamePad.Update(); // ゲームパッドの入力更新
	bool isKeyboardMouse{ keyboard.IsInputActiveThisFrame() || mouse.IsInputActiveThisFrame() }; // マウス若しくはキーボードが押されているか
	inputMethodTracker.Update(isKeyboardMouse, gamePad.IsInputActiveThisFrame()); // 状態追跡

	actionInput.Update(keyboard, mouse, gamePad); // 抽象化の入力更新
	axisInput.Update(keyboard, mouse, gamePad, inputMethodTracker.GetCurrentInputMethod(), _unscaledDeltaTime); // Axisの更新 タイムスケールに依存しない入力であるべきなためUnscaled
}

void InputInternal::EndFrame()
{
	
}


// 抽象化
void Input::Detail::SetupActionImpl(int _count)
{
	actionInput.SetupActionCount(_count);
}

bool Input::Detail::AddActionBindingImpl(int _action, Binding _binding)
{
	return actionInput.AddActionBinding(_action, _binding);
}

bool Input::Detail::IsActionPressImpl(int _action)
{
	return actionInput.IsPress(_action);
}

bool Input::Detail::IsActionPushedImpl(int _action)
{
	return actionInput.IsPushed(_action);
}

bool Input::Detail::IsActionReleasedImpl(int _action)
{
	return actionInput.IsReleased(_action);
}

void Input::Detail::SetupAxesImpl(int _count)
{
	axisInput.SetupAxisCount(_count);
}

void Input::Detail::SetAxisModeImpl(int  _axis, AxisMode _mode)
{
	axisInput.SetAxisMode(_axis, _mode);
}

bool Input::Detail::AddAxisBindingImpl(int _axis, AxisBinding _binding)
{
	return axisInput.AddAxisBinding(_axis, _binding);
}

Vector2 Input::Detail::GetAxisValueImpl(int  _axis)
{
	return axisInput.GetValue(_axis);
}

InputMethod Input::GetInputMethod()
{
	return inputMethodTracker.GetCurrentInputMethod();
}

// キーボード限定

bool Input::IsKeyPress(KeyCode::Button _key)
{
	return keyboard.IsPress(static_cast<int>(_key));
}

bool Input::IsKeyPushed(KeyCode::Button _key)
{
	return keyboard.IsPushed(static_cast<int>(_key));
}

bool Input::IsKeyReleased(KeyCode::Button _key)
{
	return keyboard.IsReleased(static_cast<int>(_key));
}

// マウス限定

bool Input::IsMousePress(MouseCode::Click _click)
{
	return mouse.IsPress(static_cast<int>(_click));
}

bool Input::IsMousePushed(MouseCode::Click _click)
{
	return mouse.IsPushed(static_cast<int>(_click));
}

bool Input::IsMouseReleased(MouseCode::Click _click)
{
	return mouse.IsReleased(static_cast<int>(_click));
}

int Input::GetMouseWheelValue()
{
	return mouse.GetWheelValue();
}

int Input::GetMouseWheelNotchValue()
{
	return mouse.GetWheelNotchValue();
}

Vector2Int Input::GetMousePoint()
{
	return mouse.GetCursorPoint();
}

Vector2Int Input::GetMouseDelta()
{
	return mouse.GetCursorDelta();
}

void InputInternal::AddMouseWheelDelta(short _delta)
{
	mouse.AddWheelDelta(_delta);
}

bool InputInternal::ResetMouseCursorTracking()
{
	return mouse.ResetCursorTracking();
}

void InputInternal::SetCaptured(bool _isMouseCaptured, bool _isKeyboardCaptured)
{
	mouse.SetCaptured(_isMouseCaptured);
	keyboard.SetCaptured(_isKeyboardCaptured);
}

void InputInternal::SetMouseView(const Vector2Int& _position, const Vector2Int& _size, const Vector2Int& _clientSize)
{
	mouse.SetView(_position, _size, _clientSize);
}

// パッド限定

bool Input::IsPadPress(PadCode::Button _key)
{
	return gamePad.IsPress(static_cast<int>(_key));
}

bool Input::IsPadPress(PadCode::Trigger _trigger)
{
	return gamePad.IsPress(_trigger);
}

bool Input::IsPadPushed(PadCode::Button _key)
{
	return gamePad.IsPushed(static_cast<int>(_key));
}

bool Input::IsPadPushed(PadCode::Trigger _trigger)
{
	return gamePad.IsPushed(_trigger);
}

bool Input::IsPadReleased(PadCode::Button _key)
{
	return gamePad.IsReleased(static_cast<int>(_key));
}

bool Input::IsPadReleased(PadCode::Trigger _trigger)
{
	return gamePad.IsReleased(_trigger);
}

float Input::GetPadTriggerValue(PadCode::Trigger _trigger)
{
	return gamePad.GetTriggerValue(_trigger);
}

Vector2 Input::GetPadStickValue(PadCode::Stick _stick, bool _isInverseY)
{
	return gamePad.GetStickValue(_stick, _isInverseY);
}
