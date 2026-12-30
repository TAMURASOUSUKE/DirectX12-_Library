#pragma once
#include <array>
#include <cmath>
#include <format>
#include <string>
#include "../Src/Facade/TSLib.h"

// Tone MappingとPostEffectの順番のテスト 色ごとに明るさを変えた板をカメラの正面へ並べる
// UでPostEffectの掛け方を切り替えて見比べる Hで板を隠す
// Iで露出を1段上げ Kで1段下げる 1段下げると絵が右へ1列ずれて見えれば正しい
// JでBloomを切り替える Lでしきい値を1と0に切り替える
// COPYは画面をそのまま写すだけなので 何回掛けてもNONEと同じ絵になれば正しい
struct ToneMappingTest
{
	static constexpr std::array<float, 6> BRIGHTNESS{ 0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f }; // 左から右へ掛ける明るさ

	// 1行分の色と名前
	struct ColorRow
	{
		Vector3 color;
		const char* name;
	};

	// PostEffectの掛け方
	struct EffectMode
	{
		const char* name;
		int beforeCopyCount; // Tone Mappingの前にそのまま写す回数
		int afterCopyCount; // Tone Mappingの後にそのまま写す回数
		bool isGrayBefore; // Tone Mappingの前に白黒にするか
		bool isGrayAfter; // Tone Mappingの後に白黒にするか
	};

	static constexpr std::array<EffectMode, 7> MODES
	{ {
		{ "NONE", 0, 0, false, false },
		{ "COPY x1 BEFORE", 1, 0, false, false },
		{ "COPY x2 BEFORE", 2, 0, false, false },
		{ "COPY x1 AFTER", 0, 1, false, false },
		{ "COPY x2 BEFORE + x3 AFTER", 2, 3, false, false },
		{ "GRAY BEFORE", 0, 0, true, false },
		{ "GRAY AFTER", 0, 0, false, true },
	} };

	// GrayScalePS.hlslのGrayScaleParameterと同じ並び
	struct alignas(16) GrayScaleParameter
	{
		float strength{ 1.0f };
		float padding[3]{};
	};

	static constexpr std::size_t ROW_COUNT{ 5 }; // 色の数
	static constexpr float DISTANCE{ 1.0f }; // カメラから板までの距離
	static constexpr Vector2 CELL_SIZE{ 0.2f, 0.12f }; // 板1枚の大きさ
	static constexpr Vector2 CELL_PITCH{ 0.21f, 0.13f }; // 板の間隔
	static constexpr float LABEL_GAP{ 30.0f }; // 板と文字の間隔(px)

	// 青の明るさ4倍は(0.4, 1.4, 4.0)で 手計算の答え合わせに使った色と同じ
	const std::array<ColorRow, ROW_COUNT> rows
	{ {
		{ { 0.10f, 0.35f, 1.0f }, "BLUE" },
		{ { 1.0f, 0.10f, 0.05f }, "RED" },
		{ { 1.0f, 0.40f, 0.05f }, "ORANGE" },
		{ { 0.10f, 1.0f, 0.20f }, "GREEN" },
		{ { 1.0f, 1.0f, 1.0f }, "WHITE" },
	} };

	ShaderHandle colorShader{}; // 頂点色をそのまま返すPixelShader
	MaterialHandle colorMaterial{}; // 板のMaterial
	ShaderHandle copyShader{}; // 画面をそのまま写すPixelShader
	MaterialHandle copyMaterial{}; // 画面をそのまま写すMaterial
	ShaderHandle grayShader{}; // 画面を白黒にするPixelShader
	MaterialHandle grayMaterial{}; // 画面を白黒にするMaterial
	bool isVisible{ true }; // 板を表示するか
	std::size_t modeIndex{ 0 }; // 今のPostEffectの掛け方

	bool Setup()
	{
		colorShader = Gfx::LoadShader(L"VfxMeshTestPS.hlsl", ShaderUsage::VFX, ShaderStage::Pixel);
		copyShader = Gfx::LoadShader(L"../Src/Shaders/PostEffectPS.hlsl", ShaderUsage::PostEffect, ShaderStage::Pixel);
		grayShader = Gfx::LoadShader(L"../GraphicsTest2D/Shaders/GrayScalePS.hlsl", ShaderUsage::PostEffect, ShaderStage::Pixel);
		if (!colorShader.IsValid() || !copyShader.IsValid() || !grayShader.IsValid()) return false;

		MaterialRenderDesc colorDesc{};
		colorDesc.blendMode = MaterialBlendMode::Blend;
		colorDesc.doubleSided = true;
		colorMaterial = Gfx::CreateMaterial(colorShader, colorDesc);
		copyMaterial = Gfx::CreateMaterial(copyShader);
		grayMaterial = Gfx::CreateMaterial(grayShader);
		if (!colorMaterial.IsValid() || !copyMaterial.IsValid() || !grayMaterial.IsValid()) return false;
		Gfx::SetMaterialParameter(grayMaterial, GrayScaleParameter{});
		return true;
	}

