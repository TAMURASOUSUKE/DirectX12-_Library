#include <algorithm>
#include <cstddef>
#include <cstring>
#include <format>
#include <string>
#include <vector>
#include "NavigationTestChecker.h"
#include "NavigationTestWorld.h"
#include "../Src/Facade/TSLib.h"

namespace
{
	constexpr float MOUSE_TURN_SPEED{ 0.004f }; // 右ドラッグでカメラが回る速さ
	constexpr float PITCH_LIMIT{ 1.5f }; // カメラの上下の角度の上限
	constexpr float ZOOM_RATE{ 0.88f }; // ホイール1回で変わる距離の割合
	constexpr float MIN_CAMERA_DISTANCE{ 3.0f }; // カメラが一番近づける距離
	constexpr float MAX_CAMERA_DISTANCE{ 160.0f }; // カメラが一番離れられる距離
	constexpr int FAST_STEP_COUNT{ 4 }; // 早送りで1フレームに進める回数
	constexpr const char* CHECK_ARGUMENT{ "-check" }; // 画面を進めずに確かめだけ行う起動の引数
	constexpr const char* REPORT_PATH{ "NavigationTestReport.txt" }; // 確かめた結果を書き出すファイル

	// Playerを移すボタン
	struct PlayerSpot
	{
		const char* name{ "" }; // ボタンの名前
		Vector3 position{ Vector3::Zero }; // 足元の位置
		bool isFlying{ false }; // 飛んだまま止まるか
	};

	const PlayerSpot PLAYER_SPOTS[]
	{
		{ "遠く", { 70.0f, 0.0f, 10.0f } },
		{ "地上の敵の近く", { -12.0f, 0.0f, -52.0f } },
		{ "空中の敵の近く", { 45.0f, 30.0f, -34.0f }, true },
		{ "浮島の真ん中", { -45.0f, 30.0f, 40.0f } },
		{ "浮島の崖の端", { -35.3f, 30.0f, 40.0f } },
		{ "壁の中", { -50.0f, 1.0f, -50.0f }, true },
	};

	// 画面から変える設定
	struct ViewSetting
	{
		float yaw{ 0.6f }; // カメラの左右の角度
		float pitch{ 0.6f }; // カメラの上下の角度
		float distance{ 45.0f }; // 見る相手からカメラまでの距離
		int target{ 1 }; // 見る相手 0ならPlayer 1からは敵の番号に1を足した物
		bool isFlying{ false }; // Playerが飛んでいるか
		bool isPaused{ false }; // 止めているか
		bool isFast{ false }; // 早送りするか
		bool isPathVisible{ true }; // 経路の線を出すか
		bool isMeshVisible{ true }; // NavMeshの辺を出すか
		bool isAirVisible{ false }; // 飛べる空間の埋まったマスを出すか
	};

	const char* ToText(TestBehavior _behavior)
	{
		switch (_behavior)
		{
		case TestBehavior::Patrol: return "巡回";
		case TestBehavior::Chase: return "追う";
		default: return "-";
		}
	}

	const char* ToText(NavMoverLeg _leg)
	{
		switch (_leg)
		{
		case NavMoverLeg::Walk: return "Walk";
		case NavMoverLeg::TakeOff: return "TakeOff";
		case NavMoverLeg::Fly: return "Fly";
		case NavMoverLeg::Land: return "Land";
		default: return "-";
		}
	}

	const char* ToText(NavMoverStatus _status)
	{
		switch (_status)
		{
		case NavMoverStatus::Idle: return "Idle";
		case NavMoverStatus::Moving: return "Moving";
		case NavMoverStatus::Arrived: return "Arrived";
		case NavMoverStatus::Blocked: return "Blocked";
		default: return "-";
		}
	}

	// 見る相手の位置を返す
	Vector3 GetTargetPosition(const NavigationTestWorld& _world, const ViewSetting& _view)
	{
		if (_view.target <= 0 || _view.target > static_cast<int>(_world.GetAgents().size())) return _world.GetPlayerPosition() + Vector3::Up;
		return _world.GetAgents()[_view.target - 1]->GetPosition() + Vector3::Up;
	}

