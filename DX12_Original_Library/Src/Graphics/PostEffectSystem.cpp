#include <algorithm>
#include <cmath>
#include <cstring>
#include "../External/Common/d3dx12.h"
#include "../Debug/DebugLogs.h"
#include "DescriptorManager.h"
#include "GPUMarker.h"
#include "GraphicsInternalConstant.h"
#include "GraphicsMetrics.h"
#include "GraphicsResourceManager.h"
#include "GraphicsSystem.h"
#include "RingConstantBuffer.h"
#include "ShaderSystem.h"
#include "PostEffectSystem.h"

namespace
{
	constexpr UINT SOURCE_ROOT_PARAM{ 0 }; // 読む画像
	constexpr UINT MATERIAL_ROOT_PARAM_BASE{ 1 }; // MaterialのパラメータはRootParam[1]から始まる
	constexpr UINT MATERIAL_TEXTURE_ROOT_PARAM_BASE{ 5 }; // MaterialのテクスチャはRootParam[5]から始まる
	constexpr float MAX_EXPOSURE{ 16.0f }; // 露出の段の上限 下限は符号を逆にした値
	constexpr float MIN_GRADING_VALUE{ 0.01f }; // 0で割る計算を避けるための下限

	// ToneMappingPS.hlslのToneMappingParameterと同じ並び
	struct ToneMappingParameter
	{
		float exposureScale{ 1.0f }; // 色へ掛ける露出の倍率
		float gradingEnabled{ 0.0f }; // 色調補正を掛けるなら1
		float contrast{ 1.0f }; // 明暗の差
		float saturation{ 1.0f }; // 色の鮮やかさ
		float shadowColor[3]{ 1.0f, 1.0f, 1.0f }; // 影を寄せる色
		float balance{ 0.18f }; // 2つの色が半分ずつ混ざる明るさ
		float highlightColor[3]{ 1.0f, 1.0f, 1.0f }; // 明るい所を寄せる色
		float padding{ 0.0f };
	};
	static_assert(sizeof(ToneMappingParameter) == 48, "ToneMappingParameterのサイズがHLSLと一致しません");

	// 露出の段を色へ掛ける倍率に変える
	float CalculateExposureScale(float _exposure)
	{
		float value{ std::exp2(_exposure) }; // 段を2のn乗にして倍率変換して返す
		return value;
	}
}

bool PostEffectSystem::Setup(const ShaderSystem* _shaderSystem, const GraphicsSystem* _graphicsSystem, RingConstantBuffer* _parameterRingCBV, ID3D12Resource* _zeroParameterBuffer, GraphicsGPUTimingSystem* _gpuTimingSystem)
{
	if (!_shaderSystem || !_graphicsSystem || !_parameterRingCBV || !_zeroParameterBuffer)
	{
		DEBUG_LOG_ERROR("PostEffectSystemに渡された依存先が不正です\n");
		return false;
	}

	Shutdown();
	shaderSystem = _shaderSystem;
	graphicsSystem = _graphicsSystem;
	parameterRingCBV = _parameterRingCBV;
	zeroParameterBuffer = _zeroParameterBuffer;

	toneMappingPass.sceneColorPipeline = shaderSystem->GetPipeline(PipelineID::ToneMappingSceneColor);
	toneMappingPass.finalOutputPipeline = shaderSystem->GetPipeline(PipelineID::ToneMapping);
	if (!toneMappingPass.sceneColorPipeline || !toneMappingPass.finalOutputPipeline)
	{
		DEBUG_LOG_ERROR("ToneMapping用PSOの取得に失敗しました\n");
		Shutdown();
		return false;
	}

	if (!bloomSystem.Setup(shaderSystem, parameterRingCBV, _gpuTimingSystem))
	{
		DEBUG_LOG_ERROR("BloomSystemの初期化に失敗しました\n");
		Shutdown();
		return false;
	}

	// フレーム中に確保が起きないように先に上限まで取っておく
	beforeToneMapping.reserve(MAX_POST_EFFECT_COUNT);
	afterToneMapping.reserve(MAX_POST_EFFECT_COUNT);
	passes.reserve(MAX_POST_EFFECT_COUNT + 1); // 内蔵のToneMappingの分を足す
	return true;
}

