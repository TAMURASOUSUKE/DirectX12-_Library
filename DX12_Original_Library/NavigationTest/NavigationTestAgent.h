#pragma once
#include <string>
#include <vector>
#include "NavigationTestType.h"
#include "../Src/Facade/AI.h"
#include "../Src/Facade/Param.h"
#include "../Src/Facade/Physics.h"

class NavigationTestScene;

// Waypointを巡回して Playerを見つけたら追う敵の代わり 判断はBehavior TreeとBlackboardで行う
class NavigationTestAgent
{
public:
	TS_CLASS(NavigationTestAgent)

	NavigationTestAgent() = default;
	~NavigationTestAgent() = default;

	NavigationTestAgent(const NavigationTestAgent& _other) = delete;
	NavigationTestAgent& operator=(const NavigationTestAgent& _other) = delete;

	// 行動を登録して 全部の敵で使うBehavior Treeを作る
	static BehaviorTreeHandle CreateTree();

	// 敵を作る
	bool Initialize(const TestAgentDesc& _desc, const NavigationTestScene& _scene, BehaviorTreeHandle _tree);

	// 作った物を片付ける
	void Finish();

	// 決まった速度で体を動かして 次に何をするかを決める
	void FixedUpdate(float _deltaTime, const Vector3& _playerPosition);

	// 体と 経路の線と Waypointを描く
	void Draw(bool _isPathVisible) const;

	const std::string& GetName() const { return name; }
	const std::vector<NavWaypoint>& GetWaypoints() const { return waypoints; }
	const Vector3& GetPosition() const { return position; }
	const Vector3& GetVelocity() const { return velocity; }
	const NavMoverState& GetState() const { return state; }
	const NavPath& GetPath() const { return path; }
	float GetFindDistance() const { return findDistance; }
	TestBehavior GetBehavior() const { return behavior; }
	bool IsBlocked() const { return isBlocked; }

private:
	// 行動 Waypointを順に回る
	BehaviorStatus Patrol(const BehaviorActionContext& _context);

	// 行動 Playerを追う
	BehaviorStatus Chase(const BehaviorActionContext& _context);

	// 箱とぶつかりながら体を動かす
	void Move(float _deltaTime);

	// Paramの画面のボタンから呼ばれる 最初のWaypointから巡回をやり直す
	void RestartPatrol();

private:
	TS_PARAM_RANGE(float, findDistance, 0.0f, 60.0f, AGENT_FIND_DISTANCE)
	TS_PARAM(bool, isLoop, true)
	TS_BUTTON(RestartPatrol)

private:
	std::vector<NavWaypoint> waypoints{}; // 順に回るWaypoint
	CharacterMoveSetting moveSetting{}; // 体を動かす時の設定
	NavMoverState state{}; // ライブラリから受け取った次の速度と段階
	NavPath path{}; // stateと同じ時に受け取った経路
	Vector4 color{ Vector4::One }; // 体の色
	Vector3 position{ Vector3::Zero }; // 足元の位置
	Vector3 velocity{ Vector3::Zero }; // 実際に動けた速度
	std::string name{}; // 画面に出す名前
	NavMeshHandle navMesh{}; // 歩ける面
	NavMoverHandle mover{}; // 経路に沿って動く体
	BehaviorAgentHandle agent{}; // Behavior Treeを実行する個体
	BlackboardHandle blackboard{}; // 個体のBlackboard
	float verticalSpeed{ 0.0f }; // 重力で落ちる縦の速さ
	int seeKey{ -1 }; // Playerが見えているかのキーの番号
	int targetKey{ -1 }; // Playerの位置のキーの番号
	int distanceKey{ -1 }; // Playerまでの距離のキーの番号
	TestBehavior behavior{ TestBehavior::None }; // 今行っている行動
	bool isPatrolStarted{ false }; // 巡回を1度でも始めたか
	bool isTakeOffNeeded{ false }; // 歩いて着けないので飛び立つか
	bool isBlocked{ false }; // 進みたいのに箱に止められたか
};
