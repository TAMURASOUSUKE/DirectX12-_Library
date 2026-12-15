#pragma once
#include <cstdint>
#include <string>
#include <variant>
#include <vector>
#include "../Math/TSMath.h"

// Blackboardの内部だけで使う型を定義(ユーザーに公開しない)

// BBにおける値
using BlackboardValue = std::variant<bool, float, Vector3>; 

// キーの名前と初期値の並び
struct BlackboardLayoutData
{
	std::vector<std::string> keyNames{}; // キーの名前
	std::vector<BlackboardValue> defaultValues{}; // キーの初期値
	int useCount{ 0 }; // この並びを使っているものの数
};

// Blackboard一つ分のデータ
struct BlackboardData
{
	int layout{ -1 }; // 使っている並びの番号
	std::vector<BlackboardValue> values{}; // 今の値
	std::vector<std::uint64_t> changedAt{}; // キーごと最後に書き換えられた時のchangeCount
	std::uint64_t changeCount{ 0 }; // 値が書き換えられた回数の合計
	int useCount{ 0 }; // このBBを使っている個体の数
};

struct BlackboardSlot
{
	BlackboardData data{}; // Blackboardのデータ
	uint32_t generation{ 0 }; // 古いハンドルを見分ける世代
};
