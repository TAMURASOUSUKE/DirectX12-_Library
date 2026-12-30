#include <algorithm>
#include <cmath>
#include "../External/Common/d3dx12.h"
#include "../Debug/DebugLogs.h"
#include "BloomSystem.h"
#include "GPUMarker.h"
#include "GraphicsGPUTimingSystem.h"
#include "GraphicsMetrics.h"
#include "GraphicsResourceManager.h"
#include "RingConstantBuffer.h"
#include "ShaderSystem.h"

namespace
{
	constexpr UINT SOURCE_ROOT_PARAM{ 0 }; // 読む画像
	constexpr UINT PARAMETER_ROOT_PARAM{ 1 }; // BloomParameter

	// BloomContract.hlsliのBloomParameterと同じ並び
	struct BloomParameter
	{
		float texelSize[2]{}; // 読む画像の1画素分のuvの幅
		float threshold{ 0.0f }; // にじませ始める明るさ
		float softness{ 0.0f }; // しきい値の境目をなめらかにする割合
		float strength{ 0.0f }; // 加算する時の強さ
		float padding[3]{};
	};
	static_assert(sizeof(BloomParameter) == 32, "BloomParameterのサイズがHLSLと一致しません");

	// 全ての段を足した時の合計の強さを求める 広がりを変えても全体の明るさが変わらないようにこの値で割る
	float CalculateTotalWeight(float _spread)
	{
		float total{ 0.0f };
		float weight{ 1.0f };
		for (std::size_t i = 0; i < BLOOM_LEVEL_COUNT; i++)
		{
			total += weight;
			weight *= _spread; // 小さい画像ほど広がりを掛けた回数が増える
		}
		return total;
	}

	// 画像の状態を変える
	void Transition(ID3D12GraphicsCommandList* _cmd, const RenderTargetData& _image, D3D12_RESOURCE_STATES _before, D3D12_RESOURCE_STATES _after)
	{
		const D3D12_RESOURCE_BARRIER barrier{ CD3DX12_RESOURCE_BARRIER::Transition(_image.resource.Get(), _before, _after) };
		_cmd->ResourceBarrier(1, &barrier);
	}
}

bool BloomSystem::Setup(const ShaderSystem* _shaderSystem, RingConstantBuffer* _parameterRingCBV, GraphicsGPUTimingSystem* _gpuTimingSystem)
{
	if (!_shaderSystem || !_parameterRingCBV || !_gpuTimingSystem)
	{
		DEBUG_LOG_ERROR("BloomSystemに渡された依存先が不正です\n");
		return false;
	}

	Shutdown();
	shaderSystem = _shaderSystem;
	parameterRingCBV = _parameterRingCBV;
	gpuTimingSystem = _gpuTimingSystem;

	prefilterPipeline = shaderSystem->GetPipeline(PipelineID::BloomPrefilter);
	downsamplePipeline = shaderSystem->GetPipeline(PipelineID::BloomDownsample);
	upsamplePipeline = shaderSystem->GetPipeline(PipelineID::BloomUpsample);
	if (!prefilterPipeline || !downsamplePipeline || !upsamplePipeline)
	{
		DEBUG_LOG_ERROR("Bloom用PSOの取得に失敗しました\n");
		Shutdown();
		return false;
	}
	return true;
}

void BloomSystem::Shutdown()
{
	UnloadImages();
	desc = BloomDesc{};
	sceneWidth = 0;
	sceneHeight = 0;
	upsamplePipeline = nullptr;
	downsamplePipeline = nullptr;
	prefilterPipeline = nullptr;
	gpuTimingSystem = nullptr;
	parameterRingCBV = nullptr;
	shaderSystem = nullptr;
}

void BloomSystem::SetDesc(const BloomDesc& _desc)
{
	if (!std::isfinite(_desc.threshold) || !std::isfinite(_desc.softness) || !std::isfinite(_desc.strength) || !std::isfinite(_desc.spread))
	{
		DEBUG_LOG_ERROR("Bloomに不正な値が渡されました\n");
		return;
	}
	desc = _desc;
	desc.threshold = (std::max)(desc.threshold, 0.0f);
	desc.softness = std::clamp(desc.softness, 0.0f, 1.0f);
	desc.strength = (std::max)(desc.strength, 0.0f);
	desc.spread = std::clamp(desc.spread, 0.0f, 1.0f);
}

