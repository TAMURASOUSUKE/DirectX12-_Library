#pragma once

// 演出を編集する画面の内部で使う定数

constexpr const char* VFX_EDITOR_NAME{ "VFXEditor" }; // 3つのWindowの最初の並びの名前
constexpr const char* VFX_HIERARCHY_WINDOW_NAME{ "VFX Hierarchy" }; // 演出と層の並びのWindowの名前
constexpr const char* VFX_INSPECTOR_WINDOW_NAME{ "VFX Inspector" }; // 選んだ物の値のWindowの名前
constexpr const char* VFX_PREVIEW_WINDOW_NAME{ "VFX Preview" }; // 見本の再生のWindowの名前
constexpr int VFX_EDITOR_WIDTH{ 900 }; // 最初の並びの幅
constexpr int VFX_EDITOR_HEIGHT{ 640 }; // 最初の並びの高さ
constexpr float VFX_PREVIEW_RATIO{ 0.2f }; // 上の端のPreviewの割合
constexpr float VFX_HIERARCHY_RATIO{ 0.4f }; // 左の端のHierarchyの割合
constexpr float VFX_PREVIEW_FRAME_TIME{ 1.0f / 60.0f }; // 見本のコマ送り1つで進む秒数 遅くする時もこの長さのコマで進める
constexpr float VFX_PREVIEW_SPEEDS[4]{ 0.1f, 0.25f, 0.5f, 1.0f }; // ボタンで選べる見本の速さ
constexpr float VFX_PREVIEW_SPEED_MIN{ 0.01f }; // 見本の一番遅い速さ 止める時は一時停止を使う
constexpr float VFX_PREVIEW_SPEED_MAX{ 1.0f }; // 見本の一番速い速さ
constexpr float VFX_WARNING_COLOR[4]{ 1.0f, 0.8f, 0.2f, 1.0f }; // 注意の文字の色
constexpr float VFX_NOTE_COLOR[4]{ 0.7f, 0.7f, 0.7f, 1.0f }; // 補足の文字の色
constexpr float VFX_ERROR_COLOR[4]{ 1.0f, 0.4f, 0.4f, 1.0f }; // 出ない理由の文字の色
