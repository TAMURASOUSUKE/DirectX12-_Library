#pragma once
#include <string>
#include <vector>
#include "DebugInternalConstant.h"
#include "DebugInternalType.h"

class DebugUISystem;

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

	// ログのWindowを出す
	void Draw(DebugUISystem& _debugUI);

private:
	// 絞り込みに合うログを画面の行にする
	void Collect();
	// 画面の1行を出す
	void DrawRow(DebugUISystem& _debugUI, const DebugLogGroup& _group);

private:
	std::vector<DebugLogEntry> entries{}; // 溜めたログ 上限まで入ったら輪にして使う
	std::vector<DebugLogGroup> groups{}; // 画面に出す行
	std::vector<std::string> categories{ "全部" }; // 出てきた分類の名前 0番は絞り込まない
	std::size_t levelCounts[DEBUG_LOG_LEVEL_COUNT]{}; // 種類ごとの件数
	bool isLevelVisible[DEBUG_LOG_LEVEL_COUNT]{ true, true, true }; // 種類ごとに出すか
	DebugLogEntry selected{}; // 選んだログの写し あふれて消えても全文を読める 番号が0なら未選択
	std::string filter{}; // 検索の文字
	std::size_t head{ 0 }; // 一番古いログの位置
	std::uint64_t lastNumber{ 0 }; // 最後に付けた通し番号
	int category{ 0 }; // 選んでいる分類の番号
	bool isCollapsed{ true }; // 同じログを1行にまとめるか
	bool isFollowing{ true }; // 自動で一番下まで送るか
	bool isDirty{ true }; // 一覧を作り直す必要があるか
};
