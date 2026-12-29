#include <algorithm>
#include <string>
#include <vector>
#include "../../External/Common/d3dx12.h"
#include "../../Debug/DebugLogs.h"
#include "../../DebugUI/DebugUIInternalConstant.h"
#include "../../DebugUI/DebugUISystem.h"
#include "../CameraSystem.h"
#include "../DescriptorManager.h"
#include "../GraphicsDevice.h"
#include "../GraphicsMetrics.h"
#include "../GraphicsSystem.h"
#include "../ShaderSystem.h"
#include "../ShadowSystem.h"
#include "DebugTexturePreview.h"
#include "RenderDebugSystem.h"

// DebugとProfileだけで動かす Releaseでは何もしない
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)

namespace
{
	// 毎フレームstringを作らないように先に作っておく
	const std::string WINDOW_NAME{ "Render Debug" };
	const std::string RENDER_PATH_NAME{ "照らし方" };
	const std::string VIEW_NAME{ "画像" };
	const std::string FULL_SCREEN_NAME{ "全画面" };
	const std::string DEPTH_DISTANCE_NAME{ "白で出す距離" };
	const std::string NO_GBUFFER_TEXT{ "GBufferは描いていない" };
	const std::vector<std::string> RENDER_PATH_ITEMS{ "Forward", "Deferred" }; // RenderPathと同じ順番
	const std::vector<std::string> VIEW_ITEMS{ "BaseColor", "Metallic", "Normal", "Roughness", "ShadingModelID", "Depth", "ShadowMap", "表示しない" }; // RenderDebugViewと同じ順番

	constexpr Vector2Int WINDOW_FIRST_SIZE{ 480, 420 }; // 初めて出す時のWindowの大きさ
	constexpr float MIN_DEPTH_DISPLAY_DISTANCE{ 1.0f }; // 深度を白で表示する距離の下限
	constexpr float MAX_DEPTH_DISPLAY_DISTANCE{ 1000.0f }; // 深度を白で表示する距離の上限

	// RenderDebugPS.hlslのRenderDebugCBと同じ並び
	struct RenderDebugCB
	{
		std::uint32_t viewMode{ 0 }; // 見る値の番号
		float nearClip{ 0.0f }; // カメラに映る一番近い距離
		float farClip{ 0.0f }; // カメラに映る一番遠い距離
		float depthDisplayDistance{ 0.0f }; // 深度を白で表示する距離
	};
	static_assert(sizeof(RenderDebugCB) == 16, "RenderDebugCBのサイズがHLSLと一致しません");
}

bool RenderDebugSystem::Setup(const ShaderSystem* _shaderSystem, GraphicsSystem* _graphicsSystem, const ShadowSystem* _shadowSystem, const CameraSystem* _cameraSystem)
{
	if (!_shaderSystem || !_graphicsSystem || !_shadowSystem || !_cameraSystem)
	{
		DEBUG_LOG_ERROR("RenderDebugSystemに渡された依存先が不正です\n");
		return false;
	}

	Shutdown();
	shaderSystem = _shaderSystem;
	graphicsSystem = _graphicsSystem;
	shadowSystem = _shadowSystem;
	cameraSystem = _cameraSystem;

	DescriptorManager& descriptorManager{ DescriptorManager::Instance() };
	rtv = descriptorManager.Allocate(HeapKind::RTV);
	uiSRV = descriptorManager.Allocate(HeapKind::CBV_SRV_UAV);
	fullScreenSRV = descriptorManager.Allocate(HeapKind::CBV_SRV_UAV);
	if (!rtv.IsValid() || !uiSRV.IsValid() || !fullScreenSRV.IsValid())
	{
		DEBUG_LOG_ERROR("RenderDebugSystem用のRTVかSRVの確保に失敗しました\n");
		Shutdown();
		return false;
	}
	if (!ringCBV.Setup(static_cast<UINT>(sizeof(RenderDebugCB)), 1)) // 1フレームに1回だけ更新する
	{
		Shutdown();
		return false; // ログは関数内で出す
	}
	return true;
}

