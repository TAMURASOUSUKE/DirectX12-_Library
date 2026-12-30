#include "../Src/Facade/TSLib.h"
#include <string> // テスト用
#include <algorithm>

// テスト用として渡す定数バッファ
struct GrayScaleParameter
{
	float strength{ 1.0f };
	float padding[3]{}; // 16byteに合うように対策
};

// 色の補正を掛けるCB(複数のパラメータを渡せるかのテスト)
struct ColorOffsetParameter
{
	float red{ 0.0f };
	float green{ 0.0f };
	float blue{ 0.0f };
	float padding{ 0.0f };
};

// Sprite外部テスト
struct InverseParameter
{
	float strength{ 0.0f };
	float padding[3]{};
};

// Spriteが複数のパラメータの影響を受けることができるかのテスト
struct GlitchParameter
{
	float time{ 0.0f };
	float strength{ 1.0f };
	float chromaticOffset{ 0.008f };
	float scanlineCount{ 80.0f };
};

struct GlitchColorParameter
{
	float red{ 0.0f };
	float green{ 1.0f };
	float blue{ 1.0f };
	float amount{ 0.35f };
};

// 現在のグリッチをアトラス対応させるもの
struct AtlasParameter
{
	Vector4 atlasUVRect;
	float bandCount{ 24.0f }; // 作る帯の数
	float padding[3]; 
};

// 追加Textureのテスト
struct SlotSelectParameter
{
	int slotIndex{ 0 };
	float padding[3]{ 0.0f, 0.0f, 0.0f };
};

