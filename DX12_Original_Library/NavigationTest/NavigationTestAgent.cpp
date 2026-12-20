#include <algorithm>
#include <cstddef>
#include <cstdint>
#include "NavigationTestAgent.h"
#include "NavigationTestScene.h"
#include "../Src/Facade/TSLib.h"
#include "../Src/File/JSONParser.h" // テストの中でJSONを文字列から作るために内部の部品を直接使う

namespace
{
	// 見えていれば追い 見えていなければ巡回する abortのBothで 途中でもすぐ切り替わる
	const char* TREE_TEXT{ R"({
		"blackboard" : { "canSeeTarget" : false, "distance" : 0.0, "targetPosition" : [ 0, 0, 0 ] },
		"root" : {
			"type" : "Selector",
			"children" : [
				{
					"type" : "Action", "name" : "Chase",
					"condition" : { "key" : "canSeeTarget", "compare" : "==", "value" : true, "abort" : "Both" }
				},
				{ "type" : "Action", "name" : "Patrol" }
			]
		}
	})" };

	constexpr float BLOCKED_SPEED{ 1.0f }; // この速さより速く進みたい時だけ止められたかを見る
	constexpr float BLOCKED_RATE{ 0.5f }; // 進みたい速さの何割より遅ければ止められたとみなすか
	constexpr float WAYPOINT_RADIUS{ 0.3f }; // Waypointの印の半径
	constexpr float LINE_HEIGHT{ 0.15f }; // 歩く経路の線を床から浮かせる高さ

	const Vector4 CHASE_COLOR{ 1.0f, 0.15f, 0.1f, 1.0f }; // 追っている時の体の色
	const Vector4 PATH_COLOR{ 1.0f, 0.95f, 0.1f, 1.0f }; // 経路の線の色
	const Vector4 ROUTE_COLOR{ 0.6f, 0.6f, 0.6f, 1.0f }; // Waypointをつなぐ線の色
	const Vector4 TARGET_COLOR{ 1.0f, 1.0f, 1.0f, 1.0f }; // 今向かっているWaypointの色
}

namespace
{
	// 行動の関数へ渡された値から敵を取り出す
	NavigationTestAgent* ToAgent(const BehaviorActionContext& _context)
	{
		return reinterpret_cast<NavigationTestAgent*>(_context.userData);
	}
}

BehaviorTreeHandle NavigationTestAgent::CreateTree()
{
	AI::RegisterAction("Patrol", [](const BehaviorActionContext& _context) { return ToAgent(_context)->Patrol(_context); });
	AI::RegisterAction("Chase", [](const BehaviorActionContext& _context) { return ToAgent(_context)->Chase(_context); });

	JSONDocument document{};
	std::string error{};
	if (!JSONParser::Parse(TREE_TEXT, document, error))
	{
		DEBUG_LOG_ERROR("Behavior TreeのJSONの解析に失敗しました Reason : {}\n", error);
		return {};
	}
	return AI::CreateBehaviorTree(document);
}

bool NavigationTestAgent::Initialize(const TestAgentDesc& _desc, const NavigationTestScene& _scene, BehaviorTreeHandle _tree)
{
	name = _desc.name;
	waypoints = _desc.waypoints;
	color = _desc.color;
	position = _desc.position;
	navMesh = _scene.GetNavMesh();
	moveSetting.stepHeight = AGENT_STEP_HEIGHT;

	NavMoverDesc moverDesc{};
	moverDesc.navMesh = navMesh;
	moverDesc.airSpace = _scene.GetAirSpace();
	moverDesc.radius = AGENT_RADIUS;
	moverDesc.height = AGENT_HEIGHT;
	moverDesc.walkSpeed = AGENT_WALK_SPEED;
	moverDesc.flySpeed = AGENT_FLY_SPEED;
	moverDesc.acceleration = AGENT_ACCELERATION;
	moverDesc.arriveDistance = _desc.findDistance > 0.0f ? AGENT_CHASE_DISTANCE : AGENT_PATROL_ARRIVE_DISTANCE;
	moverDesc.replanDistance = AGENT_REPLAN_DISTANCE;
	moverDesc.isFlying = _desc.isFlying;
	mover = Navigation::CreateMover(moverDesc, position);

	agent = AI::CreateAgent(_tree, reinterpret_cast<std::uint64_t>(this));
	if (!mover.IsValid() || !agent.IsValid()) return false;
	blackboard = AI::GetAgentBlackboard(agent);
	seeKey = AI::FindBlackboardKey(blackboard, "canSeeTarget");
	targetKey = AI::FindBlackboardKey(blackboard, "targetPosition");
	distanceKey = AI::FindBlackboardKey(blackboard, "distance");

	// 保存した値が敵ごとの設定を上書きしないように 登録した後で入れる
	Param::Register(this);
	findDistance = _desc.findDistance;
	isLoop = _desc.isLoop;
	return true;
}