void RenderDebugSystem::Shutdown()
{
	texture.Reset();
	ringCBV.Shutdown();
	DescriptorManager& descriptorManager{ DescriptorManager::Instance() };
	if (rtv.IsValid()) descriptorManager.Free(HeapKind::RTV, rtv);
	if (uiSRV.IsValid()) descriptorManager.Free(HeapKind::CBV_SRV_UAV, uiSRV);
	if (fullScreenSRV.IsValid()) descriptorManager.Free(HeapKind::CBV_SRV_UAV, fullScreenSRV);

	rtv = {};
	uiSRV = {};
	fullScreenSRV = {};
	textureSize = Vector2Int::Zero;
	view = RenderDebugView::None;
	isFullScreen = false;
	isImageShown = false;
	shaderSystem = nullptr;
	graphicsSystem = nullptr;
	shadowSystem = nullptr;
	cameraSystem = nullptr;
}

bool RenderDebugSystem::Draw(DebugUISystem& _debugUI, const Vector2Int& _screenSize, RenderPath& _renderPath)
{
	isImageShown = false;
	if (!graphicsSystem) return false; // 初期化されていない

	// 開発用の画面を隠していても全画面では出すので、Windowの中ではなくここで大きさを合わせる
	const bool isReady{ view != RenderDebugView::None && Resize(_screenSize) };

	bool isPathChanged{ false };
	_debugUI.Window(WINDOW_NAME, [&]()
		{
			int pathIndex{ static_cast<int>(_renderPath) };
			if (_debugUI.Select(RENDER_PATH_NAME, pathIndex, RENDER_PATH_ITEMS))
			{
				_renderPath = static_cast<RenderPath>(pathIndex);
				isPathChanged = true;
			}

			int viewIndex{ static_cast<int>(view) };
			if (_debugUI.Select(VIEW_NAME, viewIndex, VIEW_ITEMS)) view = static_cast<RenderDebugView>(viewIndex);
			_debugUI.Edit(FULL_SCREEN_NAME, isFullScreen);
			if (view == RenderDebugView::Depth) _debugUI.Slider(DEPTH_DISTANCE_NAME, depthDisplayDistance, MIN_DEPTH_DISPLAY_DISTANCE, MAX_DEPTH_DISPLAY_DISTANCE);

			if (view == RenderDebugView::None) return;
			if (IsGBufferView() && _renderPath != RenderPath::Deferred)
			{
				_debugUI.Text(NO_GBUFFER_TEXT);
				return;
			}
			// 選び直したフレームはまだテクスチャが無いことがあるので次のフレームから出す
			if (isReady && !isFullScreen) isImageShown = _debugUI.Image(uiSRV.gpu, textureSize);
		}, WINDOW_FIRST_SIZE);
	return isPathChanged;
}

bool RenderDebugSystem::IsRenderNeeded(RenderPath _renderPath) const
{
	if (view == RenderDebugView::None || !texture) return false;
	if (!isFullScreen && !isImageShown) return false; // Windowが隠れていて誰も見ていない
	return !IsGBufferView() || _renderPath == RenderPath::Deferred; // ForwardではGBufferへ描かない
}

bool RenderDebugSystem::Render(ID3D12GraphicsCommandList* _cmd, D3D12_CPU_DESCRIPTOR_HANDLE _finalOutput)
{
	if (!_cmd || !texture || _finalOutput.ptr == 0)
	{
		DEBUG_LOG_ERROR("描画の途中の画像を出す準備ができていません\n");
		return false;
	}

	// 失敗してもImGuiが読めるように必ず読める状態へ戻す
	const CD3DX12_RESOURCE_BARRIER toRenderTarget{ CD3DX12_RESOURCE_BARRIER::Transition(texture.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET) };
	_cmd->ResourceBarrier(1, &toRenderTarget);
	const bool isDrawn{ DrawView(_cmd) };
	const CD3DX12_RESOURCE_BARRIER toShaderResource{ CD3DX12_RESOURCE_BARRIER::Transition(texture.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE) };
	_cmd->ResourceBarrier(1, &toShaderResource);
	if (!isDrawn) return false; // ログは関数内で出す
	if (!isFullScreen) return true;

	const Vector2Int screenSize{ graphicsSystem->GetScreenSize() };
	return DebugTexturePreview::Draw(_cmd, *shaderSystem, _finalOutput, fullScreenSRV.gpu, D3D12_RECT{ 0, 0, screenSize.x, screenSize.y });
}

