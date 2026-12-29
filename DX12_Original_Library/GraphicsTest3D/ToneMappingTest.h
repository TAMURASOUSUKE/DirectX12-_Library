#pragma once
#include <array>
#include <cmath>
#include <format>
#include <string>
#include "../Src/Facade/TSLib.h"

// Tone Mappingのテスト 色ごとに明るさを変えた板をカメラの正面へ並べる
// Uで有り無しを切り替えて見比べる Hで板を隠す
struct ToneMappingTest
{
	static constexpr std::array<float, 6> BRIGHTNESS{ 0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f }; // 左から右へ掛ける明るさ

	// 1行分の色と名前
	struct ColorRow
	{
		Vector3 color;
		const char* name;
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
	MaterialHandle copyMaterial{}; // Tone Mapping無しで見る時のMaterial
	bool isVisible{ true }; // 板を表示するか
	bool isToneMapping{ true }; // Tone Mappingを通すか

	bool Setup()
	{
		colorShader = Gfx::LoadShader(L"VfxMeshTestPS.hlsl", ShaderUsage::VFX, ShaderStage::Pixel);
		copyShader = Gfx::LoadShader(L"../Src/Shaders/PostEffectPS.hlsl", ShaderUsage::PostEffect, ShaderStage::Pixel);
		if (!colorShader.IsValid() || !copyShader.IsValid()) return false;

		MaterialRenderDesc colorDesc{};
		colorDesc.blendMode = MaterialBlendMode::Blend;
		colorDesc.doubleSided = true;
		colorMaterial = Gfx::CreateMaterial(colorShader, colorDesc);
		copyMaterial = Gfx::CreateMaterial(copyShader);
		return colorMaterial.IsValid() && copyMaterial.IsValid();
	}

	void Shutdown()
	{
		Gfx::SetPostEffect(MaterialHandle{}); // 使っているMaterialを外してから解放する
		Gfx::Unload(copyMaterial);
		Gfx::Unload(colorMaterial);
		Gfx::Unload(copyShader);
		Gfx::Unload(colorShader);
	}

	void Update()
	{
		if (Input::IsKeyPushed(KeyCode::Button::H)) isVisible = !isVisible;
		if (Input::IsKeyPushed(KeyCode::Button::U))
		{
			isToneMapping = !isToneMapping;
			// 利用者のPostEffectを設定するとTone Mappingの代わりに使われるので そのまま写すと無しの絵になる
			Gfx::SetPostEffect(isToneMapping ? MaterialHandle{} : copyMaterial);
		}
	}

	void Draw(const Camera& _camera) const
	{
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

		// 今どちらを見ているか
		const char* mode{ isToneMapping ? "TONE MAPPING : ON   [U] SWITCH  [H] HIDE" : "TONE MAPPING : OFF  [U] SWITCH  [H] HIDE" };
		Gfx::DrawString(mode, { screenCenter.x + (start.x - CELL_SIZE.x * 0.5f) * pixelPerMeter, labelY - LABEL_GAP * 1.5f });
	}
};
