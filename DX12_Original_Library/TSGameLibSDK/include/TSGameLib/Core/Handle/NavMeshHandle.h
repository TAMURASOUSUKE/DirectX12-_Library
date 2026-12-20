#pragma once
#include "HandlePassKey.h"

// 歩ける面1つを指すハンドル
class NavMeshHandle
{
public:
	NavMeshHandle() = default;
	NavMeshHandle(PassKey _key, int _value) : value{ _value } {}

	// 内部システムだけが生値を取得する
	int GetRaw(PassKey _key) const { return value; }

	bool operator==(NavMeshHandle _other) const { return value == _other.value; }
	bool operator!=(NavMeshHandle _other) const { return value != _other.value; }

	bool IsValid() const { return value >= 0; }

private:
	int value{ -1 };
};