bool RenderDebugSystem::Resize(const Vector2Int& _size)
{
	// 最小化中は大きさが0になるので今のテクスチャを残す
	if (_size.x <= 0 || _size.y <= 0) return texture != nullptr;
	if (texture && textureSize.x == _size.x && textureSize.y == _size.y) return true;

	// 前のフレームで使っているテクスチャを消さないようにGPUを待つ
	GraphicsDevice& graphicsDevice{ GraphicsDevice::Instance() };
	if (!graphicsDevice.WaitForGPU())
	{
		DEBUG_LOG_ERROR("RenderDebugSystemのテクスチャを作り直す前のGPU待機に失敗しました\n");
		return false;
	}
	texture.Reset();

	// GameViewと同じく書く時と読む時で形式を変えるためにTypelessで作る
	const CD3DX12_HEAP_PROPERTIES heapProperties(D3D12_HEAP_TYPE_DEFAULT);
	const CD3DX12_RESOURCE_DESC desc{ CD3DX12_RESOURCE_DESC::Tex2D(GAME_VIEW_RESOURCE_FORMAT,
		static_cast<UINT64>(_size.x), static_cast<UINT>(_size.y), 1, 1, 1, 0, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET) };
	const CD3DX12_CLEAR_VALUE clearValue(GAME_VIEW_RTV_FORMAT, GAME_VIEW_CLEAR_COLOR);
	ID3D12Device* device{ graphicsDevice.GetDevice() };
	const HRESULT result{ device->CreateCommittedResource(&heapProperties, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &clearValue, IID_PPV_ARGS(&texture)) };
	if (FAILED(result))
	{
		DEBUG_LOG_ERROR("RenderDebugSystemのテクスチャの作成に失敗しました Width : {} Height : {}\n", _size.x, _size.y);
		return false;
	}

	D3D12_RENDER_TARGET_VIEW_DESC rtvDesc{};
	rtvDesc.Format = GAME_VIEW_RTV_FORMAT;
	rtvDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
	device->CreateRenderTargetView(texture.Get(), &rtvDesc, rtv.cpu);

	// ImGuiは色変換をしないので書かれた値のまま読み、背景が透けないようにαは常に1
	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
	srvDesc.Format = GAME_VIEW_SRV_FORMAT;
	srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Shader4ComponentMapping = D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(0, 1, 2, D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1);
	srvDesc.Texture2D.MipLevels = 1;
	device->CreateShaderResourceView(texture.Get(), &srvDesc, uiSRV.cpu);

	// 最後の描き先のRTVがもう一度色変換をするので、読む時に元へ戻す形式にする
	srvDesc.Format = GAME_VIEW_RTV_FORMAT;
	device->CreateShaderResourceView(texture.Get(), &srvDesc, fullScreenSRV.cpu);

	textureSize = _size;
	return true;
}

D3D12_GPU_DESCRIPTOR_HANDLE RenderDebugSystem::PrepareSource(ID3D12GraphicsCommandList* _cmd) const
{
	switch (view)
	{
	case RenderDebugView::BaseColor:
	case RenderDebugView::Metallic:
	case RenderDebugView::Normal:
	case RenderDebugView::Roughness:
	case RenderDebugView::ShadingModelID:
	{
		GBuffer& gbuffer{ graphicsSystem->GetGBuffer() };
		if (!gbuffer.TransitionToRead(_cmd)) return {}; // ログは関数内で出す
		const bool isFirst{ view == RenderDebugView::BaseColor || view == RenderDebugView::Metallic }; // 1枚目は色とMetallic 2枚目は法線とRoughnessとID
		return gbuffer.GetSRVHandles()[isFirst ? 0 : 1];
	}
	case RenderDebugView::Depth:
	{
		SceneDepth& sceneDepth{ graphicsSystem->GetSceneDepth() };
		if (!sceneDepth.TransitionToRead(_cmd)) return {}; // ログは関数内で出す 次のフレームのClearが書き込める状態へ戻す
		return sceneDepth.GetSRV();
	}
	case RenderDebugView::ShadowMap:
		if (!shadowSystem->IsReady()) return {};
		return shadowSystem->GetSRV(); // ShadowPassの後は読める状態になっている
	default:
		return {};
	}
}

