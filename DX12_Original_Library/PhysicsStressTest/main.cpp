#include "../Src/Facade/TSLib.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <variant>
#include <vector>

// 広い地面の上へ多くのBodyを並べて Physics::Step 一回の時間を測るテスト
// 正しく動くかはPhysicsTestで確かめる ここでは数を増やした時の時間だけを見る
// 組み立てはAIが書いた 置く数と割合を変える時は下の定数を書き換える
// 矢印キーで動かせるカプセルで他のBodyを押せる 眠っているBodyは色を変えて描く

// 画面に出すためにテスト側で持つBody一つ分の情報(Physicsは描かないので形状と色はここで覚える)
struct StressBody
{
	BodyDesc desc{}; // 作成に使った設定(作り直すときにも使う)
	Vector4 color{ 1.0f, 1.0f, 1.0f, 1.0f }; // 描画色
	BodyHandle handle{}; // 作成したBody
};

// F9キーで順に切り替える 並べるBodyの数(一辺に並ぶ数の2乗にする 10x10 20x20 40x40)
const std::vector<int> STRESS_BODY_COUNTS{ 100, 400, 1600 };
constexpr float STRESS_SPACING{ 2.5f }; // 並べる間隔
constexpr int STRESS_DYNAMIC_INTERVAL{ 5 }; // この数に1つを動くBodyにする(5なら2割が動く)
constexpr float STRESS_GROUND_MARGIN{ 5.0f }; // 地面を並べた範囲より外へ広げる長さ
constexpr float STRESS_DROP_HEIGHT{ 3.0f }; // 動くBodyを落とし始める高さ
constexpr int STRESS_LOG_STEP_COUNT{ 120 }; // この回数のStepごとに平均と最大をログへ出す
constexpr float STRESS_DENSITY{ 1.0f }; // 動くBodyの質量 = 体積 * この値(大きい物ほど重くする)
constexpr float STRESS_PUSHER_MASS{ 5.0f }; // 押すカプセルの質量(並べるBodyと押し合うので 重い相手ほど動かしにくい)
constexpr float STRESS_PUSHER_SPEED{ 6.0f }; // 押すカプセルを動かす速さ(1秒あたり)
const Vector4 STRESS_PUSHER_COLOR{ 1.0f, 0.2f, 0.8f, 1.0f }; // 押すカプセルを描く色
const Vector4 STRESS_SLEEP_COLOR{ 0.35f, 0.35f, 0.45f, 1.0f }; // 眠っているBodyを描く色(起きているBodyは形ごとの色で描く)

// 形の体積を返す(質量を大きさに合わせるために使う)
float ComputeVolume(const Box& _box)
{
	return 8.0f * _box.halfSize.x * _box.halfSize.y * _box.halfSize.z;
}

float ComputeVolume(const Sphere& _sphere)
{
	return 4.0f / 3.0f * Math::PI * _sphere.radius * _sphere.radius * _sphere.radius;
}

float ComputeVolume(const Capsule& _capsule)
{
	// 円柱の部分と 両端の半球を合わせた球1つ分
	const float length{ (_capsule.endPos - _capsule.startPos).Length() };
	const float radius{ _capsule.radius };
	return Math::PI * radius * radius * length + 4.0f / 3.0f * Math::PI * radius * radius * radius;
}

// このテストでは三角形の集まりと高さの格子を置かないので呼ばれない(std::visitが全ての型を求めるので置く)
float ComputeVolume(const TriangleMeshShape& _mesh)
{
	return 1.0f;
}

float ComputeVolume(const HeightFieldShape& _heightField)
{
	return 1.0f;
}

// 形の体積から質量を決める
float ComputeMass(const Shape& _shape)
{
	return std::visit([](const auto& _shapeData) { return ComputeVolume(_shapeData); }, _shape) * STRESS_DENSITY;
}

