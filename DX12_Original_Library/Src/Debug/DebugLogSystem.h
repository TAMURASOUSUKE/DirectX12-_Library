#pragma once
#include <string>
#include <vector>
#include "DebugInternalConstant.h"
#include "DebugInternalType.h"

// ログを溜めて開発用の画面へ出すクラス 1つのスレッドから使う前提
class DebugLogSystem
{
public:
	// シングルトン化
	static DebugLogSystem& Instance();

	// ログを1件溜める
	void Add(DebugLogLevel _level, const char* _file, int _line, const std::string& _message);
	// 溜めたログを全部消す
	void Clear();

private:
	std::vector<DebugLogEntry> entries{}; // 溜めたログ 上限まで入ったら輪にして使う
	std::size_t head{ 0 }; // 一番古いログの位置
	std::uint64_t lastNumber{ 0 }; // 最後に付けた通し番号
	std::vector<std::string> categories{ "全部" }; // 出てきた分類の名前 0番は絞り込まない
	bool isDirty{ true }; // 一覧を作り直す必要があるか
};
