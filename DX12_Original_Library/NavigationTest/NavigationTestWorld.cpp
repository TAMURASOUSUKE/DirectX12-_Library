#include <algorithm>
#include <chrono>
#include <cmath>
#include "NavigationTestWorld.h"
#include "../Src/Facade/TSLib.h"

namespace
{
	constexpr int GROUND_CROSS_COUNT{ 12 }; // 地上ですれ違う敵の数
	constexpr int AIR_CROSS_COUNT{ 6 }; // 空中ですれ違う敵の数
	constexpr float CROSS_RADIUS{ 14.0f }; // すれ違う敵を並べる円の半径
	constexpr float CROSS_AIR_HEIGHT{ 30.0f }; // 空中ですれ違う高さ
	constexpr float WAIT_SECONDS{ 1.5f }; // 近いWaypointで待つ秒数

	const Vector3 PLAYER_START{ 70.0f, 0.0f, 10.0f }; // Playerの最初の位置 どの敵からも見えない所
	const Vector4 PLAYER_COLOR{ 0.2f, 1.0f, 0.4f, 1.0f }; // Playerの色
	const Vector4 GROUND_AGENT_COLOR{ 1.0f, 0.6f, 0.2f, 1.0f }; // 地上の敵の色
	const Vector4 AIR_AGENT_COLOR{ 0.3f, 0.6f, 1.0f, 1.0f }; // 空中の敵の色
	const Vector4 MIXED_AGENT_COLOR{ 0.8f, 0.4f, 1.0f, 1.0f }; // 離着陸する敵の色
	const Vector4 EDGE_AGENT_COLOR{ 0.9f, 0.9f, 0.4f, 1.0f }; // エッジケースの敵の色
	const Vector4 CROSS_AGENT_COLOR{ 0.4f, 0.9f, 0.9f, 1.0f }; // すれ違う敵の色
}

bool NavigationTestWorld::Initialize()
{
	if (!scene.Initialize()) return false;
	tree = NavigationTestAgent::CreateTree();
	return tree.IsValid() && Reset();
}

void NavigationTestWorld::Finish()
{
	ClearAgents();
	if (tree.IsValid()) AI::DestroyBehaviorTree(tree);
	scene.Finish();
}

bool NavigationTestWorld::Reset()
{
	ClearAgents();
	SetPlayerPosition(PLAYER_START);
	constexpr NavMoveMode WALK{ NavMoveMode::Walk };
	constexpr NavMoveMode FLY{ NavMoveMode::Fly };

	bool isCreated{ true };
	isCreated &= AddAgent({ "地上の巡回", { { { -60.0f, 0.0f, -50.0f } }, { { -40.0f, 0.0f, -50.0f } }, { { -24.0f, 2.8f, -62.0f } }, { { -5.0f, 0.0f, -45.0f } } }, GROUND_AGENT_COLOR, { -65.0f, 0.0f, -45.0f }, AGENT_FIND_DISTANCE });
	isCreated &= AddAgent({ "空中の巡回", { { { 40.0f, 20.0f, -62.0f }, 0.0f, FLY }, { { 40.0f, 30.0f, -38.0f }, 0.0f, FLY }, { { 40.0f, 30.0f, -8.0f }, 0.0f, FLY }, { { 70.0f, 10.0f, -35.0f }, 0.0f, FLY } }, AIR_AGENT_COLOR, { 20.0f, 20.0f, -62.0f }, AGENT_FIND_DISTANCE, true, true });
	isCreated &= AddAgent({ "離着陸", { { { -20.0f, 0.0f, 40.0f }, 0.0f, WALK }, { { -45.0f, 42.0f, 15.0f }, 0.0f, FLY }, { { -45.0f, 30.0f, 40.0f }, 1.0f, WALK }, { { -70.0f, 20.0f, 65.0f }, 0.0f, FLY } }, MIXED_AGENT_COLOR, { -15.0f, 0.0f, 35.0f }, AGENT_FIND_DISTANCE });
	isCreated &= AddAgent({ "道が無いWaypoint", { { { 0.0f, 0.0f, 72.0f } }, { { 10.0f, 6.0f, 60.0f } }, { { 28.0f, 0.0f, 72.0f } } }, EDGE_AGENT_COLOR, { 0.0f, 0.0f, 68.0f } });
	isCreated &= AddAgent({ "近いWaypointで待つ", { { { 40.0f, 0.0f, 60.0f }, WAIT_SECONDS }, { { 41.2f, 0.0f, 60.0f }, WAIT_SECONDS }, { { 41.2f, 0.0f, 61.2f }, WAIT_SECONDS } }, EDGE_AGENT_COLOR, { 38.0f, 0.0f, 58.0f } });
	isCreated &= AddAgent({ "全部に道が無い", { { { 10.0f, 6.0f, 60.0f } }, { { 16.0f, 6.0f, 60.0f } } }, EDGE_AGENT_COLOR, { 13.0f, 0.0f, 52.0f } });
	isCreated &= AddAgent({ "最後で止まる", { { { 50.0f, 0.0f, 50.0f } }, { { 60.0f, 0.0f, 50.0f } }, { { 60.0f, 0.0f, 60.0f } } }, EDGE_AGENT_COLOR, { 48.0f, 0.0f, 45.0f }, 0.0f, false });

	// 円の反対側どうしを行き来させて 真ん中で混み合わせる
	for (int i{ 0 }; i < GROUND_CROSS_COUNT + AIR_CROSS_COUNT; i++)
	{
		const bool isAir{ i >= GROUND_CROSS_COUNT };
		const int count{ isAir ? AIR_CROSS_COUNT : GROUND_CROSS_COUNT };
		const float angle{ 2.0f * Math::PI * static_cast<float>(i % count) / static_cast<float>(count) };
		const Vector3 center{ 0.0f, isAir ? CROSS_AIR_HEIGHT : 0.0f, 0.0f };
		const Vector3 offset{ std::cos(angle) * CROSS_RADIUS, 0.0f, std::sin(angle) * CROSS_RADIUS };
		const NavMoveMode mode{ isAir ? FLY : WALK };
		isCreated &= AddAgent({ isAir ? "空中のすれ違い" : "地上のすれ違い", { { center - offset, 0.0f, mode }, { center + offset, 0.0f, mode } }, CROSS_AGENT_COLOR, center + offset, 0.0f, true, isAir });
	}
	return isCreated;
}

