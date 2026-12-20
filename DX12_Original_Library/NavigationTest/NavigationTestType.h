#pragma once
#include <string>
#include <vector>
#include "NavigationTestConstant.h"
#include "../Src/Collision/Collider.h"
#include "../Src/Navigation/NavigationType.h"

// NavMeshのテストで使う型

// 場面に置く箱1つ分
struct SceneBox
{
	Box box{}; // 位置と大きさと向き
	Vector4 color{ Vector4::One }; // 表示する色
};

// 敵が今行っている行動
enum class TestBehavior
{
	None, // まだ何もしていない
	Patrol, // Waypointを順に回る
	Chase, // Playerを追う
};

// 敵1体を作るための設定
struct TestAgentDesc
{
	std::string name{}; // 画面に出す名前
	std::vector<NavWaypoint> waypoints{}; // 順に回るWaypoint
	Vector4 color{ Vector4::One }; // 表示する色
	Vector3 position{ Vector3::Zero }; // 最初の足元の位置
	float findDistance{ 0.0f }; // Playerを見つける距離 0なら見つけない
	bool isLoop{ true }; // 最後のWaypointの次に最初へ戻るか
	bool isFlying{ false }; // 空から始めるか
};

// 巡回で1つのWaypointから次へ進んだ時の記録
struct WaypointVisit
{
	int index{ -1 }; // 進む前のWaypointの番号
	float error{ 0.0f }; // 次へ進んだ時のWaypointまでの距離
	float duration{ 0.0f }; // そのWaypointへ向かい始めてから次へ進むまでの秒数
	float stayTime{ 0.0f }; // Waypointの近くに居た秒数
	float travel{ 0.0f }; // その間に動いた長さ
};

// 敵1体を見続けた記録
struct AgentRecord
{
	std::vector<WaypointVisit> visits{}; // 次のWaypointへ進んだ記録
	std::vector<Vector3> landings{}; // 着地し終えた位置
	Vector3 startPosition{ Vector3::Zero }; // 見始めた時の位置
	WaypointVisit current{}; // 今向かっているWaypointの途中の記録
	float airClearance{ 1000.0f }; // 飛んでいる時に体の中心から箱まで一番近づいた距離
	float pathClearance{ 1000.0f }; // 空の経路から箱まで一番近い距離
	float blockedTime{ 0.0f }; // 進みたいのに箱に止められた秒数
	float groundOverlap{ 0.0f }; // 歩いている時に他の敵と重なった一番深い長さ
	float airOverlap{ 0.0f }; // 飛んでいる時に他の敵と重なった一番深い長さ
	float playerOverlap{ 0.0f }; // Playerと重なった一番深い長さ
	int takeOffCount{ 0 }; // 離陸した回数
	int chaseCount{ 0 }; // 巡回から追うへ変わった回数
	int patrolCount{ 0 }; // 追うから巡回へ変わった回数
	int resumedVisitCount{ 0 }; // 最後に追った後で次のWaypointへ進んだ回数
	int pausedWaypoint{ -1 }; // 追い始める前に向かっていたWaypoint
	int resumedWaypoint{ -1 }; // 巡回へ戻った時に向かったWaypoint
	NavMoverLeg leg{ NavMoverLeg::Walk }; // 前の更新の段階
	TestBehavior behavior{ TestBehavior::None }; // 前の更新の行動
	bool isLateSwitch{ false }; // 距離が変わったのに行動が変わらなかった事があるか
};

// 確かめた結果1つ分
struct TestResult
{
	std::string name{}; // 確かめた事
	std::string detail{}; // 実際の値
	bool isPassed{ false }; // 期待どおりか
};
