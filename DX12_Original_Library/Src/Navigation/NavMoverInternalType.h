#pragma once
#include <cstdint>
#include <vector>
#include "NavigationType.h"

// 経路に沿って動く体の内部だけで使う型を定義(ユーザーに公開しない)

// 動く体1つ分のデータ
struct NavMoverData
{
	std::vector<NavWaypoint> waypoints{}; // 巡回で順に回る点
	NavMoverDesc desc{}; // 設定
	NavPath path{}; // 進んでいる経路(飛ぶ段階の点は体の中心 歩く段階の点は足元)
	NavLink link{}; // 使うことにした離着陸の点
	NavMoverState state{}; // ゲームへ返す状態
	Vector3 position{ Vector3::Zero }; // ゲームから渡された足元の位置
	Vector3 velocity{ Vector3::Zero }; // ゲームから渡された今の速度
	Vector3 goal{ Vector3::Zero }; // 目的地(足元)
	Vector3 plannedGoal{ Vector3::Zero }; // 経路を探した時の目的地
	float linkRange{ 0.0f }; // 離着陸の点を探す範囲
	float waitTimer{ 0.0f }; // 巡回の点に着いてから待った秒数
	int nextPoint{ 0 }; // 次に向かう経路の点の番号
	int nextWaypoint{ 0 }; // 次に向かう巡回の点の番号(追いかけている間も残す)
	int skippedCount{ 0 }; // 道が無くて続けて飛ばした点の数
	NavMoveMode mode{ NavMoveMode::Walk }; // 目的地までの移動のしかた
	bool hasGoal{ false }; // 目的地があるか
	bool isFlying{ false }; // 空にいるか
	bool isPlanNeeded{ false }; // 経路を探す順番を待っているか
	bool isSearching{ false }; // 経路を探している途中か
	bool isRoute{ false }; // 決まった道筋を進んでいるか
	bool isRouteLoop{ false }; // 道筋の最後まで行ったら最初へ戻るか
	bool isPatrolling{ false }; // 巡回しているか
	bool isPatrolLoop{ false }; // 最後の点の次に最初の点へ戻るか
};

struct NavMoverSlot
{
	NavMoverData data{}; // 動く体のデータ
	uint32_t generation{ 0 }; // 古いハンドルを見分ける世代
	bool isUsed{ false }; // 使っている席か
};

// 避ける相手1つ分の情報
struct NavNeighbor
{
	Vector3 offset{ Vector3::Zero }; // 自分から見た相手の位置(歩く時は高さを0にする)
	Vector3 velocity{ Vector3::Zero }; // 相手の速度
	float radius{ 0.0f }; // 自分と相手の半径の合計
	float horizon{ 0.0f }; // この相手とのぶつかりを何秒先まで見るか
	bool isReciprocal{ true }; // 相手も避けてくれるか
};

// 避ける速度を選ぶための条件
struct NavAvoidanceDesc
{
	Vector3 desired{ Vector3::Zero }; // 経路に沿って進みたい速度
	Vector3 current{ Vector3::Zero }; // 今の速度
	float speed{ 0.0f }; // 出せる速さの上限
	float horizon{ 0.0f }; // 何秒先までのぶつかりを見るか
	bool isFlying{ false }; // 上下にも避けられるか
};

// 点数を付けた速度
struct NavVelocityCandidate
{
	Vector3 velocity{ Vector3::Zero }; // 速度
	float score{ 0.0f }; // 小さいほどよい
};
