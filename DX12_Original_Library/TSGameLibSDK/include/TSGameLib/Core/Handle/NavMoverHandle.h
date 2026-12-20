#pragma once
#include "HandlePassKey.h"

// 経路に沿って動く体1つを指すハンドル
class NavMoverHandle
{
public:
	NavMoverHandle() = default;
	NavMoverHandle(PassKey _key, int _value) : value{ _value } {}

	// 内部システムだけが生値を取得する
	int GetRaw(PassKey _key) const { return value; }

	bool operator==(NavMoverHandle _other) const { return value == _other.value; }
	bool operator!=(NavMoverHandle _other) const { return value != _other.value; }

	bool IsValid() const { return value >= 0; }

private:
	int value{ -1 };
};