// 地面と並べるBodyの設定を作る
// _isBlueBoxDynamic が true なら青い箱も動くBodyにする(時間を測る時は false 押して遊ぶ時は true)
std::vector<StressBody> MakeStressBodies(int _count, bool _isBlueBoxDynamic)
{
	std::vector<StressBody> bodies{};
	const int sideCount{ static_cast<int>(std::lround(std::sqrt(static_cast<float>(_count)))) }; // 一辺に並ぶ数
	const float halfWidth{ static_cast<float>(sideCount) * STRESS_SPACING * 0.5f }; // 並べた範囲の半分の幅

	// 動かない広い地面(上の面は y=0)
	{
		StressBody body{};
		body.desc.shapeData = Box{ Vector3::Zero, { halfWidth + STRESS_GROUND_MARGIN, 0.5f, halfWidth + STRESS_GROUND_MARGIN } };
		body.desc.position = { 0.0f, -0.5f, 0.0f };
		body.desc.motionType = MotionType::Static;
		body.desc.friction = 0.5f;
		body.color = { 0.5f, 0.5f, 0.5f, 1.0f };
		bodies.push_back(body);
	}

	for (int i = 0; i < _count; i++)
	{
		// 格子の中の位置(中心が原点に来るようにずらす)
		const int cellX{ i % sideCount };
		const int cellZ{ i / sideCount };
		const float x{ (static_cast<float>(cellX) + 0.5f) * STRESS_SPACING - halfWidth };
		const float z{ (static_cast<float>(cellZ) + 0.5f) * STRESS_SPACING - halfWidth };

		StressBody body{};
		body.desc.friction = 0.5f;

		if (i % STRESS_DYNAMIC_INTERVAL != 0)
		{
			// 青い箱(高さを3通りに変え Y軸で少しずつ回して置く 囲む箱が隣と重なる組を作るため)
			// 普段は動かない 動くBodyにした時は隣と角が重なる所から押し合って散らばる
			const float halfHeight{ 0.5f + static_cast<float>(i % 3) * 0.5f };
			body.desc.shapeData = Box{ Vector3::Zero, { 1.0f, halfHeight, 1.0f } };
			body.desc.position = { x, halfHeight, z };
			body.desc.rotation = Quaternion::FromEuler(0.0f, static_cast<float>(i) * 0.37f, 0.0f);
			body.desc.motionType = _isBlueBoxDynamic ? MotionType::Dynamic : MotionType::Static;
			body.desc.mass = ComputeMass(body.desc.shapeData); // 動かない時は使われない
			body.color = { 0.4f, 0.6f, 0.9f, 1.0f };
			bodies.push_back(body);
			continue;
		}

		// 動くBody(球 カプセル 箱を順に置く 地面へ落ちて止まる)
		body.desc.position = { x, STRESS_DROP_HEIGHT, z };
		body.desc.motionType = MotionType::Dynamic;
		const int shapeKind{ (i / STRESS_DYNAMIC_INTERVAL) % 3 };
		if (shapeKind == 0)
		{
			body.desc.shapeData = Sphere{ Vector3::Zero, 0.5f };
			body.color = { 1.0f, 0.6f, 0.2f, 1.0f };
		}
		else if (shapeKind == 1)
		{
			body.desc.shapeData = Capsule{ { 0.0f, -0.5f, 0.0f }, { 0.0f, 0.5f, 0.0f }, 0.3f };
			body.color = { 0.3f, 1.0f, 0.4f, 1.0f };
		}
		else
		{
			body.desc.shapeData = Box{ Vector3::Zero, { 0.4f, 0.4f, 0.4f } };
			body.color = { 1.0f, 0.9f, 0.3f, 1.0f };
		}
		body.desc.mass = ComputeMass(body.desc.shapeData);
		bodies.push_back(body);
	}

	return bodies;
}

