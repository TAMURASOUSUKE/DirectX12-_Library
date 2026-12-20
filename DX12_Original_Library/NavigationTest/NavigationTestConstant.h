#pragma once
#include "../Src/Math/TSMath.h"

// NavMeshのテストで使う定数 体の大きさと速さはWingScarのPlayerとGargoyleに合わせる

constexpr float WORLD_HALF_SIZE{ 80.0f }; // 地面の1辺の半分
constexpr float WORLD_FLOOR{ -10.0f }; // 飛べる範囲の下の端
constexpr float WORLD_CEILING{ 80.0f }; // 飛べる範囲の上の端

constexpr float PLAYER_RADIUS{ 0.2f }; // Playerのカプセルの半径
constexpr float PLAYER_HEIGHT{ 1.0f }; // Playerのカプセルの高さ
constexpr float PLAYER_WALK_SPEED{ 7.0f }; // Playerが歩く速さ
constexpr float PLAYER_FLY_SPEED{ 24.0f }; // Playerが飛ぶ速さ

constexpr float AGENT_RADIUS{ 0.5f }; // 敵のカプセルの半径
constexpr float AGENT_HEIGHT{ 2.0f }; // 敵のカプセルの高さ
constexpr float AGENT_AIR_RADIUS{ 1.2f }; // 敵が飛ぶ時の半径 翼を広げた幅の半分
constexpr float AGENT_STEP_HEIGHT{ 0.4f }; // 敵が登れる段の高さ
constexpr float AGENT_WALK_SPEED{ 5.0f }; // 敵が歩く速さ
constexpr float AGENT_FLY_SPEED{ 14.0f }; // 敵が飛ぶ速さ
constexpr float AGENT_ACCELERATION{ 20.0f }; // 敵が1秒で変えられる速さ
constexpr float AGENT_PATROL_ARRIVE_DISTANCE{ 0.5f }; // Waypointに着いたとみなす距離
constexpr float AGENT_REPLAN_DISTANCE{ 0.5f }; // Playerがこれだけ動いたら経路を探し直す
constexpr float AGENT_CHASE_DISTANCE{ 1.8f }; // Playerへこの距離まで近づいたら止まる
constexpr float AGENT_FIND_DISTANCE{ 15.0f }; // Playerを見つける距離の最初の値
constexpr float AGENT_LOST_RATE{ 1.5f }; // 見つけたPlayerを見失う距離 見つける距離の何倍か
constexpr float AGENT_FLY_TARGET_HEIGHT{ 3.0f }; // Playerが地面からこれより高ければ飛んで追う
constexpr float AGENT_LANDING_DISTANCE{ 2.5f }; // Playerの近くへ降りる時に空けたい距離
constexpr float AGENT_LANDING_MAX_DISTANCE{ 5.0f }; // Playerの近くへ降りる時に離れてよい距離

constexpr float GRAVITY_ACCELERATION{ 20.0f }; // 重力の加速度
constexpr float FALL_SPEED_LIMIT{ 40.0f }; // 落ちる速さの上限
constexpr float GROUND_SEARCH_OFFSET{ 1.0f }; // 足元より少し上から地面を探す
constexpr float GROUND_SEARCH_DISTANCE{ 200.0f }; // 真下の地面を探す距離