	void Shutdown()
	{
		Gfx::Unload(grayMaterial);
		Gfx::Unload(copyMaterial);
		Gfx::Unload(colorMaterial);
		Gfx::Unload(grayShader);
		Gfx::Unload(copyShader);
		Gfx::Unload(colorShader);
	}

	void Update()
	{
		if (Input::IsKeyPushed(KeyCode::Button::H)) isVisible = !isVisible;
		if (Input::IsKeyPushed(KeyCode::Button::U)) modeIndex = (modeIndex + 1) % MODES.size();
		if (Input::IsKeyPushed(KeyCode::Button::I)) Gfx::SetExposure(Gfx::GetExposure() + 1.0f);
		if (Input::IsKeyPushed(KeyCode::Button::K)) Gfx::SetExposure(Gfx::GetExposure() - 1.0f);

		BloomDesc bloom{ Gfx::GetBloom() };
		if (Input::IsKeyPushed(KeyCode::Button::J)) bloom.enabled = !bloom.enabled;
		if (Input::IsKeyPushed(KeyCode::Button::L)) bloom.threshold = bloom.threshold > 0.0f ? 0.0f : 1.0f;
		Gfx::SetBloom(bloom);
	}

	void Draw(const Camera& _camera) const
	{
		const EffectMode& mode{ MODES[modeIndex] };
		for (int i = 0; i < mode.beforeCopyCount; i++) Gfx::DrawPostEffect(copyMaterial, PostEffectTiming::BeforeToneMapping);
		if (mode.isGrayBefore) Gfx::DrawPostEffect(grayMaterial, PostEffectTiming::BeforeToneMapping);
		for (int i = 0; i < mode.afterCopyCount; i++) Gfx::DrawPostEffect(copyMaterial, PostEffectTiming::AfterToneMapping);
		if (mode.isGrayAfter) Gfx::DrawPostEffect(grayMaterial, PostEffectTiming::AfterToneMapping);

		if (!isVisible) return;

		const Quaternion rotation{ _camera.transform.GetRotation() };
		const Vector3 right{ rotation.RotateVector(Vector3::Right) };
		const Vector3 up{ rotation.RotateVector(Vector3::Up) };
		const Vector3 center{ _camera.transform.GetPosition() + rotation.RotateVector(Vector3::Forward) * DISTANCE };

		// 左上の板の中心 カメラの正面を0とした位置
		const Vector2 start{ -CELL_PITCH.x * (BRIGHTNESS.size() - 1) * 0.5f, CELL_PITCH.y * (ROW_COUNT - 1) * 0.5f };

		// 板と同じ距離で 1mが画面の何pxになるか
		const Vector2Int screen{ Gfx::GetVirtualSize() };
		const float pixelPerMeter{ static_cast<float>(screen.y) / (2.0f * std::tan(_camera.fieldOfViewY * 0.5f) * DISTANCE) };
		const Vector2 screenCenter{ screen.x * 0.5f, screen.y * 0.5f };

		for (std::size_t row = 0; row < ROW_COUNT; row++)
		{
			const float y{ start.y - CELL_PITCH.y * row };
			for (std::size_t column = 0; column < BRIGHTNESS.size(); column++)
			{
				const float x{ start.x + CELL_PITCH.x * column };
				const Vector3 color{ rows[row].color * BRIGHTNESS[column] };
				Gfx::DrawQuad3D(center + right * x + up * y, CELL_SIZE, colorMaterial, BillboardMode::None, rotation, { color.x, color.y, color.z, 1.0f });
			}

			// 行の左に色の名前を出す
			const float nameX{ screenCenter.x + (start.x - CELL_SIZE.x * 0.5f) * pixelPerMeter - 100.0f - LABEL_GAP };
			Gfx::DrawString(rows[row].name, { nameX, screenCenter.y - y * pixelPerMeter - 12.0f });
		}

		// 列の上に明るさの倍率を出す
		const float labelY{ screenCenter.y - (start.y + CELL_SIZE.y * 0.5f) * pixelPerMeter - LABEL_GAP };
		for (std::size_t column = 0; column < BRIGHTNESS.size(); column++)
		{
			const float x{ start.x + CELL_PITCH.x * column };
			const std::string label{ std::format("x{}", BRIGHTNESS[column]) };
			Gfx::DrawString(label.c_str(), { screenCenter.x + x * pixelPerMeter - 30.0f, labelY });
		}

		// 今どの掛け方を見ているか
		const BloomDesc& bloom{ Gfx::GetBloom() };
		const std::string modeText{ std::format("POST EFFECT : {}  [U] SWITCH  [H] HIDE\nEXPOSURE : {:+.0f}  [I] UP  [K] DOWN\nBLOOM : {}  [J] SWITCH  THRESHOLD : {:.0f}  [L] SWITCH", mode.name, Gfx::GetExposure(), bloom.enabled ? "ON" : "OFF", bloom.threshold) };
		Gfx::DrawString(modeText.c_str(), { screenCenter.x + (start.x - CELL_SIZE.x * 0.5f) * pixelPerMeter, labelY - LABEL_GAP * 3.5f });
	}
};
