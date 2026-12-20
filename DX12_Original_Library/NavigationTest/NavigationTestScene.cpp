#include <algorithm>
#include "NavigationTestScene.h"
#include "../Src/Facade/TSLib.h"

namespace
{
	constexpr int STAIR_COUNT{ 8 }; // 階段の段の数
	constexpr float STAIR_HEIGHT{ 0.35f }; // 階段1段の高さ 登れる高さより少し低くする
	constexpr float STAIR_DEPTH{ 1.0f }; // 階段1段の奥行き
	constexpr float NAVIGATION_DRAW_RANGE{ 20.0f }; // NavMeshを表示する範囲
	constexpr float LINE_OFFSET{ 0.05f }; // 線が床に埋まらないように浮かせる高さ

	const Vector4 GROUND_COLOR{ 0.24f, 0.27f, 0.24f, 1.0f }; // 地面の色
	const Vector4 WALL_COLOR{ 0.45f, 0.45f, 0.50f, 1.0f }; // 壁と柱の色
	const Vector4 FLOOR_COLOR{ 0.50f, 0.42f, 0.32f, 1.0f }; // 上に乗れる台の色
	const Vector4 ISLAND_COLOR{ 0.32f, 0.48f, 0.34f, 1.0f }; // 浮島の色
	const Vector4 EDGE_COLOR{ 0.05f, 0.05f, 0.05f, 1.0f }; // 箱の辺の色
	const Vector4 MESH_COLOR{ 0.1f, 0.8f, 1.0f, 1.0f }; // NavMeshの辺の色
	const Vector4 AIR_COLOR{ 1.0f, 0.4f, 0.8f, 1.0f }; // 埋まったマスの色
}

namespace
{
	// 向きだけを逆に回して箱から見た位置へ直す
	Vector3 RotateInverse(const Quaternion& _rotation, const Vector3& _vector)
	{
		const Vector3 axis{ -_rotation.x, -_rotation.y, -_rotation.z };
		const Vector3 twice{ Vector3::Cross(axis, _vector) * 2.0f };
		return _vector + twice * _rotation.w + Vector3::Cross(axis, twice);
	}
}

bool NavigationTestScene::Initialize()
{
	AddBox({ { 0.0f, -1.0f, 0.0f }, { WORLD_HALF_SIZE, 1.0f, WORLD_HALF_SIZE } }, GROUND_COLOR);

	// 地上の巡回の場所 L字の壁と 階段と坂で登る台
	AddBox({ { -50.0f, 2.0f, -50.0f }, { 1.0f, 2.0f, 12.0f } }, WALL_COLOR);
	AddBox({ { -43.0f, 2.0f, -39.0f }, { 8.0f, 2.0f, 1.0f } }, WALL_COLOR);
	const float floorTop{ STAIR_HEIGHT * STAIR_COUNT };
	AddBox({ { -24.0f, floorTop * 0.5f, -60.0f }, { 5.0f, floorTop * 0.5f, 5.0f } }, FLOOR_COLOR);
	for (int i{ 0 }; i < STAIR_COUNT; i++)
	{
		const float top{ STAIR_HEIGHT * static_cast<float>(i + 1) };
		AddBox({ { -24.0f, top * 0.5f, -55.0f + STAIR_DEPTH * (static_cast<float>(STAIR_COUNT - i) - 0.5f) }, { 2.0f, top * 0.5f, STAIR_DEPTH * 0.5f } }, FLOOR_COLOR);
	}
	const float slopeLength{ 10.0f };
	const float slopeAngle{ std::asin(floorTop / slopeLength) };
	const float slopeHalf{ slopeLength * 0.5f };
	const Vector3 slopeNormal{ std::sin(slopeAngle), std::cos(slopeAngle), 0.0f };
	const Vector3 slopeCenter{ Vector3{ -19.0f + slopeHalf * std::cos(slopeAngle), floorTop * 0.5f, -60.0f } - slopeNormal * 0.2f };
	AddBox({ slopeCenter, { slopeHalf, 0.2f, 2.0f }, Quaternion::FromAxisAngle(Vector3{ 0.0f, 0.0f, 1.0f }, -slopeAngle) }, FLOOR_COLOR);

	// 空中の巡回の場所 高い柱と 下をくぐる橋
	AddBox({ { 40.0f, 20.0f, -50.0f }, { 4.0f, 20.0f, 4.0f } }, WALL_COLOR); // 面をマスの境目に合わせ 半径で太らせ忘れると経路が近づきすぎる形にする
	AddBox({ { 55.0f, 20.0f, -35.0f }, { 3.0f, 20.0f, 3.0f } }, WALL_COLOR);
	AddBox({ { 25.0f, 20.0f, -35.0f }, { 3.0f, 20.0f, 3.0f } }, WALL_COLOR);
	AddBox({ { 40.0f, 30.0f, -20.0f }, { 20.0f, 10.0f, 2.0f } }, WALL_COLOR);

	// 離着陸の場所 歩いては着けない浮島
	AddBox({ { -45.0f, 26.0f, 40.0f }, { 10.0f, 4.0f, 10.0f } }, ISLAND_COLOR);
	AddBox({ { -62.0f, 8.0f, 40.0f }, { 2.0f, 8.0f, 6.0f } }, WALL_COLOR);

	// 道が無いWaypointを置く場所 登れない柱が2本
	AddBox({ { 10.0f, 3.0f, 60.0f }, { 2.0f, 3.0f, 2.0f } }, FLOOR_COLOR);
	AddBox({ { 16.0f, 3.0f, 60.0f }, { 2.0f, 3.0f, 2.0f } }, FLOOR_COLOR);

	// 物理とNavMeshへ同じ箱を渡す
	NavGeometry geometry{};
	for (const SceneBox& sceneBox : boxes)
	{
		BodyDesc desc{};
		desc.shapeData = Box{ Vector3::Zero, sceneBox.box.halfSize };
		desc.position = sceneBox.box.center;
		desc.rotation = sceneBox.box.rotation;
		desc.motionType = MotionType::Static;
		bodies.push_back(Physics::CreateBody(desc));
		if (!bodies.back().IsValid() || !Navigation::AppendBox(geometry, sceneBox.box)) return false;
	}

	NavAgentDesc agentDesc{};
	agentDesc.radius = AGENT_RADIUS;
	agentDesc.height = AGENT_HEIGHT;
	agentDesc.stepHeight = AGENT_STEP_HEIGHT;
	navMesh = Navigation::CreateNavMesh(geometry, agentDesc);

	NavAirDesc airDesc{};
	airDesc.boundsMin = { -WORLD_HALF_SIZE, WORLD_FLOOR, -WORLD_HALF_SIZE };
	airDesc.boundsMax = { WORLD_HALF_SIZE, WORLD_CEILING, WORLD_HALF_SIZE };
	airDesc.radius = AGENT_AIR_RADIUS;
	airSpace = Navigation::CreateAirSpace(geometry, airDesc);
	return navMesh.IsValid() && airSpace.IsValid();
}

