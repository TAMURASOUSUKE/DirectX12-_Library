#pragma once
#include <cstddef>

// 演出の機能の内部で使う定数

constexpr std::size_t MAX_VFX_LAYER_COUNT{ 16 }; // 演出1つが持てる層の上限
constexpr std::size_t MAX_VFX_EFFECT_PLAY_COUNT{ 256 }; // 全部の演出を合わせた同時再生の上限
constexpr float MIN_VFX_LAYER_DURATION{ 0.01f }; // 層を続ける秒数の最短 ファイルに0以下を書かれても割り算と登録を止めない
constexpr float VFX_REBUILD_WAIT{ 0.3f }; // 枠を作り直す値が変わってから 動きが止まるのを待つ秒数
constexpr const char* VFX_EFFECT_DIRECTORY{ "VFX/" }; // 演出ごとのフォルダを置く場所 Paramのフォルダの中
constexpr const char* VFX_EFFECT_FILE_NAME{ "Effect" }; // 演出そのものの値のファイルの名前
constexpr const char* VFX_LAYER_FILE_NAME{ "Layer" }; // 全部の種類の層が持つ値のファイルの名前 前に層の番号が付く
