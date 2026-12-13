#pragma once
#include "HandlePassKey.h"

// ビヘイビアツリーを実行する個体1体を指すハンドル
class BehaviorTreeAgentHandle
{
public:
	BehaviorTreeAgentHandle() = default;
	BehaviorTreeAgentHandle(PassKey _key, int _value) : value{ _value } {}

	// 内部システムだけが生値を取得する
	int GetRaw(PassKey _key) const { return value; }

	bool operator==(BehaviorTreeAgentHandle _other) const { return value == _other.value; }
	bool operator!=(BehaviorTreeAgentHandle _other) const { return value != _other.value; }

	bool IsValid() const { return value >= 0; }

private:
	int value{ -1 };
};