void NavigationTestScene::Finish()
{
	if (airSpace.IsValid()) Navigation::DestroyAirSpace(airSpace);
	if (navMesh.IsValid()) Navigation::DestroyNavMesh(navMesh);
	for (const BodyHandle body : bodies)
	{
		if (body.IsValid()) Physics::DestroyBody(body);
	}
	bodies.clear();
	boxes.clear();
}

void NavigationTestScene::Draw() const
{
	for (const SceneBox& sceneBox : boxes)
	{
		Transform transform{};
		transform.SetPosition(sceneBox.box.center);
		transform.SetRotation(sceneBox.box.rotation);
		transform.SetScale(sceneBox.box.GetSize());
		Gfx::DrawBox3D(transform, sceneBox.color);
		Gfx::DrawBox3D(sceneBox.box, EDGE_COLOR); // 同じ色の面どうしが見分けられるように辺も描く
	}
}

void NavigationTestScene::DrawNavigation(const Vector3& _center, bool _isMeshVisible, bool _isAirVisible)
{
	// ライブラリは並びの後ろへ足していくので 前のフレームの分を消してから集める
	lines.clear();
	solidBoxes.clear();
	const Vector3 offset{ Vector3::Up * LINE_OFFSET };
	if (_isMeshVisible && Navigation::CollectNavMeshLines(navMesh, _center, NAVIGATION_DRAW_RANGE, lines))
	{
		for (const NavLine& line : lines)
		{
			Gfx::DrawLine3D(line.start + offset, line.end + offset, MESH_COLOR);
		}
	}
	if (_isAirVisible && Navigation::CollectAirSolidBoxes(airSpace, _center, NAVIGATION_DRAW_RANGE, solidBoxes))
	{
		for (const Box& box : solidBoxes)
		{
			Gfx::DrawBox3D(box, AIR_COLOR);
		}
	}
}

float NavigationTestScene::GetDistance(const Vector3& _point) const
{
	float nearest{ WORLD_HALF_SIZE * 2.0f };
	for (const SceneBox& sceneBox : boxes)
	{
		const Box& box{ sceneBox.box };
		const Vector3 local{ RotateInverse(box.rotation, _point - box.center) };
		const Vector3 outside
		{
			std::max(std::abs(local.x) - box.halfSize.x, 0.0f),
			std::max(std::abs(local.y) - box.halfSize.y, 0.0f),
			std::max(std::abs(local.z) - box.halfSize.z, 0.0f),
		};
		nearest = std::min(nearest, outside.Length());
	}
	return nearest;
}

void NavigationTestScene::AddBox(const Box& _box, const Vector4& _color)
{
	boxes.push_back({ _box, _color });
}
