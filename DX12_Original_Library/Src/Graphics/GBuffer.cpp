#include "../Debug/DebugLogs.h"
#include "DescriptorManager.h"
#include "GBuffer.h"
#include "../External/Common/d3dx12.h"

namespace
{
	// 1枚目と2枚目のリソースの設定構造体の異なる部分だけを設定して共有部分は一括で作り返すヘルパー
	D3D12_RESOURCE_DESC GetResourceDesc(DXGI_FORMAT _format, UINT _width, UINT _height)
	{
		D3D12_RESOURCE_DESC desc{};
		desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
		desc.Format = _format;
		desc.Width = _width;
		desc.Height = _height;
		desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
		desc.DepthOrArraySize = 1;
		desc.MipLevels = 1;
		desc.SampleDesc = { 1, 0 };
		return desc;
	}

	// 1枚目と2枚目のRTVViewの異なる部分だけを設定して共有部分は一括で作り返すヘルパー
	D3D12_RENDER_TARGET_VIEW_DESC GetRTVViewDesc(DXGI_FORMAT _format)
	{
		D3D12_RENDER_TARGET_VIEW_DESC rtvDesc{};
		rtvDesc.Format = _format;
		rtvDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
		rtvDesc.Texture2D.MipSlice = 0;
		rtvDesc.Texture2D.PlaneSlice = 0;
		return rtvDesc;
	}
	
	// 1枚目と2枚目のSRVViewの異なる部分だけを設定して共有部分は一括で作り返すヘルパー
	D3D12_SHADER_RESOURCE_VIEW_DESC GetSRVViewDesc(DXGI_FORMAT _format)
	{
		D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
		srvDesc.Format = _format;
		srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
		srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING; // 0 = R, 1 = G, 2 = B, 3 = A をそのままマッピングするマクロ
		srvDesc.Texture2D.MostDetailedMip = 0;
		srvDesc.Texture2D.MipLevels = 1;
		srvDesc.Texture2D.PlaneSlice = 0;
		srvDesc.Texture2D.ResourceMinLODClamp = 0.0f;
		return  srvDesc;
	}

}

bool GBuffer::Setup(ID3D12Device* _device, UINT _width, UINT _height)
{
	if (isInitialized)
	{
		DEBUG_LOG_ERROR("すでに初期化されています\n");
		return false;
	}

	if (!_device)
	{
		DEBUG_LOG_ERROR("不正なデバイスが渡されました\n");
		return false;
	}

	Shutdown();
	device = _device;
	if (!Create(_width, _height))
	{
		Shutdown();
		return false; // ログは関数内で出す
	}
	isInitialized = true;
	return true;
}

void GBuffer::Shutdown()
{
	DescriptorManager& descriptorManager{ DescriptorManager::Instance() };
	for (std::size_t i{ 0 }; i < GBUFFER_RESOURCE_COUNT; i++)
	{
		descriptorManager.Free(HeapKind::CBV_SRV_UAV, srvHandles[i]);
		descriptorManager.Free(HeapKind::RTV, rtvHandles[i]);
		srvHandles[i] = {};
		rtvHandles[i] = {};
		resources[i].Reset();
	}
	currentState = D3D12_RESOURCE_STATE_RENDER_TARGET;
	device = nullptr;
	isInitialized = false;
}

bool GBuffer::Resize(UINT _width, UINT _height)
{
	if (!isInitialized)
	{
		DEBUG_LOG_ERROR("初期化の前に深度のサイズ変更が呼ばれました\n");
		return false;
	}
	return Create(_width, _height); // ログは関数内で出す
}

bool GBuffer::TransitionToWrite(ID3D12GraphicsCommandList* _cmd)
{
	if (!_cmd)
	{
		DEBUG_LOG_ERROR("不正なcommandListが渡されました\n");
		return  false;
	}
	return Transition(_cmd, D3D12_RESOURCE_STATE_RENDER_TARGET); // PSから読める状態へ
}

void GBuffer::Clear(ID3D12GraphicsCommandList* _cmd)
{
	if (!_cmd || !isInitialized)
	{
		DEBUG_LOG_ERROR("GBufferを消す準備ができていません\n");
		return;
	}
	for (const DescriptorHandle& rtvHandle : rtvHandles) _cmd->ClearRenderTargetView(rtvHandle.cpu, GBUFFER_CLEAR_COLOR, 0, nullptr);
}

bool GBuffer::TransitionToRead(ID3D12GraphicsCommandList* _cmd)
{
	if (!_cmd)
	{
		DEBUG_LOG_ERROR("不正なcommandListが渡されました\n");
		return  false;
	}
	return Transition(_cmd, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE); // PSから読める状態へ
}