void NavigationTestWorld::FixedUpdate(float _deltaTime)
{
	for (const std::unique_ptr<NavigationTestAgent>& agent : agents)
	{
		agent->FixedUpdate(_deltaTime, playerPosition);
	}
	obstacles.assign(1, NavObstacle{ playerPosition, playerVelocity, PLAYER_RADIUS, PLAYER_HEIGHT });

	const std::chrono::steady_clock::time_point start{ std::chrono::steady_clock::now() };
	Navigation::UpdateMovers(_deltaTime, obstacles);
	moverTime = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count();
}

void NavigationTestWorld::Draw(const Vector3& _center, bool _isPathVisible, bool _isMeshVisible, bool _isAirVisible)
{
	scene.Draw();
	scene.DrawNavigation(_center, _isMeshVisible, _isAirVisible);
	for (const std::unique_ptr<NavigationTestAgent>& agent : agents)
	{
		agent->Draw(_isPathVisible);
	}
	Gfx::DrawCapsule3D(playerPosition + Vector3::Up * PLAYER_RADIUS, playerPosition + Vector3::Up * (PLAYER_HEIGHT - PLAYER_RADIUS), PLAYER_RADIUS, PLAYER_COLOR);
}

void NavigationTestWorld::MovePlayer(const Vector3& _move, float _deltaTime, bool _isFlying)
{
	playerVerticalSpeed = _isFlying ? 0.0f : std::max(playerVerticalSpeed - GRAVITY_ACCELERATION * _deltaTime, -FALL_SPEED_LIMIT);
	CharacterMoveSetting setting{};
	setting.stepHeight = AGENT_STEP_HEIGHT;
	const Capsule capsule{ playerPosition + Vector3::Up * PLAYER_RADIUS, playerPosition + Vector3::Up * (PLAYER_HEIGHT - PLAYER_RADIUS), PLAYER_RADIUS };
	CharacterMoveResult result{};
	if (!Physics::MoveCharacter(capsule, (_move + Vector3::Up * playerVerticalSpeed) * _deltaTime, setting, result)) return;
	playerPosition += result.movement;
	playerVelocity = result.movement * (1.0f / _deltaTime);
	if (result.isGrounded) playerVerticalSpeed = 0.0f;
}

void NavigationTestWorld::SetPlayerPosition(const Vector3& _position)
{
	playerPosition = _position;
	playerVelocity = Vector3::Zero;
	playerVerticalSpeed = 0.0f;
}

bool NavigationTestWorld::AddAgent(const TestAgentDesc& _desc)
{
	agents.push_back(std::make_unique<NavigationTestAgent>());
	return agents.back()->Initialize(_desc, scene, tree);
}

void NavigationTestWorld::ClearAgents()
{
	for (const std::unique_ptr<NavigationTestAgent>& agent : agents)
	{
		agent->Finish();
	}
	agents.clear();
}
