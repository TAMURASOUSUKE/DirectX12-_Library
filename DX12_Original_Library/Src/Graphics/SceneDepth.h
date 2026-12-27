#pragma once
#include <windows.h>
#include <d3d12.h>
#include <wrl/client.h>
#include "GraphicsInternalType.h"
using Microsoft::WRL::ComPtr;

// 深度を持ち、作成や状態遷移をおこなう
class SceneDepth
{
public:
	SceneDepth() = default;
	~SceneDepth() = default;

	SceneDepth(const SceneDepth& _other) = delete;
	SceneDepth& operator=(const SceneDepth& _other) = delete;

	// 初期化
	bool Setup(ID3D12Device* _device, UINT _width, UINT _height);
	// 終了処理
	void Shutdown();

	// 深度のサイズを変更する
	bool Resize(UINT _width, UINT _height);

	// 深度をクリアする
	bool Clear(ID3D12GraphicsCommandList* _cmd);

	// 描く状態に遷移する
	bool TransitionToWrite(ID3D12GraphicsCommandList* _cmd);
	// Shaderから読める状態に遷移する
	bool TransitionToRead(ID3D12GraphicsCommandList* _cmd);

	// CPU側のDSVを返す
	D3D12_CPU_DESCRIPTOR_HANDLE GetDSV() const { return dsvHandle.cpu; }
	// GPU側のSRVを返す
	D3D12_GPU_DESCRIPTOR_HANDLE GetSRV() const { return srvHandle.gpu; }

private:
	// リソース,srv,dsvを作成する
	bool Create(UINT _width, UINT _height);
	// 遷移を一か所にまとめる
	bool Transition(ID3D12GraphicsCommandList* _commandList, D3D12_RESOURCE_STATES _nextState);

private:
	ID3D12Device* device{ nullptr }; // 渡されるデバイス
	ComPtr<ID3D12Resource> resource{ nullptr }; // 深度作成に使うリソース
	DescriptorHandle srvHandle{}; // SRV用ハンドル
	DescriptorHandle dsvHandle{}; // SDV用ハンドル
	D3D12_RESOURCE_STATES currentState{ D3D12_RESOURCE_STATES::D3D12_RESOURCE_STATE_DEPTH_WRITE }; // 現在のリソースの状態
	bool isInitialized{ false }; // 初期化されているか
};