void BloomSystem::Prepare(UINT _sceneWidth, UINT _sceneHeight)
{
	// 使わない間は画像を作らない
	if (!shaderSystem || !desc.enabled) return;
	// 失敗した時も同じ大きさのままなら毎フレーム作り直さない
	if (sceneWidth == _sceneWidth && sceneHeight == _sceneHeight) return;

	UnloadImages();
	sceneWidth = _sceneWidth;
	sceneHeight = _sceneHeight;

	UINT width{ _sceneWidth };
	UINT height{ _sceneHeight };
	for (RTHandle& image : images)
	{
		// 小さいウィンドウでも0にならないようにする
		width = (std::max)(width / 2, 1u);
		height = (std::max)(height / 2, 1u);
		image = GraphicsResourceManager::Instance().CreateRenderTarget(width, height, SCENE_COLOR_FORMAT);
		if (!image.IsValid())
		{
			DEBUG_LOG_ERROR("Bloom用の画像の作成に失敗しました\n");
			UnloadImages();
			return;
		}
	}
}

void BloomSystem::Render(ID3D12GraphicsCommandList* _cmd, const RenderTargetData& _scene) const
{
	if (!_cmd || !shaderSystem || !desc.enabled || desc.strength <= 0.0f) return;

	std::array<const RenderTargetData*, BLOOM_LEVEL_COUNT> levels{};
	for (std::size_t i = 0; i < levels.size(); i++)
	{
		levels[i] = GraphicsResourceManager::Instance().Lookup(images[i]);
		if (!levels[i]) return; // 作成に失敗した時にログを出しているのでここでは出さない
	}

	GPU_MARKER("Bloom");
	const bool isTimingStarted{ gpuTimingSystem->BeginPass(_cmd, GraphicsPass::Bloom) }; // 計測開始

	// シーンを半分に縮めながら明るい分だけを取り出す
	Draw(_cmd, prefilterPipeline, _scene, *levels[0], 1.0f);

	// 半分ずつ縮めていく
	for (std::size_t i = 1; i < levels.size(); i++)
	{
		Draw(_cmd, downsamplePipeline, *levels[i - 1], *levels[i], 1.0f);
	}

	// 一番小さい画像から、広げながら1つ大きい画像へ足していく
	for (std::size_t i = levels.size() - 1; i > 0; i--)
	{
		Draw(_cmd, upsamplePipeline, *levels[i], *levels[i - 1], desc.spread);
	}

	// 全ての段の光が集まった0番をシーンへ足す
	Draw(_cmd, upsamplePipeline, *levels[0], _scene, desc.strength / CalculateTotalWeight(desc.spread));

	if (isTimingStarted) gpuTimingSystem->EndPass(_cmd, GraphicsPass::Bloom); // 計測終了
}

void BloomSystem::UnloadImages()
{
	for (RTHandle& image : images)
	{
		if (image.IsValid()) GraphicsResourceManager::Instance().Unload(image);
		image = RTHandle{};
	}
}

void BloomSystem::Draw(ID3D12GraphicsCommandList* _cmd, ID3D12PipelineState* _pipeline, const RenderTargetData& _source, const RenderTargetData& _output, float _strength) const
{
	const BloomParameter parameter
	{
		.texelSize = { 1.0f / static_cast<float>(_source.width), 1.0f / static_cast<float>(_source.height) },
		.threshold = desc.threshold,
		.softness = desc.softness,
		.strength = _strength,
	};
	const D3D12_GPU_VIRTUAL_ADDRESS parameterAddress{ parameterRingCBV->Update(&parameter, static_cast<UINT>(sizeof(parameter))) };
	if (parameterAddress == 0)
	{
		DEBUG_LOG_ERROR("BloomのパラメータのGPU転送に失敗しました\n");
		return;
	}

	// 描き先ごとに大きさが違うので毎回合わせる
	const D3D12_VIEWPORT viewport{ 0.0f, 0.0f, static_cast<float>(_output.width), static_cast<float>(_output.height), 0.0f, 1.0f };
	const D3D12_RECT scissorRect{ 0, 0, static_cast<LONG>(_output.width), static_cast<LONG>(_output.height) };
	_cmd->RSSetViewports(1, &viewport);
	_cmd->RSSetScissorRects(1, &scissorRect);

	Transition(_cmd, _source, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	_cmd->OMSetRenderTargets(1, &_output.rtvHandle.cpu, FALSE, nullptr);
	_cmd->SetPipelineState(_pipeline);
	_cmd->SetGraphicsRootDescriptorTable(SOURCE_ROOT_PARAM, _source.srvHandle.gpu);
	_cmd->SetGraphicsRootConstantBufferView(PARAMETER_ROOT_PARAM, parameterAddress);
	GraphicsMetrics::RecordDrawCall(GraphicsPass::Bloom);
	_cmd->DrawInstanced(3, 1, 0, 0); // SV_VertexIDの0, 1, 2から画面を覆う三角形を作る
	Transition(_cmd, _source, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
}
