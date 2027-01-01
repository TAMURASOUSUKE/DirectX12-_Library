#include "../Src/Facade/TSLib.h"
#include <string> // テスト用
#include <algorithm>
#include "VfxMeshTest.h"
#include "VfxParticleTest.h"
#include "VfxStressTest.h"
#include "VfxEditorTest.h"
#include "ToneMappingTest.h"
#include "SocketTest.h"
#include "CrossFadeTest.h"
#include "RootMotionTest.h"
#include "ClipLookupTest.h"

struct alignas(16) ThreeToneParameter
{
	Vector4 shadowColor{ 0.25f, 0.28f, 0.40f, 1.0f };
	Vector4 middColor{0.65f, 0.68f, 0.78f, 1.0f};
	Vector4 lightColor{1.0f, 0.95f, 0.82f, 1.0f};

	float shadowThreshold{ 0.35f }; // 暗くなる閾値
	float lightThreshold{ 0.70f }; // 一番明るくなる閾値
	float shadowMapThreshold{ 0.50f }; // 影かどうかの判別
	float padding{ 0.0f };
};

struct alignas(16) VfxBlendTestParameterCB
{
	Vector4 tint{ 1.0f, 1.0f, 1.0f, 1.0f };
};

static_assert(sizeof(ThreeToneParameter) % 16 == 0, "ThreeToneParameter must be 16-byte aligned");