void NavigationTestAgent::Finish()
{
	Param::Unregister(this);
	if (agent.IsValid()) AI::DestroyAgent(agent);
	if (mover.IsValid()) Navigation::DestroyMover(mover);
}

void NavigationTestAgent::FixedUpdate(float _deltaTime, const Vector3& _playerPosition)
{
	if (!Navigation::GetMoverState(mover, state) || !Navigation::GetMoverPath(mover, path)) return;
	Move(_deltaTime);
	Navigation::SetMoverTransform(mover, position, velocity);

	// 見つける距離と見失う距離を変えて 境目で行動が何度も入れ替わらないようにする
	const float distance{ Vector3::Distance(position, _playerPosition) };
	const float seeDistance{ behavior == TestBehavior::Chase ? findDistance * AGENT_LOST_RATE : findDistance };
	AI::SetBlackboardBool(blackboard, seeKey, distance < seeDistance);
	AI::SetBlackboardFloat(blackboard, distanceKey, distance);
	AI::SetBlackboardVector3(blackboard, targetKey, _playerPosition);
	AI::UpdateAgent(agent, _deltaTime);
	AI::SetAgentDebugInfo(agent, name.c_str(), position + Vector3::Up * (AGENT_HEIGHT * 0.5f), AGENT_HEIGHT);
}

void NavigationTestAgent::Draw(bool _isPathVisible) const
{
	const Vector3 bottom{ position + Vector3::Up * AGENT_RADIUS };
	const Vector3 top{ position + Vector3::Up * (AGENT_HEIGHT - AGENT_RADIUS) };
	Gfx::DrawCapsule3D(bottom, top, AGENT_RADIUS, behavior == TestBehavior::Chase ? CHASE_COLOR : color);
	if (!_isPathVisible) return;

	// 歩く経路の点は足元 飛ぶ経路の点は体の中心なので 歩く時だけ床から浮かせる
	const Vector3 offset{ state.leg == NavMoverLeg::Walk ? Vector3::Up * LINE_HEIGHT : Vector3::Zero };
	for (std::size_t i{ 1 }; i < path.points.size(); i++)
	{
		Gfx::DrawLine3D(path.points[i - 1] + offset, path.points[i] + offset, PATH_COLOR);
	}

	for (std::size_t i{ 0 }; i < waypoints.size(); i++)
	{
		Transform transform{};
		transform.SetPosition(waypoints[i].position);
		transform.SetScale(Vector3::One * WAYPOINT_RADIUS);
		Gfx::DrawSphere3D(transform, static_cast<int>(i) == state.waypoint ? TARGET_COLOR : color);
		const bool isLast{ i + 1 == waypoints.size() };
		if (isLast && !isLoop) break;
		Gfx::DrawLine3D(waypoints[i].position, waypoints[isLast ? 0 : i + 1].position, ROUTE_COLOR);
	}
}

BehaviorStatus NavigationTestAgent::Patrol(const BehaviorActionContext& _context)
{
	// 中断された時は何もしない 向かっていたWaypointの番号はライブラリが覚えている
	if (_context.isAborted) return BehaviorStatus::Success;
	if (behavior != TestBehavior::Patrol)
	{
		if (isPatrolStarted) Navigation::ResumeMoverWaypoints(mover);
		else Navigation::SetMoverWaypoints(mover, waypoints, isLoop);
		isPatrolStarted = true;
		isTakeOffNeeded = false;
	}
	behavior = TestBehavior::Patrol;
	return BehaviorStatus::Running;
}

