#pragma once

// 値の調整機能の内部で使う定数

constexpr const char* PARAM_DIRECTORY{ "Param/" }; // 種類ごとのファイルを置くフォルダ
constexpr const char* PARAM_EXTENSION{ ".json" }; // 種類ごとのファイルの拡張子
constexpr const char* PARAM_WINDOW_NAME{ "Param" }; // 調整用のWindowの名前
constexpr float PARAM_RELOAD_INTERVAL{ 0.5f }; // ファイルの更新時刻を見に行く間隔 秒