bool RenderDebugSystem::DrawView(ID3D12GraphicsCommandList* _cmd)
{
	// 深度が描画先に付いたままだと読めないので、描画先を先に変えてから元の画像を遷移させる
	_cmd->OMSetRenderTargets(1, &rtv.cpu, FALSE, nullptr);
	_cmd->ClearRenderTargetView(rtv.cpu, GAME_VIEW_CLEAR_COLOR, 0, nullptr);
	const D3D12_GPU_DESCRIPTOR_HANDLE source{ PrepareSource(_cmd) };

	const RenderDebugCB data{ static_cast<std::uint32_t>(view), cameraSystem->GetNearClip(), cameraSystem->GetFarClip(), depthDisplayDistance };
	ringCBV.Reset();
	const D3D12_GPU_VIRTUAL_ADDRESS dataAddress{ ringCBV.Update(&data, static_cast<UINT>(sizeof(data))) };
	ID3D12RootSignature* rootSignature{ shaderSystem->GetRootSignature(RootSigID::PostEffect) };
	ID3D12PipelineState* pipeline{ shaderSystem->GetPipeline(PipelineID::RenderDebug) };
	if (source.ptr == 0 || dataAddress == 0 || !rootSignature || !pipeline)
	{
		DEBUG_LOG_ERROR("描画の途中の画像を描くためのデータの取得に失敗しました\n");
		return false;
	}

	// ShadowMapは正方形なので縦横比を保って中央へ置く それ以外は画面と同じ大きさ
	const int width{ view == RenderDebugView::ShadowMap ? (std::min)(textureSize.x, textureSize.y) : textureSize.x };
	const int height{ view == RenderDebugView::ShadowMap ? width : textureSize.y };
	const int left{ (textureSize.x - width) / 2 };
	const int top{ (textureSize.y - height) / 2 };
	const D3D12_VIEWPORT viewport{ static_cast<float>(left), static_cast<float>(top), static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f };
	const D3D12_RECT scissorRect{ left, top, left + width, top + height };
	_cmd->RSSetViewports(1, &viewport);
	_cmd->RSSetScissorRects(1, &scissorRect);

	_cmd->SetGraphicsRootSignature(rootSignature);
	_cmd->SetPipelineState(pipeline);
	DescriptorManager::Instance().SetDiscriptor(_cmd); // SRVを使うのでDescriptorHeapをセット
	_cmd->SetGraphicsRootDescriptorTable(0, source); // 元の画像(t0)
	_cmd->SetGraphicsRootConstantBufferView(1, dataAddress); // 見る値の番号など(b0 space1)
	_cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	GraphicsMetrics::RecordDrawCall(GraphicsPass::DebugPreview);
	_cmd->DrawInstanced(3, 1, 0, 0); // SV_VertexIDから画面全体を覆う三角形を作る
	return true;
}

#else

// Releaseでは使われない
bool RenderDebugSystem::Setup(const ShaderSystem*, GraphicsSystem*, const ShadowSystem*, const CameraSystem*)
{
	return true;
}

void RenderDebugSystem::Shutdown()
{}

bool RenderDebugSystem::Draw(DebugUISystem&, const Vector2Int&, RenderPath&)
{
	return false;
}

bool RenderDebugSystem::IsRenderNeeded(RenderPath) const
{
	return false;
}

bool RenderDebugSystem::Render(ID3D12GraphicsCommandList*, D3D12_CPU_DESCRIPTOR_HANDLE)
{
	return true;
}

#endif
