#pragma once
#include "../../Math/Vector/Vector2Int.h"
#include "../../Math/Vector/Vector4.h"

// HLSLの読み直しの内部で使う定数

constexpr const char* SHADER_RELOAD_WINDOW_NAME{ "Shader" }; // 見張っているShaderのWindowの名前
inline const Vector2Int SHADER_RELOAD_WINDOW_SIZE{ 720, 320 }; // Windowを初めて出す時の大きさ
constexpr int SHADER_RELOAD_WAIT_FRAME{ 10 }; // 書き換えに気付いてからコンパイルを始めるまでのフレーム数 エディタが書き終わるのを待つ
inline const Vector4 SHADER_RELOAD_ERROR_COLOR{ 1.0f, 0.4f, 0.4f, 1.0f }; // 失敗した理由の文字の色
