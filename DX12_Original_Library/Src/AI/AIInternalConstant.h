#pragma once
#include <cstddef>

// AIの内部だけで使う定数を定義(ユーザーに公開しない)

constexpr int MAX_BLACKBOARD_COUNT{ 2048 }; // 登録できるBBの上限
constexpr int MAX_BEHAVIOR_TREE_COUNT{ 64 }; // 登録できる木の上限
constexpr int MAX_BEHAVIOR_AGENT_COUNT{ 1024 }; // 登録できる個体の上限
constexpr int MAX_BEHAVIOR_ACTION_COUNT{ 256 }; // 登録できる行動の上限
constexpr int MAX_BEHAVIOR_DEPTH{ 32 }; // 木の入れ子の上限
constexpr std::size_t BLACKBOARD_BOOL_INDEX{ 0 }; // BlackboardValueの並びの中のboolの番号
constexpr std::size_t BLACKBOARD_FLOAT_INDEX{ 1 }; // BlackboardValueの並びの中のfloatの番号
constexpr std::size_t BLACKBOARD_VECTOR3_INDEX{ 2 }; // BlackboardValueの並びの中のVector3の番号
constexpr const char* BEHAVIOR_TREE_WINDOW_NAME{ "Behavior Tree" }; // 木とBBを出すWindowの名前