void PostEffectSystem::Shutdown()
{
	Reset();
	bloomSystem.Shutdown();
	toneMappingPass = PostEffectPass{};
	zeroParameterBuffer = nullptr;
	parameterRingCBV = nullptr;
	graphicsSystem = nullptr;
	shaderSystem = nullptr;
}

void PostEffectSystem::Reset()
{
	beforeToneMapping.clear();
	afterToneMapping.clear();
	passes.clear();
}

bool PostEffectSystem::Register(MaterialHandle _material, PostEffectTiming _timing)
{
	const MaterialData* material{ GraphicsResourceManager::Instance().Lookup(_material) };
	if (!material)
	{
		DEBUG_LOG_ERROR("PostEffectに無効なMaterialHandleが渡されました\n");
		return false;
	}
	if (material->usage != ShaderUsage::PostEffect)
	{
		DEBUG_LOG_ERROR("PostEffect以外のMaterialが渡されました\n");
		return false;
	}
	if (!material->pipelineState || !material->finalOutputPipelineState)
	{
		DEBUG_LOG_ERROR("PostEffect用MaterialにPSOがありません\n");
		return false;
	}
	if (beforeToneMapping.size() + afterToneMapping.size() >= MAX_POST_EFFECT_COUNT)
	{
		DEBUG_LOG_ERROR("1フレームに登録できるPostEffectの上限に達しました\n");
		return false;
	}

	// 登録した後に値を変えても影響しないように、この時点の中身をコピーする
	std::vector<PostEffectPass>& target{ _timing == PostEffectTiming::BeforeToneMapping ? beforeToneMapping : afterToneMapping };
	target.push_back({ material->pipelineState.Get(), material->finalOutputPipelineState.Get(), material->parameters, material->resourceSlots });
	return true;
}

void PostEffectSystem::SetExposure(float _exposure)
{
	if (!std::isfinite(_exposure))
	{
		DEBUG_LOG_ERROR("露出に不正な値が渡されました\n");
		return;
	}
	param.exposure = std::clamp(_exposure, -MAX_EXPOSURE, MAX_EXPOSURE);
}

void PostEffectSystem::SetBloom(const BloomDesc& _desc)
{
	param.bloomEnabled = _desc.enabled;
	param.bloomThreshold = _desc.threshold;
	param.bloomSoftness = _desc.softness;
	param.bloomStrength = _desc.strength;
	param.bloomSpread = _desc.spread;
}

BloomDesc PostEffectSystem::GetBloom() const
{
	return { param.bloomEnabled, param.bloomThreshold, param.bloomSoftness, param.bloomStrength, param.bloomSpread };
}

void PostEffectSystem::SetColorGrading(const ColorGradingDesc& _desc)
{
	for (float value : { _desc.shadowColor.x, _desc.shadowColor.y, _desc.shadowColor.z, _desc.highlightColor.x, _desc.highlightColor.y, _desc.highlightColor.z, _desc.balance, _desc.contrast, _desc.saturation })
	{
		if (std::isfinite(value)) continue;
		DEBUG_LOG_ERROR("色調補正に不正な値が渡されました\n");
		return;
	}
	param.gradingEnabled = _desc.enabled;
	param.shadowColor = _desc.shadowColor;
	param.highlightColor = _desc.highlightColor;
	param.gradingBalance = _desc.balance;
	param.gradingContrast = _desc.contrast;
	param.gradingSaturation = _desc.saturation;
}

ColorGradingDesc PostEffectSystem::GetColorGrading() const
{
	return { param.gradingEnabled, param.shadowColor, param.highlightColor, param.gradingBalance, param.gradingContrast, param.gradingSaturation };
}

