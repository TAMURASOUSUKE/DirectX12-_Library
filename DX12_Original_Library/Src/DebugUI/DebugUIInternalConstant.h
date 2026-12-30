#pragma once
#include <dxgiformat.h>
// DebugUIの内部だけで使う定数を定義する

constexpr const char* DEBUG_UI_FONT_PATH{ "C:/Windows/Fonts/UDDigiKyokashoN-R.ttc" }; // 日本語を出すためのフォント
constexpr float DEBUG_UI_FONT_SIZE{ 18.0f }; // 文字の大きさ(ピクセル)
constexpr const char* DEBUG_UI_DOCK_SPACE_NAME{ "TSLibDockSpace" }; // windowを並べる台の名前
constexpr float DEBUG_UI_CLEAR_COLOR[4]{ 0.0f, 0.0f, 0.0f, 1.0f }; // windowを並べる台の色
constexpr const char* GAME_VIEW_WINDOW_NAME{ "Game" }; // ゲームの絵を貼るWindowの名前
constexpr DXGI_FORMAT GAME_VIEW_RESOURCE_FORMAT{ DXGI_FORMAT_R8G8B8A8_TYPELESS }; // 書く時と読む時で形式を変えるための入れ物の形式
constexpr DXGI_FORMAT GAME_VIEW_RTV_FORMAT{ DXGI_FORMAT_R8G8B8A8_UNORM_SRGB }; // ゲームが描く時の形式 バックバッファのRTVと同じ
constexpr DXGI_FORMAT GAME_VIEW_SRV_FORMAT{ DXGI_FORMAT_R8G8B8A8_UNORM }; // ImGuiが読む時の形式 色変換をしない
constexpr float GAME_VIEW_CLEAR_COLOR[4]{ 0.0f, 0.0f, 0.0f, 1.0f }; // テクスチャを消す時の色
constexpr int DEBUG_UI_CHAR_BUFFER_SIZE{ 2 }; // 1文字と終わりの印を入れる置き場の大きさ
constexpr float DEBUG_UI_EDIT_FLOAT_SPEED{ 0.01f }; // 小数の欄を1ピクセル引いた時に変わる量
constexpr float DEBUG_UI_LABEL_WIDTH_RATE{ 0.4f }; // 欄の名前を左に並べる時に名前が使うWindowの幅の割合
constexpr float DEBUG_UI_THUMBNAIL_SIZE{ 44.0f }; // 画像つきの欄で出す小さな画像の一辺(ピクセル)
constexpr float DEBUG_UI_THUMBNAIL_LARGE_SIZE{ 256.0f }; // 小さな画像に重ねた時に出す大きな画像の一辺(ピクセル)
constexpr float DEBUG_UI_PLOT_HEIGHT{ 40.0f }; // 折れ線の高さ(ピクセル)