// 矢印キーで動かして他のBodyを押すカプセルの設定を作る
// Dynamicなので相手と質量の割合で押し合う(重い相手ほど動かしにくい) 動かない箱には止められる
StressBody MakePusherBody()
{
	StressBody body{};
	body.desc.shapeData = Capsule{ { 0.0f, -0.5f, 0.0f }, { 0.0f, 0.5f, 0.0f }, 0.5f };
	body.desc.position = { 0.0f, 1.05f, 0.0f }; // 底が地面より少し上に来る高さ
	body.desc.motionType = MotionType::Dynamic;
	body.desc.mass = STRESS_PUSHER_MASS;
	body.desc.isRotationEnabled = false; // 押し合っても倒れないように向きを固定する
	body.desc.friction = 0.5f;
	body.color = STRESS_PUSHER_COLOR;
	return body;
}

// 設定からBodyを作成する
void CreateBodies(std::vector<StressBody>& _bodies)
{
	for (StressBody& body : _bodies)
	{
		body.handle = Physics::CreateBody(body.desc);
	}
}

// 作成したBodyを全て破棄する
void DestroyBodies(std::vector<StressBody>& _bodies)
{
	for (StressBody& body : _bodies)
	{
		if (body.handle.IsValid()) Physics::DestroyBody(body.handle);
		body.handle = BodyHandle{};
	}
}

// 形状ごとの描画(形状の中の位置はBodyの位置からの相対なのでワールドへ直してから描く)
void DrawShape(const Box& _box, const BodyState& _state, Vector4 _color)
{
	const Vector3 center{ _state.position + _state.rotation.RotateVector(_box.center) };
	Gfx::DrawBox3D(Box{ center, _box.halfSize, _state.rotation * _box.rotation }, _color);
}

void DrawShape(const Sphere& _sphere, const BodyState& _state, Vector4 _color)
{
	// 始点と終点が同じCapsuleは球として描かれる
	const Vector3 center{ _state.position + _state.rotation.RotateVector(_sphere.center) };
	Gfx::DrawCapsule3D(center, center, _sphere.radius, _color, Primitive3DStyle::DebugLine);

	// 球は回っても形が変わらないので Bodyの向きに合わせた3本の線を中へ描いて 回っているのが見えるようにする
	const Vector3 axisX{ _state.rotation.RotateVector(Vector3::Right) * _sphere.radius };
	const Vector3 axisY{ _state.rotation.RotateVector(Vector3::Up) * _sphere.radius };
	const Vector3 axisZ{ _state.rotation.RotateVector(Vector3::Forward) * _sphere.radius };
	Gfx::DrawLine3D(center - axisX, center + axisX, { 1.0f, 0.3f, 0.3f, 1.0f });
	Gfx::DrawLine3D(center - axisY, center + axisY, { 0.3f, 1.0f, 0.3f, 1.0f });
	Gfx::DrawLine3D(center - axisZ, center + axisZ, { 0.3f, 0.5f, 1.0f, 1.0f });
}

void DrawShape(const Capsule& _capsule, const BodyState& _state, Vector4 _color)
{
	const Vector3 start{ _state.position + _state.rotation.RotateVector(_capsule.startPos) };
	const Vector3 end{ _state.position + _state.rotation.RotateVector(_capsule.endPos) };
	Gfx::DrawCapsule3D(start, end, _capsule.radius, _color, Primitive3DStyle::DebugLine);
}

// このテストでは三角形の集まりと高さの格子を置かないので呼ばれない(std::visitが全ての型を求めるので置く)
void DrawShape(const TriangleMeshShape& _mesh, const BodyState& _state, Vector4 _color)
{
}

