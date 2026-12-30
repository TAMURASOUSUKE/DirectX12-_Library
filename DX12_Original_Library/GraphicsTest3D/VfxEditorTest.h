#pragma once
#include "../Src/Facade/TSLib.h"
#include "VfxParticleTest.h"
#include "VfxPlayMeshTest.h"

// VFXエディタのテスト
// 層から選べるMaterialを名前で登録するだけ 演出はVFXのWindowで作って再生する
struct VfxEditorTest
{
	ShaderHandle pixelShader{};
	MaterialHandle quadMaterial{};
	MaterialHandle trailMaterial{};

	// 粒子のMaterialとPipelineはVfxParticleTestの物を使うので そのSetupの後に呼ぶ
	bool Setup(const VfxParticleTest& _particleTest)
	{
		pixelShader = Gfx::LoadShader(L"VfxPlayMeshTestPS.hlsl", ShaderUsage::VFX, ShaderStage::Pixel);
		if (!pixelShader.IsValid()) return false;

		VfxPlayMeshTest::LookParameter quadLook{}; // 白にしておき 色は層で決める
		quadMaterial = MakeMaterial(MaterialBlendMode::Additive, quadLook);

		VfxPlayMeshTest::LookParameter trailLook{};
		trailLook.flowSpeed = 2.0f;
		trailLook.dissolve = 0.0f; // 帯は頂点色のαで消えるので溶かさない
		trailMaterial = MakeMaterial(MaterialBlendMode::Additive, trailLook);
		if (!quadMaterial.IsValid() || !trailMaterial.IsValid()) return false;

		if (!VFX::RegisterMaterial("TestQuad", quadMaterial)) return false;
		if (!VFX::RegisterMaterial("TestTrail", trailMaterial)) return false;
		if (!VFX::RegisterMaterial("TestSpark", _particleTest.kinds[0].desc.material, _particleTest.updatePipeline, _particleTest.resetCounterPipeline)) return false;

		VFX::LoadAll(); // 保存した演出を読み込む
		return true;
	}

	// 粒子のMaterialを借りているので VfxParticleTestのShutdownより先に呼ぶ
	void Shutdown()
	{
		VFX::UnloadAll();
		Gfx::Unload(trailMaterial);
		Gfx::Unload(quadMaterial);
		Gfx::Unload(pixelShader);
	}

private:
	MaterialHandle MakeMaterial(MaterialBlendMode _blendMode, const VfxPlayMeshTest::LookParameter& _look) const
	{
		MaterialRenderDesc renderDesc{};
		renderDesc.blendMode = _blendMode;
		renderDesc.doubleSided = true;
		const MaterialHandle material{ Gfx::CreateMaterial(pixelShader, renderDesc) };
		if (!material.IsValid()) return MaterialHandle{};
		if (!Gfx::SetMaterialParameter(material, 0, _look)) return MaterialHandle{};
		return material;
	}
};
