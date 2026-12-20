#pragma once
#include "HandlePassKey.h"

// 読み込んだビヘイビアツリー1本を指すハンドル
class BehaviorTreeHandle
{
public:
	BehaviorTreeHandle() = default;
	BehaviorTreeHandle(PassKey _key, int _value) : value{ _value } {}

	// 内部システムだけが生値を取得する
	int GetRaw(PassKey _key) const { return value; }

	bool operator==(BehaviorTreeHandle _other) const { return value == _other.value; }
	bool operator!=(BehaviorTreeHandle _other) const { return value != _other.value; }

	bool IsValid() const { return value >= 0; }

private:
	int value{ -1 };
};