	// 右ドラッグとホイールで相手の周りを回るカメラを作る
	Camera UpdateCamera(const NavigationTestWorld& _world, ViewSetting& _view)
	{
		if (Input::IsMousePress(MouseCode::Click::RIGHT))
		{
			const Vector2Int delta{ Input::GetMouseDelta() };
			_view.yaw += static_cast<float>(delta.x) * MOUSE_TURN_SPEED;
			_view.pitch = std::clamp(_view.pitch + static_cast<float>(delta.y) * MOUSE_TURN_SPEED, -PITCH_LIMIT, PITCH_LIMIT);
		}
		_view.distance = std::clamp(_view.distance * std::pow(ZOOM_RATE, static_cast<float>(Input::GetMouseWheelNotchValue())), MIN_CAMERA_DISTANCE, MAX_CAMERA_DISTANCE);

		Camera camera{};
		camera.transform.SetRotation(Quaternion::FromEuler(_view.pitch, _view.yaw, 0.0f));
		camera.transform.SetPosition(GetTargetPosition(_world, _view) - camera.transform.GetForward() * _view.distance);
		return camera;
	}

	// キーの入力をカメラから見た向きの速度へ直す
	Vector3 GetPlayerMove(const ViewSetting& _view)
	{
		const Quaternion rotation{ Quaternion::FromEuler(0.0f, _view.yaw, 0.0f) };
		Transform transform{};
		transform.SetRotation(rotation);
		const Vector3 forward{ transform.GetForward() };
		const Vector3 right{ Vector3::Cross(Vector3::Up, forward) };
		Vector3 move{ Vector3::Zero };
		if (Input::IsKeyPress(KeyCode::Button::W)) move += forward;
		if (Input::IsKeyPress(KeyCode::Button::S)) move -= forward;
		if (Input::IsKeyPress(KeyCode::Button::D)) move += right;
		if (Input::IsKeyPress(KeyCode::Button::A)) move -= right;
		if (_view.isFlying && Input::IsKeyPress(KeyCode::Button::E)) move += Vector3::Up;
		if (_view.isFlying && Input::IsKeyPress(KeyCode::Button::Q)) move -= Vector3::Up;
		if (move.Length() <= Math::EPSILON) return Vector3::Zero;
		return Vector3::Normalized(move) * (_view.isFlying ? PLAYER_FLY_SPEED : PLAYER_WALK_SPEED);
	}

	// 敵ごとの今の状態を1行ずつ出す
	void DrawAgentStates(const NavigationTestWorld& _world)
	{
		for (std::size_t i{ 0 }; i < _world.GetAgents().size(); i++)
		{
			const NavigationTestAgent& agent{ *_world.GetAgents()[i] };
			const NavMoverState& state{ agent.GetState() };
			const float distance{ Vector3::Distance(agent.GetPosition(), _world.GetPlayerPosition()) };
			DebugUI::Text(std::format("{} {} | {} | Waypoint {} | {} | {} | {:.1f}m/s | Playerまで {:.1f}m", i, agent.GetName(), ToText(agent.GetBehavior()), state.waypoint, ToText(state.leg), ToText(state.status), agent.GetVelocity().Length(), distance));
		}
	}