// エントリーポイント
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
	const Vector2 windowSize{ 1920.0f, 1080.0f };

	// 初期化 失敗したら-1を返す
	if (!TSLib::Initialize(L"GraphicsTest3D", static_cast<int>(windowSize.x), static_cast<int>(windowSize.y)))return -1;
	Time::SetTargetFPS(60);

	// マウスカーソルの状態を設定
	bool isLocked{ true }; // Initialize直後にLockedにした状態と合わせる
	if (!App::SetCursorMode(CursorMode::Normal)) DEBUG_LOG_ERROR("マウスカーソルの状態設定に失敗しました\n");

	TexHandle heightMap{ Gfx::LoadTexture("Res/TestVolume.png") }; // ハイトマップ取得
	TexHandle keyboardGuide{ Gfx::LoadTexture("Res/InputGuide_3D_KeyboardMouse.png") }; // キーボード・マウス操作ガイド
	TexHandle gamePadGuide{ Gfx::LoadTexture("Res/InputGuide_3D_GamePad.png") }; // ゲームパッド操作ガイド

	// Model
	ModelHandle player{ Gfx::LoadModel("Res/TestMultipleAnimModel.glb") }; // Playerモデルのロード
	ModelHandle toon{ Gfx::LoadModel("Res/player_01_01.glb") }; // Toon用モデルのロード
	//Gfx::SetModelAlphaMode(player, 0, ModelAlphaMode::Blend); // 半透明チェック
	//Gfx::SetModelAlphaMode(player, 1, ModelAlphaMode::Blend); // 半透明チェック
	//Gfx::SetBaseColor(player, 0, { 1.0f, 1.0f, 1.0f, 0.75f });
	//Gfx::SetBaseColor(player, 1, { 1.0f, 1.0f, 1.0f, 0.75f });
	Transform objectPosition{};
	Transform toonTransform{};
	objectPosition.SetPosition({ -1.0f, 0.0f, 0.0f });
	toonTransform.SetPosition({ 1.0f, 0.0f, 0.0f });
	AnimInstanceHandle alienModelAnim{ Gfx::CreateAnimInstance(player) }; // testModelからAnimationのInstanceを作る
	AnimInstanceHandle toonModelAnim{ Gfx::CreateAnimInstance(toon) }; // toonModelからAnimationのInstanceを作る
	// アニメーションブレンド検証
	constexpr int ALIEN_ANIM_0{ 0 };
	constexpr int ALIEN_ANIM_1{ 1 };
	constexpr float ALIEN_BLEND_DURATION{ 0.5f };
	// CrossFadeには遷移元が必要なので、最初は通常再生で開始する
	Gfx::PlayAnim(alienModelAnim, ALIEN_ANIM_0, true, 1.0f);

	// ゲーム用モデル
	ModelHandle gameModel{ Gfx::LoadModel("Res/Player.glb") };
	AnimInstanceHandle gamePlayerInstance{ Gfx::CreateAnimInstance(gameModel) };
	Transform gamePlayerTransform{};
	gamePlayerTransform.SetPosition({2.0f, 1.0f, 0.0f});
	Gfx::PlayAnim(gamePlayerInstance, 0, true);

	// 法線マップと接線の両方が入ったモデル
	ModelHandle normalMapModel{ Gfx::LoadModel("Res/Gargoyle.glb") };
	AnimInstanceHandle normalMapInstance{ Gfx::CreateAnimInstance(normalMapModel) };
	Transform normalMapTransform{};
	normalMapTransform.SetPosition({ -5.0f, 0.0f, 4.0f }); // 最初のカメラの左奥に全身が入る位置
	constexpr int NORMAL_MAP_IDLE_ANIM{ 18 }; // 陰影を見比べやすい待機の動き
	Gfx::PlayAnim(normalMapInstance, NORMAL_MAP_IDLE_ANIM, true);
	SocketTest socketTest{};
	if (!socketTest.Setup(gamePlayerInstance)) DEBUG_LOG_ERROR("SocketTestの初期化に失敗しました\n");
	CrossFadeTest crossFadeTest{};
	crossFadeTest.Setup(0);
	RootMotionTest rootMotionTest{};
	if (!rootMotionTest.Setup(gamePlayerInstance, gamePlayerTransform)) DEBUG_LOG_ERROR("RootMotionTestの初期化に失敗しました\n");
	ClipLookupTest clipLookupTest{};
	if (!clipLookupTest.Run(gamePlayerInstance)) DEBUG_LOG_ERROR("ClipLookupTestに不合格があります\n");

	// Shader
	ShaderHandle threeTonePS{ Gfx::LoadShader(L"ThreeToneModelPS.hlsl", ShaderUsage::Model, ShaderStage::Pixel) };
	MaterialHandle threeToneMaterial{ Gfx::CreateMaterial(threeTonePS) };
	ThreeToneParameter threeToneParameter{};
	if (!Gfx::SetMaterialParameter(threeToneMaterial, 0, threeToneParameter)) DEBUG_LOG_ERROR("ThreeToneParameterの設定に失敗しました\n");
	bool useThreeTone{ true };

	// LODテスト用フィールドモデル
	ModelHandle heighField{ Gfx::LoadModel("Res/japanese_terrain_lod0.glb") };
	ModelHandle middleField{ Gfx::LoadModel("Res/japanese_terrain_lod1.glb") };
	ModelHandle lowField{ Gfx::LoadModel("Res/japanese_terrain_lod2.glb") };
	ModelLODState lodFieldState{}; // LODの状態
	constexpr float LOD_HYSTERESIS_DISTANCE{ 1.0f }; // 境界の前後1mを切り替え猶予にする
	std::vector<ModelLODLevel> levels
	{
		{0.0f, heighField},
		{10.0f, middleField},
		{15.0f, lowField}
	};
	Transform lodFieldPosition{};
	lodFieldPosition.SetPosition({0.0f, -1.0f, 2.0f});


	float t{ 0.0f }; // 時間
	float tessFactor{ 4.0f }; // HSでの分割数
	float heightFactor{ 0.0f }; // Terrainの高さ

	// タイムスケール
	constexpr float ANIM_FRAME_DURATION{ 1.0f / 10.0f };
	float timeScale{ 1.0f };
	float time{ 0.0f };
	int spriteAnimTime{ 0 };

	// 3D基礎図形
	Transform cube{};
	cube.SetPosition({ -2.5f, 1.0f, 3.0f });
	Transform cylinder{};
	cylinder.SetPosition({ -1.0f, 1.0f, 3.0f });
	Transform plane{};
	plane.SetPosition({ 0.0f, -2.0f, 4.0f });
	Transform sphere{};
	sphere.SetPosition({ 1.5f, 1.0f, 3.0f });

	// あたり判定を行えるか
	Transform debugCubeAABB{};
	debugCubeAABB.SetPosition({ -2.0f, 0.0f, 3.0f });
	Box debugCube{debugCubeAABB.GetPosition() + Vector3{-0.5f, 0.0f, -0.5f}, debugCubeAABB.GetPosition() + Vector3{0.5f, 2.0f,  0.5f} };
	Vector4 hitColor{ 0.0f, 0.0f, 0.0f, 1.0 };

	// カメラ設定
	Camera camera{};
	camera.transform.SetPosition({ 0.0f, 1.0f, -3.0f });
	// 回転角度
	float cameraYaw{ 0.0f };
	float cameraPtich{ 0.0f };
	// 1pxの移動で何ラジアン回すか
	constexpr float MOUSE_SENSITIVITY{ 0.2f * Math::DEG_TO_RAD };
	constexpr float PAD_CAMERA_SPEED{ 90.0f * Math::DEG_TO_RAD }; // 右スティックを最大まで倒したときの1秒間の回転量
	// 真下真上まで回すとLookAtの軸が不安定になるため少し手前で止める
	constexpr float  MAX_CAMERA_PITCH{ 89.0f * Math::DEG_TO_RAD };

	SceneLight sceneLight{};
	sceneLight.directional.direction = { 1.0f, -1.0f, 1.0f };
	sceneLight.directional.color = { 1.0f, 1.0f, 1.0f };
	sceneLight.directional.intensity = 1.0f;

	sceneLight.ambient.color = { 1.0f, 1.0f, 1.0f };
	sceneLight.ambient.intensity = 0.15f;

	bool isFullscreen{ false }; // 実行中のWindowSize変更チェック

	// デバッグ計測用確認
	const DebugChannelID frameChannel{ Debug::RegisterChannel("Frame") };
	const DebugChannelID applicationChannel{ Debug::RegisterChannel("Application") };
	const DebugMetricID fpsMetric{ Debug::RegisterMetric({"FPS", frameChannel, DebugMetricUnit::Frequency, DebugMetricAggregation::Set}) };
	const DebugMetricID addMetric{ Debug::RegisterMetric({"AddTest", frameChannel, DebugMetricUnit::Count, DebugMetricAggregation::Add}) };
	const DebugMetricID maxMetric{ Debug::RegisterMetric({"MaxTest", frameChannel, DebugMetricUnit::None, DebugMetricAggregation::Max}) };
	const DebugMetricID emptyMetric{ Debug::RegisterMetric({"NotSubmitted", frameChannel, DebugMetricUnit::None, DebugMetricAggregation::Set}) };
	const DebugMetricID updateCpuTimeMetric{ Debug::RegisterMetric({"Update CPU", applicationChannel, DebugMetricUnit::Milliseconds, DebugMetricAggregation::Set, DebugMetricDisplayMode::WindowStatistics}) };
	Debug::SetOverlayVisible(true); // 表示する
	// Debug Primitive公開APIの動作確認用
	const DebugLineCommand debugLine{ frameChannel, { -4.0f, 1.0f, 8.0f }, { -2.0f, 3.0f, 8.0f }, { 1.0f, 0.2f, 0.2f, 1.0f } };
	const DebugBoxCommand debugBox{ frameChannel, { -1.0f, 1.0f, 8.0f }, { 0.75f, 1.0f, 0.5f }, Quaternion::FromAxisAngle(Vector3::Up, 30.0f * Math::DEG_TO_RAD), { 0.2f, 1.0f, 0.2f, 1.0f } };
	const DebugSphereCommand debugSphere{ frameChannel, { 2.0f, 1.0f, 8.0f }, 1.0f, { 0.2f, 0.5f, 1.0f, 1.0f } };
	const DebugCapsuleCommand debugCapsule{ frameChannel, { 4.0f, 0.0f, 8.0f }, { 4.0f, 2.0f, 8.0f }, 0.5f, { 1.0f, 1.0f, 0.2f, 1.0f } };

	// VFX02テスト
	ShaderHandle vfx02Shader{ Gfx::LoadShader(L"VfxBlendTestPS.hlsl", ShaderUsage::Model, ShaderStage::Pixel) };
	MaterialRenderDesc blendDesc{};
	blendDesc.blendMode = MaterialBlendMode::Blend;
	blendDesc.doubleSided = false;
	MaterialRenderDesc AdditiveDesc{};
	AdditiveDesc.blendMode = MaterialBlendMode::Additive;
	AdditiveDesc.doubleSided = false;
	MaterialRenderDesc blendDoubleSidedDesc{};
	blendDoubleSidedDesc.blendMode = MaterialBlendMode::Blend;
	blendDoubleSidedDesc.doubleSided = true;
	MaterialHandle blendHandle{ Gfx::CreateMaterial(vfx02Shader, blendDesc) };
	MaterialHandle additiveHandle{ Gfx::CreateMaterial(vfx02Shader, AdditiveDesc) };
	MaterialHandle blendDoubleSidedHandle{ Gfx::CreateMaterial(vfx02Shader, blendDoubleSidedDesc) };
	MaterialHandle testMaterials[3]{ blendHandle, additiveHandle, blendDoubleSidedHandle };
	Transform testPlayerVfx02Transform{};
	const Vector3 testVfx02Pos{ 0.0f, 40.0f, 0.0f };
	testPlayerVfx02Transform.SetPosition(testVfx02Pos);
	Gfx::SetMaterialParameter(blendHandle, VfxBlendTestParameterCB{ {1.0f, 0.0f, 0.0f, 0.5f} });
	Gfx::SetMaterialParameter(additiveHandle, VfxBlendTestParameterCB{ {0.0f, 1.0f, 0.0f, 0.5f} });
	Gfx::SetMaterialParameter(blendDoubleSidedHandle, VfxBlendTestParameterCB{ {0.0f, 0.0f, 1.0f, 0.5f} });

	VfxMeshTest vfxMeshTest{};
	if (!vfxMeshTest.Setup()) DEBUG_LOG_ERROR("VfxMeshTestの初期化に失敗しました\n");

	VfxParticleTest vfxParticleTest{};
	if (!vfxParticleTest.Setup()) DEBUG_LOG_ERROR("VfxParticleTestの初期化に失敗しました\n");

	VfxStressTest vfxStressTest{};
	if (!vfxStressTest.Setup()) DEBUG_LOG_ERROR("VfxStressTestの初期化に失敗しました\n");

	VfxEditorTest vfxEditorTest{};
	if (!vfxEditorTest.Setup(vfxParticleTest)) DEBUG_LOG_ERROR("VfxEditorTestの初期化に失敗しました\n");

	ToneMappingTest toneMappingTest{};
	if (!toneMappingTest.Setup()) DEBUG_LOG_ERROR("ToneMappingTestの初期化に失敗しました\n");

	// ゲームループ
	while (TSLib::ProcessMessage() && !Input::IsKeyPushed(KeyCode::Button::ESC) && !Input::IsPadPushed(PadCode::Button::BACK))
	{
		TSLib::BeginFrame(); // フレーム開始処理

		// 更新時間の計測
		{
			// この変数が作られた瞬間から計測開始
			const auto updateCpuTiming{ Debug::BeginCPUTiming(updateCpuTimeMetric) };
			// デバッグの確認
			Debug::SubmitMetric(fpsMetric, Time::FPS());

			Debug::SubmitMetric(addMetric, 2.0);
			Debug::SubmitMetric(addMetric, 3.0);

			Debug::SubmitMetric(maxMetric, -5.0);
			Debug::SubmitMetric(maxMetric, -2.0);
			Debug::SubmitMetric(maxMetric, -8.0);
			if (Input::IsKeyPushed(KeyCode::Button::F3)) Debug::SetOverlayVisible(!Debug::IsOverlayVisible());
			if (Input::IsKeyPushed(KeyCode::Button::F4)) Debug::SelectNextOverlayChannel();
			if (Input::IsKeyPushed(KeyCode::Button::F5)) Debug::SelectPreviousOverlayChannel();

			// Debug Primitiveは即時方式なので、表示したいフレームごとに提出する
			Debug::SubmitLine(debugLine);
			Debug::SubmitBox(debugBox);
			Debug::SubmitSphere(debugSphere);
			Debug::SubmitCapsule(debugCapsule);

			time += Time::DeltaTime();

			if (Input::IsKeyPushed(KeyCode::Button::T) || Input::IsPadPushed(PadCode::Button::Y)) useThreeTone = !useThreeTone; // TかYでToon切り替え
			if (Input::IsKeyPushed(KeyCode::Button::TAB))
			{
				isLocked = !isLocked;

				const CursorMode mode{ isLocked ? CursorMode::Locked : CursorMode::Normal };

				if (!App::SetCursorMode(mode)) DEBUG_LOG_ERROR("マウスカーソルの状態変更に失敗しました\n");
			}

			// ライト回転をして影響を確認
			sceneLight.directional.direction = { std::cos(time), -0.6f, std::sin(time) };

			// Terrain操作
			float heightSpeed{ 3.0f };
			if (Input::IsKeyPress(KeyCode::Button::UP) || Input::IsPadPress(PadCode::Button::UP)) heightFactor += heightSpeed * Time::UnscaledDeltaTime();
			if (Input::IsKeyPress(KeyCode::Button::DOWN) || Input::IsPadPress(PadCode::Button::DOWN)) heightFactor -= heightSpeed * Time::UnscaledDeltaTime();
			if (Input::IsKeyPushed(KeyCode::Button::D2) || Input::IsPadPushed(PadCode::Trigger::RIGHT)) tessFactor *= 2.0f;
			if (Input::IsKeyPushed(KeyCode::Button::D1) || Input::IsPadPushed(PadCode::Trigger::LEFT)) tessFactor /= 2.0f;
			tessFactor = std::clamp(tessFactor, 2.0f, 64.0f);

			heightFactor = std::clamp(heightFactor, -20.0f, 20.0f);

			// FPS操作
			if (Input::IsKeyPushed(KeyCode::Button::D3)) Time::SetTargetFPS(30); // 30FPS
			if (Input::IsKeyPushed(KeyCode::Button::D6)) Time::SetTargetFPS(60); // 60FPS
			if (Input::IsKeyPushed(KeyCode::Button::D0)) Time::SetTargetFPS(120); // 120FPS モニターが120Hz以上である必要あり
			if (Input::IsKeyPushed(KeyCode::Button::RIGHT) || Input::IsPadPushed(PadCode::Button::RIGHT)) timeScale += 0.1f;
			if (Input::IsKeyPushed(KeyCode::Button::LEFT) || Input::IsPadPushed(PadCode::Button::LEFT)) timeScale -= 0.1f;
			timeScale = std::clamp(timeScale, 0.0f, 10.0f); // 最大でもタイムスケールは10にとどめておく
			Time::SetTimeScale(timeScale);

			// カメラ回転
			if (Input::IsMousePress(MouseCode::Click::RIGHT)) // 右クリック中だけ動かす
			{
				const Vector2Int mouseDelta{ Input::GetMouseDelta() };
				cameraYaw += static_cast<float>(mouseDelta.x) * MOUSE_SENSITIVITY;
				cameraPtich += static_cast<float>(mouseDelta.y) * MOUSE_SENSITIVITY; // クライアント座標では下方向がプラス
				cameraYaw = Math::NormalizeAngle(cameraYaw); // Yawが際限なく大きくなるのを防ぐ
				// 真下、真上を超えてカメラが反転しないようにする
				cameraPtich = std::clamp(cameraPtich, -MAX_CAMERA_PITCH, MAX_CAMERA_PITCH);
				// 保存している角度から毎回Quaternionを作り出す
				camera.transform.SetRotation(Quaternion::FromEuler({ cameraPtich, cameraYaw, 0.0f }));
			}
			const Vector2 padLook{ Input::GetPadStickValue(PadCode::Stick::RIGHT) };
			if (padLook != Vector2::Zero)
			{
				cameraYaw += padLook.x * PAD_CAMERA_SPEED * Time::UnscaledDeltaTime();
				cameraPtich += padLook.y * PAD_CAMERA_SPEED * Time::UnscaledDeltaTime();
				cameraYaw = Math::NormalizeAngle(cameraYaw);
				cameraPtich = std::clamp(cameraPtich, -MAX_CAMERA_PITCH, MAX_CAMERA_PITCH);
				camera.transform.SetRotation(Quaternion::FromEuler({ cameraPtich, cameraYaw, 0.0f }));
			}

			// カメラ移動
			Vector3 dir{ Vector3::Zero };
			const Quaternion cameraRotation{ camera.transform.GetRotation() };
			const Vector3 cameraForward{ cameraRotation.RotateVector(Vector3::Forward) };
			const Vector3 cameraRight{ cameraRotation.RotateVector(Vector3::Right) };
			if (Input::IsKeyPress(KeyCode::Button::W)) dir += cameraForward;
			if (Input::IsKeyPress(KeyCode::Button::A)) dir -= cameraRight;
			if (Input::IsKeyPress(KeyCode::Button::S)) dir -= cameraForward;
			if (Input::IsKeyPress(KeyCode::Button::D)) dir += cameraRight;
			const Vector2 padMove{ Input::GetPadStickValue(PadCode::Stick::LEFT, true) };
			dir += cameraRight * padMove.x;
			dir += cameraForward * padMove.y;
			float speed{ 8.0f };
			dir.Normalize();
			camera.transform.Translate(dir * speed * Time::DeltaTime());

			// AABB確認
			Box playerAABB{ objectPosition.GetPosition() + Vector3{-0.5f, 0.0f, -0.5f}, objectPosition.GetPosition() + Vector3{0.5f, 2.0f,  0.5f} };
			if (Collision::Intersect(playerAABB, debugCube)) hitColor = { 1.0f, 0.0f, 0.0f, 1.0f };
			else hitColor = { 0.0f, 1.0f, 0.0f, 1.0f };


			// 3Dモデルアニメーション
			// クリップ0または現在のクリップから、クリップ1へ遷移
			if (Input::IsKeyPushed(KeyCode::Button::C) || Input::IsPadPushed(PadCode::Button::A)) Gfx::CrossFadeAnim(alienModelAnim, ALIEN_ANIM_1, ALIEN_BLEND_DURATION, true, 1.0f);
			// クリップ1または現在のクリップから、クリップ0へ遷移
			if (Input::IsKeyPushed(KeyCode::Button::V) || Input::IsPadPushed(PadCode::Button::X)) Gfx::CrossFadeAnim(alienModelAnim, ALIEN_ANIM_0, ALIEN_BLEND_DURATION, true, 1.0f);
			// ブレンド中でも通常再生へ即座に切り替える 古いblend状態が残らないことを確認する
			if (Input::IsKeyPushed(KeyCode::Button::X) || Input::IsPadPushed(PadCode::Button::B)) Gfx::PlayAnim(alienModelAnim, ALIEN_ANIM_0, true, 1.0f);
			// ブレンドを含めて一時停止
			if (Input::IsKeyPushed(KeyCode::Button::P) || Input::IsPadPushed(PadCode::Button::LEFT_SHOULDER)) Gfx::PauseAnim(alienModelAnim);
			// 停止位置から再開
			if (Input::IsKeyPushed(KeyCode::Button::O) || Input::IsPadPushed(PadCode::Button::RIGHT_SHOULDER)) Gfx::ResumeAnim(alienModelAnim);
			// 再生とブレンドを停止
			if (Input::IsKeyPushed(KeyCode::Button::B) || Input::IsPadPushed(PadCode::Button::LEFT_THUMB)) Gfx::StopAnim(alienModelAnim);
			Gfx::UpdateAnim(alienModelAnim, Time::DeltaTime());

			std::string fpsValue{ std::format("CurrentMeasuredFPS : {:.1f}", Time::FPS()) };
			std::string targetFPS{ std::format("CurrentSettingFPS : {}", Time::GetTargetFPS()) };
			std::string unscaledDeltaTime{ std::format("CurrentUnscaledDeltaTime: {:.6f}", Time::UnscaledDeltaTime()) };
			std::string deltaTime{ std::format("CurrentDeltaTime : {:.3f}", Time::DeltaTime()) };
			std::string timeScale{ std::format("CurrentTimeScale : {:.2f}", Time::GetTimeScale()) };
			const std::string lodText{ std::format("Current LOD : {}", lodFieldState.currentLevelIndex) };

			// ウィンドウモード変更チェック
			if (Input::IsKeyPushed(KeyCode::Button::RETURN) || Input::IsPadPushed(PadCode::Button::START)) isFullscreen = !isFullscreen;
			if (isFullscreen) App::SetWindowMode(WindowMode::BorderlessFullscreen);
			else  App::SetWindowMode(WindowMode::Windowed);

			Gfx::SetCamera(camera); // 3D描画前に呼ぶ
			Gfx::SetSceneLight(sceneLight);
		}
	
		vfxMeshTest.Update(Time::UnscaledDeltaTime());

		vfxParticleTest.Update(Time::UnscaledDeltaTime());
		vfxStressTest.Update(Time::UnscaledDeltaTime());
		toneMappingTest.Update();

		Gfx::UpdateAnim(gamePlayerInstance, Time::DeltaTime());
		Gfx::UpdateAnim(normalMapInstance, Time::DeltaTime());

		rootMotionTest.Update(gamePlayerInstance, gamePlayerTransform, Time::DeltaTime());
		socketTest.Update(gamePlayerInstance, gamePlayerTransform, Time::DeltaTime());
		crossFadeTest.Update(gamePlayerInstance, Time::DeltaTime());

		Gfx::ClearScreen(); // 画面クリア
		
		Gfx::DrawAnimatedModel(alienModelAnim, objectPosition); // 3Dモデルアニメーション
		Gfx::DrawAnimatedModel(gamePlayerInstance, gamePlayerTransform);
		Gfx::DrawAnimatedModel(normalMapInstance, normalMapTransform);

		if (!useThreeTone) Gfx::DrawAnimatedModel(toonModelAnim, toonTransform); // 静的モデル(非toon)
		else Gfx::DrawAnimatedModel(toonModelAnim, toonTransform, threeToneMaterial); // 静的モデル(toon)

		// 3D基礎図形
		Gfx::DrawBox3D(cube, { 1.0f, 0.0f, 1.0f, 1.0f }, Primitive3DStyle::DebugLine);
		Gfx::DrawSphere3D(sphere, { 0.0f, 0.5f, 0.0f, 1.0f }, Primitive3DStyle::MeshWireframe);
		Gfx::DrawCylinder3D(cylinder, { 0.0f, 1.0f, 0.0f, 1.0f }, Primitive3DStyle::DebugLine);
		Gfx::DrawCapsule3D({ 0.0f, -2.0f, 5.0f }, { 0.0f,  0.0f, 5.0f }, 0.5f, { 0.2f, 1.0f, 0.3f }, Primitive3DStyle::Fill);
		Gfx::DrawPlane3D(plane, { 0.0f, 0.3f, 0.4f }, Primitive3DStyle::Fill);
		//Gfx::DrawLine3D({ 2.0f, 1.0f, 6.0f }, {-1.0f, -3.0f, 6.0f});
		// Gfx::DrawGrid3D({ 0.0f, -1.0f, 5.0f }, Quaternion::FromEuler(-45.0f * Math::DEG_TO_RAD, 0.0f, 0.0f), 10, 1.0f, {0.4f, 0.4f, 0.4f, 1.0f});
		 Gfx::DrawWorldAxisGrid3D({ 0.0f, -1.0f, 5.0f }, 10, 1.0f,{1.0f, 1.0f, 1.0f, 1.0}, {1.0f, 1.0f, 1.0f, 1.0f}, {1.0f, 1.0f, 1.0f, 1.0f});
		Gfx::DrawAxis3D(objectPosition.GetPosition(), objectPosition.GetRotation());
		 //Gfx::DrawAABB3D(playerAABB,hitColor);
		 //Gfx::DrawAABB3D(debugCube,{ 0.0f, 0.0f, 1.0f, 1.0f });

		float scale{ 10.0f };
		for (int x = 0; x < 10; x++)
		{
			for (int z = 0; z < 10; z++)
			{
				Gfx::DrawTerrain({ -15.0f + (x * scale), -4.0f, 3.0f + (z * scale)}, scale, tessFactor, heightFactor, {1.0f, 0.0f, 0.0f, 1.0f}, heightMap);
			}
		}

		// LOD描画
		Gfx::DrawLODModel(levels, lodFieldState,lodFieldPosition, LOD_HYSTERESIS_DISTANCE);
		Gfx::DrawAxis3D(lodFieldPosition.GetPosition(), lodFieldPosition.GetRotation(), 10.0f);

		// VFXTest
		for (std::size_t i = 0; i < 3; i++)
		{
			testPlayerVfx02Transform.SetPosition(testVfx02Pos + Vector3{ 2.0f * i, 0.0f, 0.0f });
			Gfx::DrawAnimatedModel(toonModelAnim, testPlayerVfx02Transform, testMaterials[i]);
		}

		vfxMeshTest.Draw();
		toneMappingTest.Draw(camera);

		//Gfx::DrawString(fpsValue.c_str(), { 0.0f, 0.0f });
		//Gfx::DrawString(targetFPS.c_str(), { 0.0f, 30.0f });
		//Gfx::DrawString(unscaledDeltaTime.c_str(), { 0.0f, 60.0f });
		//Gfx::DrawString(deltaTime.c_str(), { 0.0f, 90.0f });
		//Gfx::DrawString(timeScale.c_str(), { 0.0f, 120.0f });
		//Gfx::DrawString(lodText.c_str(), { 0.0f, 150.0f });

		// 最後に使用した入力機器に対応する操作ガイドを右下へ表示
		TexHandle inputGuide{};
		if (Input::GetInputMethod() == InputMethod::KeyboardMouse) inputGuide = keyboardGuide;
		if (Input::GetInputMethod() == InputMethod::GamePad) inputGuide = gamePadGuide;

		constexpr Vector2 GUIDE_POSITION{ 1380.0f, 695.0f };
		constexpr Vector2 GUIDE_SCALE{ 0.3f, 0.3f };
		if (inputGuide.IsValid()) Gfx::DrawSprite(inputGuide, GUIDE_POSITION, GUIDE_SCALE);

		TSLib::EndFrame(); // フレーム終了処理
	}

	toneMappingTest.Shutdown();
	vfxEditorTest.Shutdown();
	vfxStressTest.Shutdown();
	vfxMeshTest.Shutdown();
	vfxParticleTest.Shutdown();
	TSLib::Finish(); // 終了
	return 0;
}