void DrawShape(const HeightFieldShape& _heightField, const BodyState& _state, Vector4 _color)
{
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
	if (!TSLib::Initialize(L"PhysicsStressTest", 1280, 720)) return -1;
	Time::SetTargetFPS(60);
	System::SetCursorMode(System::CursorMode::Normal);

	// Step一回の時間をDebug Overlayへ出す(F1で表示 F4とF5でPhysicsのチャンネルへ切り替える)
	const DebugChannelID physicsChannelID{ Debug::RegisterChannel("Physics") };
	const DebugMetricID stepCpuMetricID{ Debug::RegisterMetric({ "Physics Step CPU", physicsChannelID, DebugMetricUnit::Milliseconds, DebugMetricAggregation::Set, DebugMetricDisplayMode::WindowStatistics }) };

	int bodyCountIndex{ 0 }; // STRESS_BODY_COUNTSの番号
	bool isBlueBoxDynamic{ false }; // 青い箱も動くBodyにするか(F8で切り替える)
	std::vector<StressBody> bodies{ MakeStressBodies(STRESS_BODY_COUNTS[bodyCountIndex], isBlueBoxDynamic) };
	CreateBodies(bodies);
	DEBUG_LOG("PhysicsStressTest : Body {} 個を作成(地面1つを含む)\n", bodies.size());

	// 矢印キーで動かす押すカプセル(並べるBodyとは別に持つ)
	StressBody pusher{ MakePusherBody() };
	pusher.handle = Physics::CreateBody(pusher.desc);
	bool wasPusherMoving{ false }; // 前のフレームで矢印キーを押していたか

	bool isPaused{ false }; // Stepを止めているか
	bool isDrawEnabled{ true }; // Bodyを描くか(描ける数の上限を超える時や 描画の時間を除きたい時に切る)
	int windowStepCount{ 0 }; // 直近のログからStepを呼んだ回数
	double windowTotalMilliseconds{ 0.0 }; // 直近のログからのStepの時間の合計
	double windowMaxMilliseconds{ 0.0 }; // 直近のログからのStepの時間の最大

	// 注視点の周りを回るカメラ(注視点はキーで動かせる)
	Camera camera{};
	float cameraYaw{ 0.0f };
	float cameraPitch{ 35.0f * Math::DEG_TO_RAD };
	float cameraDistance{ 40.0f }; // 注視点からの距離(ZとXで変える)
	Vector3 cameraTarget{ 0.0f, 0.0f, 0.0f };
	constexpr float CAMERA_MOVE_SPEED{ 12.0f }; // 注視点を動かす速さ(1秒あたり)
	constexpr float CAMERA_FAST_MOVE_SPEED{ 48.0f }; // Shiftを押している間の速さ
	constexpr float CAMERA_ZOOM_SPEED{ 30.0f }; // 距離を変える速さ(1秒あたり)
	constexpr float MIN_CAMERA_DISTANCE{ 5.0f };
	constexpr float MAX_CAMERA_DISTANCE{ 200.0f };
	constexpr float MOUSE_SENSITIVITY{ 0.2f * Math::DEG_TO_RAD };
	constexpr float MIN_PITCH{ -10.0f * Math::DEG_TO_RAD };
	constexpr float MAX_PITCH{ 85.0f * Math::DEG_TO_RAD };

	while (TSLib::ProcessMessage() && !Input::IsKeyPushed(KeyCode::Button::ESC))
	{
		TSLib::BeginFrame();

		// 右ドラッグでカメラを回す
		if (Input::IsMousePress(MouseCode::Click::RIGHT))
		{
			const Vector2Int delta{ Input::GetMouseDelta() };
			cameraYaw = Math::NormalizeAngle(cameraYaw + static_cast<float>(delta.x) * MOUSE_SENSITIVITY);
			cameraPitch = std::clamp(cameraPitch + static_cast<float>(delta.y) * MOUSE_SENSITIVITY, MIN_PITCH, MAX_PITCH);
		}

		// W A S D : 注視点を水平に動かす  E Q : 上下に動かす  Shift : 速く動かす  Z X : 近づく 離れる  矢印 : 押すカプセルを動かす
		{
			// カメラの左右の向きだけを使い 見下ろしていても水平に進むようにする
			const Quaternion yawRotation{ Quaternion::FromEuler(0.0f, cameraYaw, 0.0f) };
			const Vector3 moveForward{ yawRotation.RotateVector(Vector3::Forward) };
			const Vector3 moveRight{ yawRotation.RotateVector(Vector3::Right) };

			Vector3 moveDirection{ Vector3::Zero };
			if (Input::IsKeyPress(KeyCode::Button::W)) moveDirection += moveForward;
			if (Input::IsKeyPress(KeyCode::Button::S)) moveDirection -= moveForward;
			if (Input::IsKeyPress(KeyCode::Button::D)) moveDirection += moveRight;
			if (Input::IsKeyPress(KeyCode::Button::A)) moveDirection -= moveRight;
			if (Input::IsKeyPress(KeyCode::Button::E)) moveDirection += Vector3::Up;
			if (Input::IsKeyPress(KeyCode::Button::Q)) moveDirection -= Vector3::Up;

			const float moveSpeed{ Input::IsKeyPress(KeyCode::Button::SHIFT) ? CAMERA_FAST_MOVE_SPEED : CAMERA_MOVE_SPEED };
			cameraTarget += moveDirection * (moveSpeed * Time::DeltaTime());

			if (Input::IsKeyPress(KeyCode::Button::Z)) cameraDistance -= CAMERA_ZOOM_SPEED * Time::DeltaTime();
			if (Input::IsKeyPress(KeyCode::Button::X)) cameraDistance += CAMERA_ZOOM_SPEED * Time::DeltaTime();
			cameraDistance = std::clamp(cameraDistance, MIN_CAMERA_DISTANCE, MAX_CAMERA_DISTANCE);

			// 矢印キー : 押すカプセルをカメラの向きに合わせて水平に動かす
			// 水平の速度だけを入れ替える(上下は重力に任せる) 相手を押すと解決で速度が減るので 重い相手は進みにくい
			Vector3 pusherDirection{ Vector3::Zero };
			if (Input::IsKeyPress(KeyCode::Button::UP)) pusherDirection += moveForward;
			if (Input::IsKeyPress(KeyCode::Button::DOWN)) pusherDirection -= moveForward;
			if (Input::IsKeyPress(KeyCode::Button::RIGHT)) pusherDirection += moveRight;
			if (Input::IsKeyPress(KeyCode::Button::LEFT)) pusherDirection -= moveRight;

			// キーを押している間と 離した最初のフレームだけ速度を渡す(SetVelocityは眠っているBodyを起こすので 毎フレーム呼ぶと眠れない)
			const bool isPusherMoving{ pusherDirection.LengthSquared() > 0.0f };
			if (isPusherMoving || wasPusherMoving)
			{
				const Vector3 pusherVelocity{ Physics::GetVelocity(pusher.handle) };
				Physics::SetVelocity(pusher.handle, { pusherDirection.x * STRESS_PUSHER_SPEED, pusherVelocity.y, pusherDirection.z * STRESS_PUSHER_SPEED });
			}
			wasPusherMoving = isPusherMoving;
		}

		// Space : 一時停止の切り替え
		if (Input::IsKeyPushed(KeyCode::Button::SPACE)) isPaused = !isPaused;
		// F1 : Debug Overlayの切り替え
		if (Input::IsKeyPushed(KeyCode::Button::F1)) Debug::SetOverlayVisible(!Debug::IsOverlayVisible());
		// F4 F5 : Debug Overlayに出すチャンネルの切り替え(PhysicsでStepの時間が出る)
		if (Input::IsKeyPushed(KeyCode::Button::F4)) Debug::SelectNextOverlayChannel();
		if (Input::IsKeyPushed(KeyCode::Button::F5)) Debug::SelectPreviousOverlayChannel();
		// F6 : Bodyを描くかの切り替え
		if (Input::IsKeyPushed(KeyCode::Button::F6))
		{
			isDrawEnabled = !isDrawEnabled;
			DEBUG_LOG("PhysicsStressTest : 描画 {}\n", isDrawEnabled ? "ON" : "OFF");
		}

		// F9 : 並べる数を次へ切り替えて作り直す  R : 同じ数のまま作り直す  F8 : 青い箱を動くBodyにするかを切り替えて作り直す
		const bool isNextCountRequested{ Input::IsKeyPushed(KeyCode::Button::F9) };
		const bool isBlueBoxToggleRequested{ Input::IsKeyPushed(KeyCode::Button::F8) };
		if (isNextCountRequested || isBlueBoxToggleRequested || Input::IsKeyPushed(KeyCode::Button::R))
		{
			if (isNextCountRequested) bodyCountIndex = (bodyCountIndex + 1) % static_cast<int>(STRESS_BODY_COUNTS.size());
			if (isBlueBoxToggleRequested)
			{
				isBlueBoxDynamic = !isBlueBoxDynamic;
				DEBUG_LOG("PhysicsStressTest : 青い箱 {}\n", isBlueBoxDynamic ? "Dynamic" : "Static");
			}
			DestroyBodies(bodies);
			bodies = MakeStressBodies(STRESS_BODY_COUNTS[bodyCountIndex], isBlueBoxDynamic);
			CreateBodies(bodies);

			// 押すカプセルも最初の位置へ作り直す
			if (pusher.handle.IsValid()) Physics::DestroyBody(pusher.handle);
			pusher.handle = Physics::CreateBody(pusher.desc);

			windowStepCount = 0;
			windowTotalMilliseconds = 0.0;
			windowMaxMilliseconds = 0.0;
			DEBUG_LOG("PhysicsStressTest : Body {} 個を作成(地面1つを含む)\n", bodies.size());
		}

		// 固定更新(ゲーム側がStepを呼ぶ形をそのまま再現する)
		while (Time::IsFixedUpdateRequired())
		{
			if (!isPaused)
			{
				const auto timing{ Debug::BeginCPUTiming(stepCpuMetricID) };
				const auto startTime{ std::chrono::steady_clock::now() };
				Physics::Step(Time::FixedDeltaTime());
				const std::chrono::duration<double, std::milli> elapsed{ std::chrono::steady_clock::now() - startTime };

				windowStepCount++;
				windowTotalMilliseconds += elapsed.count();
				windowMaxMilliseconds = (std::max)(windowMaxMilliseconds, elapsed.count());
			}
			Time::ConsumeFixedTime();
		}

		// 通知は読まずに空にする(溜めたままにすると上限に達してエラーログが出続ける)
		Physics::ClearContactEvents();

		// 決めた回数のStepごとに 平均と最大と接触の数をログへ出す(画面の文字は描ける量を超えるので使わない)
		if (windowStepCount >= STRESS_LOG_STEP_COUNT)
		{
			DEBUG_LOG("PhysicsStressTest : Body {} 個  Step 平均 {} ms  最大 {} ms  接触 {}\n", bodies.size(),
				windowTotalMilliseconds / static_cast<double>(windowStepCount), windowMaxMilliseconds, Physics::GetContacts().size());
			windowStepCount = 0;
			windowTotalMilliseconds = 0.0;
			windowMaxMilliseconds = 0.0;
		}

		// カメラ
		const Quaternion cameraRotation{ Quaternion::FromEuler(cameraPitch, cameraYaw, 0.0f) };
		const Vector3 cameraForward{ cameraRotation.RotateVector(Vector3::Forward) };
		camera.transform.SetRotation(cameraRotation);
		camera.transform.SetPosition(cameraTarget - cameraForward * cameraDistance);

		Gfx::SetCamera(camera);
		Gfx::ClearScreen();

		// 形状の描画
		if (isDrawEnabled)
		{
			for (const StressBody& body : bodies)
			{
				const BodyState state{ Physics::GetState(body.handle) };
				// 眠っているBodyは決めた色で 起きているBodyは形ごとの色で描く
				const Vector4 color{ Physics::IsSleeping(body.handle) ? STRESS_SLEEP_COLOR : body.color };
				std::visit([&state, color](const auto& _shape) { DrawShape(_shape, state, color); }, body.desc.shapeData);
			}

			// 押すカプセル
			const BodyState pusherState{ Physics::GetState(pusher.handle) };
			const Vector4 pusherColor{ pusher.color };
			std::visit([&pusherState, pusherColor](const auto& _shape) { DrawShape(_shape, pusherState, pusherColor); }, pusher.desc.shapeData);
		}

		TSLib::EndFrame();
	}

	DestroyBodies(bodies);
	if (pusher.handle.IsValid()) Physics::DestroyBody(pusher.handle);
	TSLib::Finish();
	return 0;
}