// エントリーポイント
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
	const Vector2 windowSize{ 1920.0f, 1080.0f };

	// 初期化 失敗したら-1を返す
	if (!TSLib::Initialize(L"GraphicsTest2D", static_cast<int>(windowSize.x), static_cast<int>(windowSize.y)))return -1;
	Time::SetTargetFPS(0);

	// ハンドルの取得
	// PostEffect
	ShaderHandle grayScalePS{ Gfx::LoadShader(L"Shaders/GrayScalePS.hlsl", ShaderUsage::PostEffect, ShaderStage::Pixel) };
	MaterialHandle grayScaleMaterial{ Gfx::CreateMaterial(grayScalePS) };
	GrayScaleParameter grayScaleParam{};
	ColorOffsetParameter colorOffsetParam{};
	bool isGrayScale{ false }; // グレースケールを掛けるか

	// SpriteShader
	ShaderHandle inverseSpritePS{ Gfx::LoadShader(L"Shaders/InverseSpritePS.hlsl", ShaderUsage::Sprite, ShaderStage::Pixel) };
	MaterialHandle inverseSpriteMaterial{ Gfx::CreateMaterial(inverseSpritePS) };
	InverseParameter inverseParam{};
	ShaderHandle glitchPS{ Gfx::LoadShader(L"Shaders/GlitchSpritePS.hlsl", ShaderUsage::Sprite, ShaderStage::Pixel) };
	MaterialHandle glitchMaterial{ Gfx::CreateMaterial(glitchPS) };
	GlitchParameter glitch{};
	GlitchColorParameter glitchColor{};
	AtlasParameter atlasParameter{};
	AtlasParameter fullParameter{ {0.0f, 0.0f, 1.0f, 1.0f }, 24.0f }; // アトラスではないもの用
	Gfx::SetMaterialParameter(glitchMaterial, 1, glitchColor);
	//Gfx::Unload(inverseSpriteMaterial);
	//inverseSpriteMaterial = {};

	// Texture
	Vector2 enemyPos{ 100.0f, 100.0f };
	TexHandle background{ Gfx::LoadTexture("Res/bg.png") }; // 背景のハンドル取得
	TexHandle enemy{ Gfx::LoadTexture("Res/enemy.png") }; // Enemyのハンドル取得
	TexHandle player{ Gfx::LoadTexture("Res/player.png") }; // Playerのハンドル取得
	TexHandle minivan{ Gfx::LoadTexture("Res/Minivan.png") }; // sRGBテスト
	TexHandle keyboardGuide{ Gfx::LoadTexture("Res/InputGuide_2D_KeyboardMouse.png") }; // キーボード・マウス操作ガイド
	TexHandle gamePadGuide{ Gfx::LoadTexture("Res/InputGuide_2D_GamePad.png") }; // ゲームパッド操作ガイド
	TexHandle runtimeTexture{}; // 実行中にロードができるか確認
	bool hasLoadedRuntimeTexture{ false };

	// Atlas
	TextureAtlas idleAnim{ Gfx::LoadTextureAtlas("Res/Idle.png", 8, 1, 8) }; // IdleMotion
	TextureAtlas runAnim{ Gfx::LoadTextureAtlas("Res/Run.png", 8, 1, 8) }; // RunMotion
	TextureAtlas attack01Anim{ Gfx::LoadTextureAtlas("Res/Attack1.png", 8, 1, 8) }; // Attack01Motion
	TextureAtlas attack02Anim{ Gfx::LoadTextureAtlas("Res/Attack2.png", 8, 1, 8) }; // Attack01Motion
	TextureAtlas JumpAnim{ Gfx::LoadTextureAtlas("Res/Jump.png", 2, 1, 2) }; // JumpMotion
	TextureAtlas FallAnim{ Gfx::LoadTextureAtlas("Res/Fall.png", 2, 1, 2) }; // FallMotion
	// アトラスをまとめた配列
	TextureAtlas atlasAnims[]{ idleAnim, runAnim, attack01Anim, attack02Anim, JumpAnim, FallAnim };
	// アトラス配列と順をそろえる
	SpriteAnimationState atlasAnimDescs[]{ {0, idleAnim.frameCount - 1,0.1f, true}, {0, runAnim.frameCount - 1, 0.1f, true}, {0, attack01Anim.frameCount - 1, 0.1f, false}, {0, JumpAnim.frameCount - 1, 0.1f, true} }; 
	SpriteFlip flip{ SpriteFlip::None };
	int atlasAnimIndex{ 0 };
	int atlasDescIndex{ 0 };
	bool isAttacking{ false };
	int attackAtlasIndex{ 2 };

	// あたり判定(テスト)
	Rect testRect01{ {200.0f, 200.0f}, {30.0f, 30.0f} };
	Rect testRect02{ {400.0f, 400.0f}, {30.0f, 30.0f} };
	Vector4 debugColor{ 1.0f, 1.0f, 1.0f, 1.0f };

	// タイムスケール
	constexpr float ANIM_FRAME_DURATION{ 1.0f / 10.0f };
	float timeScale{ 1.0f };
	float time{ 0.0f };
	int spriteAnimTime{ 0 };

	// 追加tテクスチャチェック(未設定確認のため用意しているが03は読み込んでない)
	constexpr int TEST_TEXTURES_COUNT{ 4 };
	int slotIndex{ 0 };
	TexHandle testTex0{ Gfx::LoadTexture("Res/vfx_test_t0_checker.png", TextureUsage::Color) };
	TexHandle testTex1{ Gfx::LoadTexture("Res/vfx_test_t1_gradient.png", TextureUsage::Color) };
	TexHandle testTex2{ Gfx::LoadTexture("Res/vfx_test_t2_radial.png", TextureUsage::Color) };
	ShaderHandle userTextureShader{ Gfx::LoadShader(L"Shaders/UserTextureShaderPS.hlsl", ShaderUsage::Sprite, ShaderStage::Pixel) };
	MaterialHandle userTextureMaterial{ Gfx::CreateMaterial(userTextureShader) };
	// 実際の外部textureの設定
	Gfx::SetMaterialTexture(userTextureMaterial, 0, testTex0);
	Gfx::SetMaterialTexture(userTextureMaterial, 1, testTex1);
	Gfx::SetMaterialTexture(userTextureMaterial, 2, testTex2);

	Debug::SetOverlayVisible(true); // 表示する

	// ゲームループ
	while (TSLib::ProcessMessage() && !Input::IsKeyPushed(KeyCode::Button::ESC) && !Input::IsPadPushed(PadCode::Button::BACK))
	{
		TSLib::BeginFrame(); // フレーム開始処理
		time += Time::DeltaTime();
		glitch.time += Time::DeltaTime();

		if (Input::IsKeyPushed(KeyCode::Button::TAB) && !hasLoadedRuntimeTexture)
		{
			runtimeTexture = Gfx::LoadTexture("Res/T_003_sword_01_01.png");
			hasLoadedRuntimeTexture = runtimeTexture.IsValid();
		}

		// 操作(矩形判定確認やキャラクター動作確認に使っています)
		Vector2 dir{ Vector2::Zero };
		if (Input::IsKeyPress(KeyCode::Button::W))
		{
			dir.y -= 1.0f;
		}
		if (Input::IsKeyPress(KeyCode::Button::A)) 
		{ 
			// 移動と反転
			dir.x -= 1.0f;  
			if(!isAttacking && Time::GetTimeScale() != 0.0f) flip = SpriteFlip::Horizontal; 
		}
		if (Input::IsKeyPress(KeyCode::Button::S))
		{
			dir.y += 1.0f;
		}
		if (Input::IsKeyPress(KeyCode::Button::D)) 
		{
			// 移動と反転
			dir.x += 1.0f;
			if (!isAttacking && Time::GetTimeScale() != 0.0f) flip = SpriteFlip::None;
		}
		const Vector2 padMove{ Input::GetPadStickValue(PadCode::Stick::LEFT) };
		dir += padMove;
		if (!isAttacking && Time::GetTimeScale() != 0.0f)
		{
			if (padMove.x < 0.0f) flip = SpriteFlip::Horizontal;
			else if (padMove.x > 0.0f) flip = SpriteFlip::None;
		}
		dir.Normalize();

		// 攻撃アニメーション
		constexpr int ATTACK_INDEX{ 2 };
		if (!isAttacking && (Input::IsMousePushed(MouseCode::Click::LEFT) || Input::IsPadPushed(PadCode::Button::A)) && Time::GetTimeScale() != 0.0f)
		{
			isAttacking = true;
			attackAtlasIndex = 2;
			atlasAnimDescs[ATTACK_INDEX].Reset();
		}
		if (!isAttacking && (Input::IsMousePushed(MouseCode::Click::RIGHT) || Input::IsPadPushed(PadCode::Button::X)) && Time::GetTimeScale() != 0.0f)
		{
			isAttacking = true;
			attackAtlasIndex = 3;
			atlasAnimDescs[ATTACK_INDEX].Reset();
		}

		// 攻撃->移動->Idleアニメーション
		if (isAttacking)
		{
			atlasAnimIndex = attackAtlasIndex;
			atlasDescIndex = 2;
			dir = Vector2::Zero;
		}
		else if (dir != Vector2::Zero)
		{
			atlasAnimIndex = 1;
			atlasDescIndex = 1;
		}
		else
		{
			if (Time::GetTimeScale() != 0.0f)
			{
				atlasAnimIndex = 0;
				atlasDescIndex = 0;
			}
		}


		float moveSpeed{ 300.0f }; // 1秒間に移動するピクセル
		testRect01.position += dir * moveSpeed * Time::DeltaTime();
		// シェーダーを掛けたSpriteの挙動も見たのでそっちも動かす
		enemyPos += dir * moveSpeed * Time::DeltaTime();

		if (Collision::Intersect(testRect01, testRect02)) debugColor = { 1.0f, 0.0f, 0.0f, 1.0f };
		else debugColor = { 1.0f, 1.0f, 1.0f, 1.0f };

		// PostEffect操作
		float rate{ 0.5f }; // パラメータを動かす速度
		if (Input::IsKeyPushed(KeyCode::Button::D5) || Input::IsPadPushed(PadCode::Button::Y)) isGrayScale = true; // グレースケール変更
		if (Input::IsKeyPushed(KeyCode::Button::D4) || Input::IsPadPushed(PadCode::Button::B)) isGrayScale = false; // 元の色へ戻す
		if (Input::IsKeyPress(KeyCode::Button::D7) || Input::IsPadPress(PadCode::Button::LEFT_SHOULDER)) grayScaleParam.strength -= rate * Time::UnscaledDeltaTime();
		if (Input::IsKeyPress(KeyCode::Button::D8) || Input::IsPadPress(PadCode::Button::RIGHT_SHOULDER)) grayScaleParam.strength += rate * Time::UnscaledDeltaTime();
		if (Input::IsKeyPress(KeyCode::Button::R)) colorOffsetParam.red = 0.5f - 0.5f * std::sinf(time);
		if (Input::IsKeyPress(KeyCode::Button::G)) colorOffsetParam.green = 0.5f - 0.5f * std::sinf(time);
		if (Input::IsKeyPress(KeyCode::Button::B)) colorOffsetParam.blue = 0.5f - 0.5f * std::sinf(time);
		grayScaleParam.strength = std::clamp(grayScaleParam.strength, 0.0f, 1.0f);
		Gfx::SetMaterialParameter(grayScaleMaterial, grayScaleParam);
		Gfx::SetMaterialParameter(grayScaleMaterial, 1, colorOffsetParam);
		if (isGrayScale) Gfx::DrawPostEffect(grayScaleMaterial);

		// Sprite操作
		float glitchSpeed{ 3.0f };
		if (Input::IsKeyPress(KeyCode::Button::D9) || Input::IsPadPress(PadCode::Trigger::LEFT)) inverseParam.strength = 0.5f + 0.5f * std::sinf(time);
		if (Input::IsKeyPress(KeyCode::Button::L) || Input::IsPadPress(PadCode::Trigger::RIGHT)) glitch.strength = 1.0f;
		if (Input::IsKeyPress(KeyCode::Button::J) || Input::IsPadPress(PadCode::Button::RIGHT_THUMB)) glitch.strength = 0.0f;
		Gfx::SetMaterialParameter(inverseSpriteMaterial, inverseParam);
		Gfx::SetMaterialParameter(glitchMaterial, 0, glitch);

		// 2Dアニメーション更新
		Gfx::UpdateSpriteAnim(atlasAnims[atlasAnimIndex], atlasAnimDescs[atlasDescIndex], Time::DeltaTime());
		if (isAttacking && atlasAnimDescs[ATTACK_INDEX].isFinished) isAttacking = false;

		// 現在描画するアトラスとフレーム(シェーダー側で使うため計算)
		const TextureAtlas& currentAtlas{ atlasAnims[atlasAnimIndex] };
		const int frameIndex{ atlasAnimDescs[atlasDescIndex].GetFrameIndex() };
		// 一次元のフレーム番号を列・行へ変換
		const int column{ frameIndex % currentAtlas.columns };
		const int row{ frameIndex / currentAtlas.columns };
		// 1セル分のUV幅
		const float cellWidth{ 1.0f / static_cast<float>(currentAtlas.columns) };
		const float cellHeight{ 1.0f / static_cast<float>(currentAtlas.rows) };
		AtlasParameter atlasParameter{};
		// xyが左上、zwが右下
		atlasParameter.atlasUVRect = { column * cellWidth, row * cellHeight, (column + 1) * cellWidth, (row + 1) * cellHeight };
		atlasParameter.bandCount = 128.0f;
		
		// 追加テクスチャテスト
		if (Input::IsKeyPushed(KeyCode::Button::F11)) slotIndex = (slotIndex + 1) % TEST_TEXTURES_COUNT;
		Gfx::SetMaterialParameter(userTextureMaterial, SlotSelectParameter{ static_cast<int>(slotIndex) });
		if (Input::IsKeyPushed(KeyCode::Button::U))
		{
			Gfx::Unload(testTex0);
			testTex0 = {};
		}

		// FPS操作
		if (Input::IsKeyPushed(KeyCode::Button::D3) || Input::IsPadPushed(PadCode::Button::DOWN)) Time::SetTargetFPS(30); // 30FPS
		if (Input::IsKeyPushed(KeyCode::Button::D6) || Input::IsPadPushed(PadCode::Button::UP)) Time::SetTargetFPS(60); // 60FPS
		if (Input::IsKeyPushed(KeyCode::Button::D0) || Input::IsPadPushed(PadCode::Button::START)) Time::SetTargetFPS(120); // 120FPS モニターが120Hz以上である必要あり
		if (Input::IsKeyPushed(KeyCode::Button::RIGHT) || Input::IsPadPushed(PadCode::Button::RIGHT)) timeScale += 1.0f;
		if (Input::IsKeyPushed(KeyCode::Button::LEFT) || Input::IsPadPushed(PadCode::Button::LEFT)) timeScale -= 1.0f;
		timeScale = std::clamp(timeScale, 0.0f, 10.0f); // 最大でもタイムスケールは10にとどめておく
		Time::SetTimeScale(timeScale);

		std::string fpsValue{ std::format("CurrentMeasuredFPS : {:.1f}", Time::FPS()) };
		std::string targetFPS{ std::format("CurrentSettingFPS : {}", Time::GetTargetFPS()) };
		std::string unscaledDeltaTime{ std::format("CurrentUnscaledDeltaTime: {:.6f}", Time::UnscaledDeltaTime()) };
		std::string deltaTime{ std::format("CurrentDeltaTime : {:.3f}", Time::DeltaTime()) };
		std::string timeScale{ std::format("CurrentTimeScale : {:.2f}", Time::GetTimeScale()) };

		Gfx::ClearScreen(); // 画面クリア(黒)

		// スプライトバッチテスト
		Gfx::DrawSpriteSized(background, { 0.0f, 0.0f }, windowSize, 0.0f, SpriteFlip::None, Vector4::One, Vector2::Zero, Vector2::One, RenderLayer::BackGround);

		// Shaderテスト
		Gfx::DrawSprite(enemy, { 100.0f, 300.0f }, Vector2::One, 0.0f, SpriteFlip::None, { 1.0f, 0.0f, 0.0f, 1.0f });

		Gfx::DrawSprite(minivan, { 300.0f, 300.0f });

		Gfx::DrawSprite(enemy, { 500.0f, 300.0f }, inverseSpriteMaterial);

		Gfx::DrawSprite(minivan, { 800.0f, 300.0f }, inverseSpriteMaterial, Vector2::One, 0.0f, SpriteFlip::None, { 1.0f, 1.0f, 1.0f, 0.5f + 0.5f * sinf(time) });

		Gfx::DrawSprite(enemy, { 900.0f, 300.0f }, Vector2::One, 0.0f, SpriteFlip::Vertical, { 1.0f, 1.0f, 1.0f, 0.5f });

		Gfx::SetMaterialParameter(glitchMaterial, 2, fullParameter);
		Gfx::DrawSprite(enemy, { 900.0f, 300.0f }, glitchMaterial, { 1.0f, 1.0f }, 0.0f, SpriteFlip::Horizontal);

		// if (runtimeTexture.IsValid()) Gfx::DrawSprite(runtimeTexture, { 500.0f, 300.0f });

		// アニメーションテスト
		Gfx::SetMaterialParameter(glitchMaterial, 2, atlasParameter);
		Gfx::DrawSprite(atlasAnims[atlasAnimIndex], atlasAnimDescs[atlasDescIndex].GetFrameIndex(), enemyPos, glitchMaterial, { 3.0f, 3.0f }, 0.0f, flip);

		//Gfx::DrawCapsule({30.0f, 30.0f}, {30.0f, 200.0f}, 40.0f, {1.0f, 1.0f, 1.0f, 1.0f}, true);
		//Gfx::DrawCapsule({120.0f, 80.0f}, {120.0f, 200.0f}, 40.0f, { 0.0f, 1.0f, 0.0f, 1.0f }, true);
		//Gfx::DrawCircle({ 120.0f, 300.0f }, 30.0f, { 1.0f, 0.0f, 1.0f, 1.0f });
		//Gfx::DrawCircle({ std::sinf(t) * 50.0f + 600.0f, 300.0f}, 30.0f, {std::clamp(std::sinf(t), 0.0f, 1.0f), 0.0f, 0.0f, 1.0f});

		//Gfx::DrawBox(testRect01.GetMinPos(), testRect01.GetMaxPos());
		//Gfx::DrawBox(testRect02.GetMinPos(), testRect02.GetMaxPos(), 0.0f, debugColor);

		// 追加テクスチャ
		Gfx::DrawSprite(enemy, { 800.0f, 800.0f }, userTextureMaterial);

		Gfx::DrawString(fpsValue.c_str(), { 0.0f, 0.0f });
		Gfx::DrawString(targetFPS.c_str(), { 0.0f, 30.0f });
		Gfx::DrawString(unscaledDeltaTime.c_str(), { 0.0f, 60.0f });
		Gfx::DrawString(deltaTime.c_str(), { 0.0f, 90.0f });
		Gfx::DrawString(timeScale.c_str(), { 0.0f, 120.0f });

		// 最後に使用した入力機器に対応する操作ガイドを右下へ表示
		TexHandle inputGuide{};
		if (Input::GetInputMethod() == InputMethod::KeyboardMouse) inputGuide = keyboardGuide;
		if (Input::GetInputMethod() == InputMethod::GamePad) inputGuide = gamePadGuide;

		constexpr Vector2 GUIDE_POSITION{ 1380.0f, 695.0f };
		constexpr Vector2 GUIDE_SCALE{ 0.3f, 0.3f };
		if (inputGuide.IsValid()) Gfx::DrawSprite(inputGuide, GUIDE_POSITION, GUIDE_SCALE, 0.0f, SpriteFlip::None, {1.0f, 1.0f, 1.0f, 0.5f});

		TSLib::EndFrame(); // フレーム終了処理
	}
	TSLib::Finish(); // 終了
	return 0;
}
