#pragma once
#include <cstddef>
#include "../Math/TSMath.h"

// カーブの編集の内部だけで使う定数を定義する

constexpr const char* CURVE_WINDOW_ID{ "###TSLibCurveEditor" }; // カーブの窓を見分ける印 見出しの文字が変わっても同じ窓になる
constexpr float CURVE_WINDOW_WIDTH{ 720.0f }; // 窓の最初の幅(ピクセル)
constexpr float CURVE_WINDOW_HEIGHT{ 460.0f }; // 窓の最初の高さ(ピクセル)
constexpr float CURVE_CANVAS_MIN_SIZE{ 80.0f }; // 線を描く場所の最小の幅と高さ(ピクセル)
constexpr float CURVE_NUMBER_MIN_WIDTH{ 50.0f }; // 数の欄の最小の幅(ピクセル)
constexpr float CURVE_NUMBER_SPEED{ 0.002f }; // 数の欄を1ピクセル引いた時に変わる量 映っている範囲に対する割合
constexpr const char* CURVE_NUMBER_FORMAT{ "%.6g" }; // 数の欄の書式

constexpr float CURVE_KEY_RADIUS{ 5.0f }; // キーの点の半径(ピクセル)
constexpr float CURVE_HANDLE_RADIUS{ 4.0f }; // 傾きの取っ手の点の半径(ピクセル)
constexpr float CURVE_HANDLE_LENGTH{ 50.0f }; // キーから取っ手までの長さ(ピクセル)
constexpr float CURVE_HANDLE_MIN_WIDTH{ 0.5f }; // 取っ手を引いた時の横の差の最小(ピクセル) 真上へ引いても傾きを有限にする
constexpr float CURVE_HIT_RADIUS{ 9.0f }; // キーや取っ手を押したとみなす距離(ピクセル)
constexpr float CURVE_DRAG_THRESHOLD{ 2.0f }; // 引いたとみなすまでの距離(ピクセル) 押しただけで値がずれないようにする
constexpr float CURVE_LINE_THICKNESS{ 2.0f }; // 線の太さ(ピクセル)
constexpr float CURVE_LINE_STEP{ 2.0f }; // 線を計算する横の間隔(ピクセル)
constexpr float CURVE_PREVIEW_STEP{ 4.0f }; // 欄の小さな線を計算する横の間隔(ピクセル)

constexpr float CURVE_GRID_MIN_SPACING{ 60.0f }; // 目盛りの線の最小の間隔(ピクセル)
constexpr int CURVE_GRID_MAX_LINES{ 200 }; // 1方向に引く線の上限
constexpr float CURVE_LABEL_MARGIN{ 4.0f }; // 目盛りの数と端のすき間(ピクセル)

constexpr float CURVE_ZOOM_STEP{ 1.15f }; // ホイール1つで広がる倍率
constexpr double CURVE_FIT_MARGIN{ 0.1 }; // 全体を映す時に外側へ足す割合
constexpr int CURVE_FIT_SAMPLE_COUNT{ 32 }; // 全体を映す時に線の高さを調べる回数
constexpr double CURVE_RANGE_MIN{ 1.0e-5 }; // 映す範囲の最小
constexpr double CURVE_RANGE_MIN_RATIO{ 1.0e-5 }; // 映す範囲の最小 映している数の大きさに対する割合 floatの細かさより狭くしない
constexpr double CURVE_RANGE_MAX{ 1.0e40 }; // 映す範囲の最大 floatの端から端までが入る大きさ
constexpr float CURVE_SCREEN_LIMIT{ 1.0e5f }; // 画面の位置の上限(ピクセル) 遠すぎる点で頂点が壊れないようにする
constexpr double CURVE_PASS_TOLERANCE{ 1.0e-3 }; // 線がキーを通っているとみなす差 値の大きさに対する割合
constexpr std::size_t CURVE_HISTORY_CAPACITY{ 64 }; // 溜める形の数の上限

constexpr Vector4 CURVE_BACK_COLOR{ 0.10f, 0.10f, 0.11f, 1.0f }; // 描く場所の色
constexpr Vector4 CURVE_GRID_COLOR{ 1.0f, 1.0f, 1.0f, 0.10f }; // 目盛りの線の色
constexpr Vector4 CURVE_AXIS_COLOR{ 1.0f, 1.0f, 1.0f, 0.32f }; // 0の線の色
constexpr Vector4 CURVE_LABEL_COLOR{ 1.0f, 1.0f, 1.0f, 0.55f }; // 目盛りの数の色
constexpr Vector4 CURVE_LINE_COLOR{ 0.30f, 0.90f, 0.35f, 1.0f }; // カーブの線の色
constexpr Vector4 CURVE_HOLD_COLOR{ 0.30f, 0.90f, 0.35f, 0.35f }; // 端より外の値が変わらない所の線の色
constexpr Vector4 CURVE_KEY_COLOR{ 0.85f, 0.85f, 0.85f, 1.0f }; // キーの色
constexpr Vector4 CURVE_SELECTED_COLOR{ 1.0f, 0.75f, 0.20f, 1.0f }; // 選んだキーと編集中の欄の枠の色
constexpr Vector4 CURVE_HANDLE_COLOR{ 0.60f, 0.75f, 1.0f, 1.0f }; // 傾きの取っ手の色
constexpr Vector4 CURVE_NOTICE_COLOR{ 1.0f, 0.85f, 0.30f, 1.0f }; // お知らせの文字の色
