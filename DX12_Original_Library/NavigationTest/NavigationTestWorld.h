#pragma once
#include <memory>
#include <vector>
#include "NavigationTestAgent.h"
#include "NavigationTestScene.h"

// 敵の並びの番号 確かめる時にどの敵を見るかを指す
enum class TestAgentID
{
	Ground, // 地上の巡回
	Air, // 空中の巡回
	Mixed, // 離陸と着地をまぜた巡回
	Unreachable, // 道が無いWaypointがある巡回
	Wait, // 近いWaypointで待つ巡回
	AllUnreachable, // 全部のWaypointに道が無い巡回
	Once, // 最後のWaypointで止まる巡回
	CrossStart, // ここから後ろはすれ違う敵
};

// 場面と敵とPlayerをまとめて持ち 1回の固定更新を進める
class NavigationTestWorld
{
public:
	NavigationTestWorld() = default;
	~NavigationTestWorld() = default;

	// 場面を作って敵を並べる
	bool Initialize();

	// 作った物を片付ける
	void Finish();

	// 敵を全部作り直して最初の位置へ戻す
	bool Reset();

	// 1回の固定更新を進める
	void FixedUpdate(float _deltaTime);

	// 場面と敵とPlayerを描く
	void Draw(const Vector3& _center, bool _isPathVisible, bool _isMeshVisible, bool _isAirVisible);

	// Playerを動かす _moveは進みたい速度
	void MovePlayer(const Vector3& _move, float _deltaTime, bool _isFlying);

	// Playerを指定した足元の位置へ移す
	void SetPlayerPosition(const Vector3& _position);

	const Vector3& GetPlayerPosition() const { return playerPosition; }
	const NavigationTestScene& GetScene() const { return scene; }
	const std::vector<std::unique_ptr<NavigationTestAgent>>& GetAgents() const { return agents; }
	float GetMoverTime() const { return moverTime; }

private:
	// 敵を1体足す
	bool AddAgent(const TestAgentDesc& _desc);

	// 敵を全部片付ける
	void ClearAgents();

private:
	NavigationTestScene scene{}; // 箱の場面
	std::vector<std::unique_ptr<NavigationTestAgent>> agents{}; // 敵 ポインタを渡すので位置が動かないように1体ずつ確保する
	std::vector<NavObstacle> obstacles{}; // 避けてくれない相手(Player)
	Vector3 playerPosition{ Vector3::Zero }; // Playerの足元の位置
	Vector3 playerVelocity{ Vector3::Zero }; // Playerの速度
	BehaviorTreeHandle tree{}; // 全部の敵で使うBehavior Tree
	float playerVerticalSpeed{ 0.0f }; // Playerが落ちる速さ
	float moverTime{ 0.0f }; // 最後の更新でUpdateMoversにかかったミリ秒
};