bool GBuffer::Create(UINT _width, UINT _height)
{
	HRESULT result{};
	D3D12_HEAP_PROPERTIES heapProperties{}; // 頂点ヒープの設定
	heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT; // デフォルトヒープに設定
	heapProperties.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN; // ページング

	ComPtr<ID3D12Resource> baseColorMetallicResource{ nullptr }; // GBufferに入れる1枚目のリソース 
	ComPtr<ID3D12Resource> normalRoughnessResource{ nullptr }; // GBufferに入れる2枚目のリソース
	D3D12_RESOURCE_DESC baseColorMetallicDesc{ GetResourceDesc(DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, _width, _height) }; // 1枚目用の設定
	D3D12_RESOURCE_DESC normalRoughnessDesc{ GetResourceDesc(DXGI_FORMAT_R10G10B10A2_UNORM, _width, _height) }; // 2枚目用の設定

	// 毎フレーム同じ値で消すので、GPUが速く消せるように作る時に値を伝えておく
	const CD3DX12_CLEAR_VALUE baseColorMetallicClear{ baseColorMetallicDesc.Format, GBUFFER_CLEAR_COLOR };
	const CD3DX12_CLEAR_VALUE normalRoughnessClear{ normalRoughnessDesc.Format, GBUFFER_CLEAR_COLOR };

	// 書き込める状態で作る
	// 1枚目
	result = device->CreateCommittedResource(&heapProperties, D3D12_HEAP_FLAG_NONE, &baseColorMetallicDesc, D3D12_RESOURCE_STATE_RENDER_TARGET, &baseColorMetallicClear, IID_PPV_ARGS(&baseColorMetallicResource));
	DEBUG_ASSERT(SUCCEEDED(result)); // デバッグ時失敗したら場所を知らせる
	if (FAILED(result)) return false;
	// 2枚目
	result = device->CreateCommittedResource(&heapProperties, D3D12_HEAP_FLAG_NONE, &normalRoughnessDesc, D3D12_RESOURCE_STATE_RENDER_TARGET, &normalRoughnessClear, IID_PPV_ARGS(&normalRoughnessResource));
	DEBUG_ASSERT(SUCCEEDED(result)); // デバッグ時失敗したら場所を知らせる
	if (FAILED(result)) return false; // 一枚目のローカル変数も捨てられる

	DescriptorManager& instance{ DescriptorManager::Instance() };
	for (std::size_t i{ 0 }; i < GBUFFER_RESOURCE_COUNT; i++)
	{
		// Resizeの時に毎回の確保を避けるため番号がないときにのみ確保する
			if (!srvHandles[i].IsValid())
			{
				srvHandles[i] = instance.Allocate(HeapKind::CBV_SRV_UAV);
				if (!srvHandles[i].IsValid())
				{
					DEBUG_LOG_ERROR("srvの確保に失敗しました\n");
					return false;
				}
			}
		if (!rtvHandles[i].IsValid())
		{
			rtvHandles[i] = instance.Allocate(HeapKind::RTV);
			if (!rtvHandles[i].IsValid())
			{
				DEBUG_LOG_ERROR("rtvの確保に失敗しました\n");
				instance.Free(HeapKind::CBV_SRV_UAV, srvHandles[i]);
				srvHandles[i] = {};
				return false;
			}
		}
	}

	// 番号がないときだけ確保されているのでここから作る
	D3D12_RENDER_TARGET_VIEW_DESC rtvBaseColorMetallicDesc{ GetRTVViewDesc(DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) };
	D3D12_RENDER_TARGET_VIEW_DESC rtvNormalRoughnessDesc{ GetRTVViewDesc(DXGI_FORMAT_R10G10B10A2_UNORM) };
	D3D12_SHADER_RESOURCE_VIEW_DESC srvBaseColorMetallicDesc{ GetSRVViewDesc(DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) };
	D3D12_SHADER_RESOURCE_VIEW_DESC srvNormalRoughnessDesc{ GetSRVViewDesc(DXGI_FORMAT_R10G10B10A2_UNORM) };
	device->CreateRenderTargetView(baseColorMetallicResource.Get(), &rtvBaseColorMetallicDesc, rtvHandles[0].cpu);
	device->CreateRenderTargetView(normalRoughnessResource.Get(), &rtvNormalRoughnessDesc, rtvHandles[1].cpu);
	device->CreateShaderResourceView(baseColorMetallicResource.Get(), &srvBaseColorMetallicDesc, srvHandles[0].cpu);
	device->CreateShaderResourceView(normalRoughnessResource.Get(), &srvNormalRoughnessDesc, srvHandles[1].cpu);
	resources = { baseColorMetallicResource, normalRoughnessResource };
	currentState = D3D12_RESOURCE_STATE_RENDER_TARGET;
	return true;
}

bool GBuffer::Transition(ID3D12GraphicsCommandList* _commandList, D3D12_RESOURCE_STATES _nextState)
{
	if (!_commandList || resources.empty() || !resources[0] || !resources[1])
	{
		DEBUG_LOG_ERROR("GBufferのResourceStateを変更できません CommandListまたはリソースが無効です\n");
		return false;
	}
	// すでに目的のStateならBarrierを発行しない
	if (currentState == _nextState) return true;

	std::array<D3D12_RESOURCE_BARRIER, GBUFFER_RESOURCE_COUNT> barriers{}; // リソースが複数あるのでそれに合わせたバリア
	for (std::size_t i{ 0 }; i < GBUFFER_RESOURCE_COUNT; i++)
	{
		D3D12_RESOURCE_BARRIER barrier{};
		barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
		barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
		barrier.Transition.pResource = resources[i].Get();
		barrier.Transition.StateBefore = currentState; // CPU側で記録している現在のState
		barrier.Transition.StateAfter = _nextState; // この後の処理で必要になるState
		barrier.Transition.Subresource = 0;
		barriers[i] = barrier;
	}
	_commandList->ResourceBarrier(GBUFFER_RESOURCE_COUNT, &barriers[0]);
	currentState = _nextState;
	return true;
}
