#pragma once
#include "../Src/Facade/TSLib.h"
#include "VfxParticleTest.h"
#include "VfxPlayMeshTest.h"

// VFXエディタのテスト
// 層から選べるMaterialを名前で登録するだけ 演出はVFXのWindowで作って再生する
struct VfxEditorTest
{
	// VfxSlashTestPS.hlsl の cbuffer と同じ並び（SetMaterialParameter slot0）
	struct alignas(16) SlashLookParameter
	{
		float outerRadius{ 0.95f }; // 弧の外側の半径（板の端が1）
		float thickness{ 0.34f }; // 一番太い所の太さ（outerRadiusより小さくする）
		float sweepRatio{ 0.7f }; // 1周のうち斬る割合（0.5で半周）
		float swingTime{ 0.45f }; // 振り終わる時の進み具合（0より大きく1以下）
		float edgeWidth{ 0.14f }; // 外側の白い縁の太さ（弧の太さに対する割合）
		float softness{ 0.04f }; // 輪郭のぼかし幅（0より大きくする）
		float lineCount{ 14.0f }; // 弧に沿った細い線の数
		float lookPadding{ 0.0f };
	};
	static_assert(sizeof(SlashLookParameter) == 32, "SlashLookParameter must match the HLSL cbuffer (32 bytes)");

	ShaderHandle pixelShader{};
	ShaderHandle slashPixelShader{};
	MaterialHandle quadMaterial{};
	MaterialHandle trailMaterial{};
	MaterialHandle slashMaterial{};

	// 粒子のMaterialとPipelineはVfxParticleTestの物を使うので そのSetupの後に呼ぶ
	bool Setup(const VfxParticleTest& _particleTest)
	{
		pixelShader = Gfx::LoadShader(L"VfxPlayMeshTestPS.hlsl", ShaderUsage::VFX, ShaderStage::Pixel);
		slashPixelShader = Gfx::LoadShader(L"VfxSlashTestPS.hlsl", ShaderUsage::VFX, ShaderStage::Pixel);
		if (!pixelShader.IsValid() || !slashPixelShader.IsValid()) return false;

		VfxPlayMeshTest::LookParameter quadLook{}; // 白にしておき 色は層で決める
		quadMaterial = MakeMaterial(pixelShader, MaterialBlendMode::Additive, quadLook);

		VfxPlayMeshTest::LookParameter trailLook{};
		trailLook.flowSpeed = 2.0f;
		trailLook.dissolve = 0.0f; // 帯は頂点色のαで消えるので溶かさない
		trailMaterial = MakeMaterial(pixelShader, MaterialBlendMode::Additive, trailLook);
		slashMaterial = MakeMaterial(slashPixelShader, MaterialBlendMode::Blend, SlashLookParameter{}); // 内側の暗い色を出すので足し算にしない
		if (!quadMaterial.IsValid() || !trailMaterial.IsValid() || !slashMaterial.IsValid()) return false;

		if (!VFX::RegisterMaterial("TestQuad", quadMaterial)) return false;
		if (!VFX::RegisterMaterial("TestTrail", trailMaterial)) return false;
		if (!VFX::RegisterMaterial("TestSlash", slashMaterial)) return false;
		if (!VFX::RegisterMaterial("TestSpark", _particleTest.kinds[0].desc.material, _particleTest.updatePipeline, _particleTest.resetCounterPipeline)) return false;

		VFX::LoadAll(); // 保存した演出を読み込む
		return true;
	}

	// 粒子のMaterialを借りているので VfxParticleTestのShutdownより先に呼ぶ
	void Shutdown()
	{
		VFX::UnloadAll();
		Gfx::Unload(slashMaterial);
		Gfx::Unload(trailMaterial);
		Gfx::Unload(quadMaterial);
		Gfx::Unload(slashPixelShader);
		Gfx::Unload(pixelShader);
	}

private:
	template <typename Look>
	MaterialHandle MakeMaterial(ShaderHandle _pixelShader, MaterialBlendMode _blendMode, const Look& _look) const
	{
		MaterialRenderDesc renderDesc{};
		renderDesc.blendMode = _blendMode;
		renderDesc.doubleSided = true;
		const MaterialHandle material{ Gfx::CreateMaterial(_pixelShader, renderDesc) };
		if (!material.IsValid()) return MaterialHandle{};
		if (!Gfx::SetMaterialParameter(material, 0, _look)) return MaterialHandle{};
		return material;
	}
};