BehaviorStatus NavigationTestAgent::Chase(const BehaviorActionContext& _context)
{
	if (_context.isAborted) return BehaviorStatus::Success;
	behavior = TestBehavior::Chase;

	Vector3 target{ Vector3::Zero };
	AI::GetBlackboardVector3(_context.blackboard, targetKey, target);

	// 跳んだだけのPlayerは歩いて追えるように 真下の地面を探す
	// NavMeshは崖の縁から体の半径だけ内側で終わるので 縁に立つPlayerは先に周りの一番近い所を探す
	Vector3 ground{ Vector3::Zero };
	const Vector3 edgeRange{ AGENT_RADIUS * 2.0f, AGENT_FLY_TARGET_HEIGHT, AGENT_RADIUS * 2.0f };
	const bool isGroundFound{ Navigation::FindNearestPoint(navMesh, target, edgeRange, ground) || Navigation::FindGround(navMesh, target + Vector3::Up * GROUND_SEARCH_OFFSET, GROUND_SEARCH_DISTANCE, ground) };
	const bool isTargetFlying{ !isGroundFound || target.y - ground.y > AGENT_FLY_TARGET_HEIGHT };

	// 浮島のように歩いて着けない所に居るなら飛び立つ
	if (state.leg == NavMoverLeg::Walk && state.status == NavMoverStatus::Blocked) isTakeOffNeeded = true;
	if (state.leg == NavMoverLeg::Fly) isTakeOffNeeded = false;

	if (isTargetFlying || isTakeOffNeeded)
	{
		Navigation::SetMoverGoal(mover, target, NavMoveMode::Fly);
		return BehaviorStatus::Running;
	}

	// 飛んでいる時はPlayerの上へ降りないように 周りの空いた地面を選ぶ
	if (state.leg == NavMoverLeg::Fly)
	{
		NavPositionDesc positionDesc{};
		positionDesc.center = ground;
		positionDesc.from = position;
		positionDesc.minDistance = AGENT_LANDING_DISTANCE;
		positionDesc.maxDistance = AGENT_LANDING_MAX_DISTANCE;
		positionDesc.idealDistance = AGENT_LANDING_DISTANCE;
		const NavPositionTest isSameFloor{ [&ground](const Vector3& _point) { return std::abs(_point.y - ground.y) < AGENT_FLY_TARGET_HEIGHT; } };
		Vector3 landing{ Vector3::Zero };
		if (Navigation::FindPosition(navMesh, positionDesc, isSameFloor, landing)) ground = landing;
	}
	Navigation::SetMoverGoal(mover, ground, NavMoveMode::Walk);
	return BehaviorStatus::Running;
}

void NavigationTestAgent::Move(float _deltaTime)
{
	// 歩く時の速度は水平だけなので 縦は重力で足す
	verticalSpeed = state.leg == NavMoverLeg::Walk ? std::max(verticalSpeed - GRAVITY_ACCELERATION * _deltaTime, -FALL_SPEED_LIMIT) : 0.0f;
	const Vector3 move{ (state.velocity + Vector3::Up * verticalSpeed) * _deltaTime };

	const Vector3 bottom{ position + Vector3::Up * AGENT_RADIUS };
	const Vector3 top{ position + Vector3::Up * (AGENT_HEIGHT - AGENT_RADIUS) };
	CharacterMoveResult result{};
	if (!Physics::MoveCharacter(Capsule{ bottom, top, AGENT_RADIUS }, move, moveSetting, result)) return;
	position += result.movement;
	velocity = result.movement * (1.0f / _deltaTime);
	if (result.isGrounded && verticalSpeed < 0.0f) verticalSpeed = 0.0f;

	const float wantedSpeed{ Vector3{ state.velocity.x, 0.0f, state.velocity.z }.Length() };
	const float actualSpeed{ Vector3{ velocity.x, 0.0f, velocity.z }.Length() };
	isBlocked = wantedSpeed > BLOCKED_SPEED && actualSpeed < wantedSpeed * BLOCKED_RATE;
}

void NavigationTestAgent::RestartPatrol()
{
	isPatrolStarted = false;
	behavior = TestBehavior::None;
}
