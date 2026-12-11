#pragma once
#include <cstddef>

// 物理の内部だけで使う定数を定義(ユーザーに公開しない 公開する定数はPhysicsType.hに置く)

constexpr int MAX_BODY_COUNT{ 4096 }; // 登録できるBodyの上限
constexpr int MAX_CONTACT_COUNT{ 4096 }; // 1回のStepで記録する接触の上限
constexpr int MAX_TRIANGLE_MESH_COUNT{ 1024 }; // 登録できる三角形の集まりの上限
constexpr int MAX_HEIGHT_FIELD_COUNT{ 64 }; // 登録できる高さの格子の上限
constexpr std::size_t TRIANGLE_MESH_SHAPE_INDEX{ 3 }; // Shapeの並びの中のTriangleMeshShapeの番号(shape.index()と比べる)
constexpr float GRAVITY_Y{ -9.8f };  // 重力加速度
constexpr int SOLVER_ITERATION_COUNT{ 8 }; // 速度の解決をくり返す回数
constexpr float PENETRATION_SLOP{ 0.005f }; // この深さまでは戻さない(震えを防ぐ)
constexpr float PENETRATION_CORRECTION_RATE{ 0.8f }; // 1回のStepで戻すめり込みの割合
constexpr int CHARACTER_SLIDE_COUNT{ 4 }; // キャラクターの移動で面に沿って進み直す回数の上限
constexpr int MAX_CONTACT_EVENT_COUNT{ 4096 }; // 読まれるまで溜めておく接触の通知の上限
constexpr float MORTON_CELL_COUNT{ 1024.0f }; // Morton番号で1つの軸を区切る数(10ビット)
constexpr int MORTON_BIT_COUNT{ 30 }; // Morton番号のbitの数
constexpr float SLEEP_LINEAR_SPEED{ 0.03f }; // この速度以下であれば止まっているとみなす
constexpr float SLEEP_ANGULAR_SPEED{ 0.03f }; // この角速度以下であれば止まっているとみなす
constexpr float SLEEP_TIME{ 0.5f }; // 塊の全部がこの時間止まり続けたら眠らせる(秒)
constexpr float QUERY_BOUNDS_MARGIN{ 0.01f }; // RaycastとOverlapとSweepで木へ聞く箱を広げる長さ