void PostEffectSystem::ApplyParam()
{
	bloomSystem.SetDesc(GetBloom());

	// 画素ごとに計算しないように、倍率は1フレームに1回だけ求めて渡す
	const ToneMappingParameter parameter
	{
		.exposureScale = CalculateExposureScale(param.exposure),
		.gradingEnabled = param.gradingEnabled ? 1.0f : 0.0f,
		.contrast = (std::max)(param.gradingContrast, MIN_GRADING_VALUE),
		.saturation = (std::max)(param.gradingSaturation, 0.0f),
		.shadowColor = { param.shadowColor.x, param.shadowColor.y, param.shadowColor.z },
		.balance = (std::max)(param.gradingBalance, MIN_GRADING_VALUE),
		.highlightColor = { param.highlightColor.x, param.highlightColor.y, param.highlightColor.z },
	};
	MaterialParameterBlock& block{ toneMappingPass.parameters[0] };
	std::memcpy(block.parameterData.data(), &parameter, sizeof(parameter));
	block.parameterSize = sizeof(parameter);
	block.hasParameter = true;
}

bool PostEffectSystem::Render(ID3D12GraphicsCommandList* _cmd, D3D12_CPU_DESCRIPTOR_HANDLE _finalOutput)
{
	if (!shaderSystem || !_cmd || _finalOutput.ptr == 0)
	{
		DEBUG_LOG_ERROR("PostEffectSystemが描画できる状態ではありません\n");
		return false;
	}

	ApplyParam(); // Windowで直接変わる事もあるので毎フレーム今の値を使う

	// 画像を作ると台帳の中身が動く事があるので、下で取り出す前に済ませる
	const Vector2Int screenSize{ graphicsSystem->GetScreenSize() };
	bloomSystem.Prepare(static_cast<UINT>(screenSize.x), static_cast<UINT>(screenSize.y));

	// 0番はシーンを描いた画像 1番は書き先として交互に使う画像
	std::array<const RenderTargetData*, SCENE_COLOR_TARGET_COUNT> images{};
	for (std::size_t i = 0; i < images.size(); i++)
	{
		images[i] = GraphicsResourceManager::Instance().Lookup(graphicsSystem->GetSceneColorTargets()[i]);
		if (!images[i])
		{
			DEBUG_LOG_ERROR("PostEffectで使う画像を取得できません Index : {}\n", i);
			return false;
		}
	}

	GPU_MARKER("PostEffect");
	CollectPasses();

	// 全ての効果で同じものは先に1回だけ設定する
	DescriptorManager::Instance().SetDiscriptor(_cmd);
	_cmd->SetGraphicsRootSignature(shaderSystem->GetRootSignature(RootSigID::PostEffect));
	_cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	RunPasses(_cmd, images, _finalOutput);
	return true;
}

void PostEffectSystem::CollectPasses()
{
	passes.clear();
	for (const PostEffectPass& pass : beforeToneMapping) passes.push_back(&pass);
	passes.push_back(&toneMappingPass);
	for (const PostEffectPass& pass : afterToneMapping) passes.push_back(&pass);
}

void PostEffectSystem::RunPasses(ID3D12GraphicsCommandList* _cmd, const std::array<const RenderTargetData*, SCENE_COLOR_TARGET_COUNT>& _images, D3D12_CPU_DESCRIPTOR_HANDLE _finalOutput) const
{
	if (!_cmd)
	{
		DEBUG_LOG_ERROR("不正なCommandListが渡されました\n");
		return;
	}

	std::size_t readIndex{ 0 }; // 読む画像の番号 シーンは0番に描かれている
	for (std::size_t i = 0; i < passes.size(); i++)
	{
		const std::size_t writeIndex{ 1 - readIndex }; // 書く画像の番号 0なら1 1なら0
		const bool isLast{ i + 1 == passes.size() }; // 最後の効果か

		// 最後だけ画面へ書き それ以外はもう1枚の画像へ書く
		const D3D12_CPU_DESCRIPTOR_HANDLE output{ isLast ? _finalOutput : _images[writeIndex]->rtvHandle.cpu };

		// 光の足し算は1を超える明るさが残っている内に行う
		if (passes[i] == &toneMappingPass) bloomSystem.Render(_cmd, *_images[readIndex]);

		BeginRead(_cmd, *_images[readIndex]); // 書く状態から読む状態へ
		DrawPass(_cmd, *passes[i], *_images[readIndex], output, isLast); // 読みながら書き先へ描く
		EndRead(_cmd, *_images[readIndex]); // 次の書き先になるので書く状態へ戻す

		readIndex = writeIndex; // 今書いた画像を次の効果が読む
	}
}

