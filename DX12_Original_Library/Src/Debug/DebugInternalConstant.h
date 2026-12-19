#pragma once
#include <cstddef>

// デバッグ機能の内部だけで使う定数を定義する

constexpr std::size_t DEBUG_LOG_CAPACITY{ 1000 }; // 溜めるログの上限 超えたら古い物から消す
constexpr std::size_t DEBUG_LOG_LEVEL_COUNT{ 3 }; // ログの種類の数
constexpr const char* DEBUG_LOG_LEVEL_NAMES[DEBUG_LOG_LEVEL_COUNT]{ "Info", "Warning", "Error" }; // 種類の名前 DebugLogLevelの順
constexpr const char* DEBUG_LOG_WINDOW_NAME{ "Console" }; // ログを出すWindowの名前
constexpr float DEBUG_LOG_DETAIL_HEIGHT{ 150.0f }; // 選んだログの全文のために表の下に残す高さ
constexpr const char* DEBUG_PROFILER_WINDOW_NAME{ "Profiler" }; // 計測を出すWindowの名前
constexpr std::size_t DEBUG_PROFILER_HISTORY_COUNT{ 240 }; // 履歴に残す値の数 60FPSで4秒分
