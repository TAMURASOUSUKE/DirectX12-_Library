#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <array>
#include "../Math/Vector/Vector2.h"
#include "../Math/Vector/Vector4.h"
#include "DebugInternalConstant.h"
#include "DebugType.h"

// 描画を担当する分野に依頼する際のまとまりを定義する

// 文字列をどのように描画するかを表す構造体
struct DebugTextCommand
{
	std::string text{};
	Vector2 position{};
	float scale{ 1.0f };
	Vector4 color{ 1.0f, 1.0f, 1.0f, 1.0f };
};

// Consoleの1行
struct DebugLogGroup
{
	std::size_t latest{ 0 }; // 一番新しいログの置き場所
	std::size_t count{ 0 }; // まとめたログの数
};

// 1フレーム分のDebug描画命令
struct DebugOverlayFrame
{
	std::vector<DebugTextCommand> textCommands{};
};

// 溜めたログ1件
struct DebugLogEntry
{
	DebugLogLevel level{ DebugLogLevel::Info }; // 種類
	std::string message{}; // 本文 末尾の改行は落とす
	std::string place{}; // 出した場所 ファイルの名前:行
	std::string category{}; // 分類 ファイルが入っているフォルダの名前
	std::size_t hash{ 0 }; // 種類と場所と本文から作った値 同じログなら同じになる
	std::uint64_t number{ 0 }; // 通し番号 1から始まり消去しても戻らない
};

// Metric1つ分の履歴
struct DebugMetricHistory
{
	std::array<float, DEBUG_PROFILER_HISTORY_COUNT> values{}; // 提出された値 いっぱいになったら古い所から上書きする
	double latest{ 0.0 }; // 最後に提出された値
	double maximum{ 0.0 }; // 最後にリセットしてからの最大
	std::size_t nextIndex{ 0 }; // 次に書く場所
	std::size_t count{ 0 }; // 入っている数
};