void PostEffectSystem::DrawPass(ID3D12GraphicsCommandList* _cmd, const PostEffectPass& _pass, const RenderTargetData& _source, D3D12_CPU_DESCRIPTOR_HANDLE _output, bool _isFinalOutput) const
{
	// 画面全体を書き換えるだけなので深度は使わない
	_cmd->OMSetRenderTargets(1, &_output, FALSE, nullptr);
	// PSOは描き先の形式と一致させる
	_cmd->SetPipelineState(_isFinalOutput ? _pass.finalOutputPipeline : _pass.sceneColorPipeline);
	_cmd->SetGraphicsRootDescriptorTable(SOURCE_ROOT_PARAM, _source.srvHandle.gpu);

	for (std::size_t i = 0; i < MATERIAL_PARAMETER_SLOT_COUNT; i++)
	{
		// 未設定のスロットはゼロ埋めCBにする
		D3D12_GPU_VIRTUAL_ADDRESS parameterAddress{ zeroParameterBuffer->GetGPUVirtualAddress() };
		const MaterialParameterBlock& parameter{ _pass.parameters[i] };
		if (parameter.hasParameter)
		{
			const D3D12_GPU_VIRTUAL_ADDRESS updateAddress{ parameterRingCBV->Update(parameter.parameterData.data(), static_cast<UINT>(parameter.parameterData.size())) };
			if (updateAddress != 0) parameterAddress = updateAddress;
			else DEBUG_LOG_ERROR("PostEffectのパラメータのGPU転送に失敗しました Slot : {}\n", i);
		}
		_cmd->SetGraphicsRootConstantBufferView(MATERIAL_ROOT_PARAM_BASE + static_cast<UINT>(i), parameterAddress);
	}

	for (std::size_t i = 0; i < MATERIAL_RESOURCE_PARAMETER_SLOT_COUNT; i++)
	{
		const D3D12_GPU_DESCRIPTOR_HANDLE texture{ GraphicsResourceManager::Instance().ResolveMaterialResourceSRV(_pass.resources[i]) };
		_cmd->SetGraphicsRootDescriptorTable(MATERIAL_TEXTURE_ROOT_PARAM_BASE + static_cast<UINT>(i), texture);
	}

	GraphicsMetrics::RecordDrawCall(GraphicsPass::PostEffect);
	_cmd->DrawInstanced(3, 1, 0, 0); // 頂点バッファを使わずにSV_VertexIDの0, 1, 2から画面を覆う三角形を作る
}

void PostEffectSystem::BeginRead(ID3D12GraphicsCommandList* _cmd, const RenderTargetData& _image)
{
	const D3D12_RESOURCE_BARRIER barrier{ CD3DX12_RESOURCE_BARRIER::Transition(_image.resource.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE) };
	_cmd->ResourceBarrier(1, &barrier);
}

void PostEffectSystem::EndRead(ID3D12GraphicsCommandList* _cmd, const RenderTargetData& _image)
{
	const D3D12_RESOURCE_BARRIER barrier{ CD3DX12_RESOURCE_BARRIER::Transition(_image.resource.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET) };
	_cmd->ResourceBarrier(1, &barrier);
}
