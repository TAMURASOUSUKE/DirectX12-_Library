#pragma once
#include "HandlePassKey.h"

// 飛べる空間1つを指すハンドル
class NavAirHandle
{
public:
	NavAirHandle() = default;
	NavAirHandle(PassKey _key, int _value) : value{ _value } {}

	// 内部システムだけが生値を取得する
	int GetRaw(PassKey _key) const { return value; }

	bool operator==(NavAirHandle _other) const { return value == _other.value; }
	bool operator!=(NavAirHandle _other) const { return value != _other.value; }

	bool IsValid() const { return value >= 0; }

private:
	int value{ -1 };
};
