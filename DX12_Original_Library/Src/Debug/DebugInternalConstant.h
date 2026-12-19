#pragma once
#include <cstddef>

// ログの内部だけで使う定数を定義する

constexpr std::size_t DEBUG_LOG_CAPACITY{ 1000 }; // 溜めるログの上限 超えたら古い物から消す
constexpr std::size_t DEBUG_LOG_LEVEL_COUNT{ 3 }; // ログの種類の数
constexpr const char* DEBUG_LOG_LEVEL_NAMES[DEBUG_LOG_LEVEL_COUNT]{ "Info", "Warning", "Error" }; // 種類の名前 DebugLogLevelの順