	// 見る相手と表示とPlayerの場所を変えて 敵の状態と確かめた結果を見る窓
	void DrawControlWindow(NavigationTestWorld& _world, NavigationTestChecker& _checker, ViewSetting& _view)
	{
		DebugUI::Window("NavMeshのテスト", [&_world, &_checker, &_view]()
			{
				DebugUI::Text("WASD 移動  F 飛ぶ切り替え  E Q 上下  右ドラッグ カメラ  ホイール 距離");
				std::vector<std::string> names{ "Player" };
				for (std::size_t i{ 0 }; i < _world.GetAgents().size(); i++)
				{
					names.push_back(std::format("{} {}", i, _world.GetAgents()[i]->GetName()));
				}
				DebugUI::Select("見る相手", _view.target, names);
				DebugUI::Edit("経路とWaypoint", _view.isPathVisible);
				DebugUI::SameLine();
				DebugUI::Edit("NavMesh", _view.isMeshVisible);
				DebugUI::SameLine();
				DebugUI::Edit("飛べない所", _view.isAirVisible);
				DebugUI::Edit("止める", _view.isPaused);
				DebugUI::SameLine();
				DebugUI::Edit("早送り", _view.isFast);

				DebugUI::Separator();
				DebugUI::Text("Playerを移す");
				for (const PlayerSpot& spot : PLAYER_SPOTS)
				{
					if (DebugUI::Button(spot.name))
					{
						_world.SetPlayerPosition(spot.position);
						_view.isFlying = spot.isFlying;
					}
				}

				DebugUI::Separator();
				DebugUI::Text(std::format("UpdateMovers {:.3f}ms", _world.GetMoverTime()));
				DebugUI::Tree("敵の状態", [&_world]() { DrawAgentStates(_world); });

				DebugUI::Separator();
				if (!_checker.IsRunning() && DebugUI::Button("自動で確かめる")) _checker.Start(_world);
				DebugUI::Text(_checker.GetPhaseName());
				for (const TestResult& result : _checker.GetResults())
				{
					DebugUI::Text(std::format("{} {} : {}", result.isPassed ? "[PASS]" : "[FAIL]", result.name, result.detail));
				}
			});
	}

	// 画面を進めずに最後まで確かめて 結果をファイルへ書き 期待と違う数を返す
	int RunCheck(NavigationTestWorld& _world, NavigationTestChecker& _checker)
	{
		if (!_checker.Start(_world)) return -1;
		while (_checker.IsRunning())
		{
			_world.FixedUpdate(Time::FixedDeltaTime());
			_checker.FixedUpdate(_world, Time::FixedDeltaTime());
		}
		File::WriteAllText(REPORT_PATH, _checker.GetReport());
		return _checker.GetFailedCount();
	}
}

// エントリーポイント
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR _arguments, int)
{
	if (!TSLib::Initialize(L"NavigationTest", 1280, 720)) return -1;

	NavigationTestWorld world{};
	NavigationTestChecker checker{};
	if (!world.Initialize())
	{
		DEBUG_LOG_ERROR("NavMeshのテストの場面の作成に失敗しました\n");
		world.Finish();
		TSLib::Finish();
		return -1;
	}

	if (std::strstr(_arguments, CHECK_ARGUMENT))
	{
		const int failedCount{ RunCheck(world, checker) };
		world.Finish();
		TSLib::Finish();
		return failedCount;
	}

	ViewSetting view{};
	SceneLight light{};
	light.directional.direction = Vector3::Normalized(Vector3{ 0.4f, -1.0f, 0.6f });
	light.ambient.intensity = 0.4f;

	// ゲームループ
	while (TSLib::ProcessMessage() && !Input::IsKeyPushed(KeyCode::Button::ESC))
	{
		TSLib::BeginFrame(); // フレーム開始処理
		if (Input::IsKeyPushed(KeyCode::Button::F)) view.isFlying = !view.isFlying;

		while (Time::IsFixedUpdateRequired())
		{
			const float deltaTime{ Time::FixedDeltaTime() };
			const int stepCount{ view.isPaused ? 0 : view.isFast ? FAST_STEP_COUNT : 1 };
			for (int i{ 0 }; i < stepCount; i++)
			{
				if (!checker.IsRunning()) world.MovePlayer(GetPlayerMove(view), deltaTime, view.isFlying);
				world.FixedUpdate(deltaTime);
				checker.FixedUpdate(world, deltaTime);
			}
			Time::ConsumeFixedTime();
		}

		Gfx::ClearScreen();
		Gfx::SetCamera(UpdateCamera(world, view));
		Gfx::SetSceneLight(light);
		world.Draw(GetTargetPosition(world, view), view.isPathVisible, view.isMeshVisible, view.isAirVisible);
		DrawControlWindow(world, checker, view);
		TSLib::EndFrame(); // フレーム終了処理
	}

	world.Finish();
	TSLib::Finish(); // 終了
	return 0;
}
