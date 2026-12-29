#include "../Debug/DebugLogs.h"
#include "DescriptorManager.h"
#include "SceneDepth.h"

namespace 
{
	constexpr float CLEAR_DEPTH{ 0.0f }; // 深度のクリア値 最も遠い値を入れるがReversed-zを導入するので0
}

bool SceneDepth::Setup(ID3D12Device* _device, UINT _width, UINT _height)
{
	if (isInitialized)
	{
		DEBUG_LOG_ERROR("すでに初期化されています\n");
		return false;
	}

	if (!_device)
	{
		DEBUG_LOG_ERROR("不正なdeviceが渡されました\n");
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

void SceneDepth::Shutdown()
{
	DescriptorManager& descriptorManager{ DescriptorManager::Instance() };
	descriptorManager.Free(HeapKind::CBV_SRV_UAV, srvHandle);
	descriptorManager.Free(HeapKind::DSV, dsvHandle);
	srvHandle = {};
	dsvHandle = {};
	currentState = D3D12_RESOURCE_STATE_DEPTH_WRITE;
	resource.Reset();
	device = nullptr;
	isInitialized = false;
}

bool SceneDepth::Resize(UINT _width, UINT _height)
{
	if (!isInitialized)
	{
		DEBUG_LOG_ERROR("初期化の前に深度のサイズ変更が呼ばれました\n");
		return false;
	}
	return Create(_width, _height); // ログは関数内で出す
}

bool SceneDepth::Clear(ID3D12GraphicsCommandList* _cmd)
{
	if (!_cmd)
	{
		DEBUG_LOG_ERROR("不正なcommandListが渡されました\n");
		return  false;
	}

	if (!TransitionToWrite(_cmd)) return false; // クリアは書き込める状態でしか行えない

	_cmd->ClearDepthStencilView(dsvHandle.cpu, D3D12_CLEAR_FLAG_DEPTH, CLEAR_DEPTH, 0, 0, nullptr);
	return true;
}

bool SceneDepth::TransitionToWrite(ID3D12GraphicsCommandList* _cmd)
{
	if (!_cmd)
	{
		DEBUG_LOG_ERROR("不正なcommandListが渡されました\n");
		return  false;
	}
	return Transition(_cmd, D3D12_RESOURCE_STATE_DEPTH_WRITE);
}

bool SceneDepth::TransitionToRead(ID3D12GraphicsCommandList* _cmd)
{
	if (!_cmd)
	{
		DEBUG_LOG_ERROR("不正なcommandListが渡されました\n");
		return  false;
	}
	return Transition(_cmd, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE); // PSから読める状態へ
}

bool SceneDepth::Create(UINT _width, UINT _height)
{
	HRESULT result{};
	ComPtr<ID3D12Resource> newResource{}; // 失敗しても深度を残さないように
	D3D12_HEAP_PROPERTIES dsvHeapProperties{}; // 頂点ヒープの設定
	dsvHeapProperties.Type = D3D12_HEAP_TYPE_DEFAULT; // デフォルトヒープに設定
	dsvHeapProperties.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN; // ページング

	// 深度バッファのリソース設定
	D3D12_RESOURCE_DESC dsvResourceDesc{};
	dsvResourceDesc.Width = _width;
	dsvResourceDesc.Height = _height;
	dsvResourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	dsvResourceDesc.Format = DXGI_FORMAT_R32_TYPELESS; // リソースは指定しない
	dsvResourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL; // 深度バッファとして使う
	dsvResourceDesc.DepthOrArraySize = 1;
	dsvResourceDesc.MipLevels = 1;
	dsvResourceDesc.SampleDesc = { 1, 0 };

	// 深度クリアのための設定
	D3D12_CLEAR_VALUE dsvClearValue{};
	dsvClearValue.Format = DXGI_FORMAT_D32_FLOAT;
	dsvClearValue.DepthStencil.Depth = CLEAR_DEPTH;
	dsvClearValue.DepthStencil.Stencil = 0;

	// 書き込める状態で作る
	result = device->CreateCommittedResource(&dsvHeapProperties, D3D12_HEAP_FLAG_NONE, &dsvResourceDesc, D3D12_RESOURCE_STATE_DEPTH_WRITE, &dsvClearValue, IID_PPV_ARGS(&newResource));
	DEBUG_ASSERT(SUCCEEDED(result)); // デバッグ時失敗したら場所を知らせる
	if (FAILED(result)) return false;

	DescriptorManager& instance{ DescriptorManager::Instance() };
	// Resizeの時に毎回の確保を避けるため番号がないときにのみ確保する
	if (!srvHandle.IsValid())
	{
		srvHandle = instance.Allocate(HeapKind::CBV_SRV_UAV);
		if (!srvHandle.IsValid())
		{
			DEBUG_LOG_ERROR("srvの確保に失敗しました\n");
			return false;
		}
	}
	if (!dsvHandle.IsValid())
	{
		dsvHandle = instance.Allocate(HeapKind::DSV);
		if (!dsvHandle.IsValid())
		{
			DEBUG_LOG_ERROR("dsvの確保に失敗しました\n");
			instance.Free(HeapKind::CBV_SRV_UAV, srvHandle);
			srvHandle = {};
			return false;
		}
	}

	// DSVの作成
	D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
	dsvDesc.Format = DXGI_FORMAT_D32_FLOAT;
	dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
	dsvDesc.Flags = D3D12_DSV_FLAG_NONE;
	dsvDesc.Texture2D.MipSlice = 0;
	device->CreateDepthStencilView(newResource.Get(), &dsvDesc, dsvHandle.cpu);

	// SRVを作成
	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
	srvDesc.Format = DXGI_FORMAT_R32_FLOAT; // Shaderからは通常の32bit floatとして深度を読む
	srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING; // 0 = R, 1 = G, 2 = B, 3 = A をそのままマッピングするマクロ
	srvDesc.Texture2D.MostDetailedMip = 0;
	srvDesc.Texture2D.MipLevels = 1;
	srvDesc.Texture2D.PlaneSlice = 0;
	srvDesc.Texture2D.ResourceMinLODClamp = 0.0f;

	device->CreateShaderResourceView(newResource.Get(), &srvDesc, srvHandle.cpu);
	resource = newResource;
	currentState = D3D12_RESOURCE_STATE_DEPTH_WRITE; // 新しいresourceはwriteで始まるため
	return true;
}

bool SceneDepth::Transition(ID3D12GraphicsCommandList* _commandList, D3D12_RESOURCE_STATES _nextState)
{
	if (!_commandList || !resource)
	{
		DEBUG_LOG_ERROR("深度のResourceStateを変更できません CommandListまたはShadowMapが無効です\n");
		return false;
	}
	// すでに目的のStateならBarrierを発行しない
	if (currentState == _nextState) return true;

	D3D12_RESOURCE_BARRIER barrier{};
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	barrier.Transition.pResource = resource.Get();
	barrier.Transition.StateBefore = currentState; // CPU側で記録している現在のState
	barrier.Transition.StateAfter = _nextState; // この後の処理で必要になるState
	barrier.Transition.Subresource = 0;
	_commandList->ResourceBarrier(1, &barrier);
	currentState = _nextState;
	return true;
}
