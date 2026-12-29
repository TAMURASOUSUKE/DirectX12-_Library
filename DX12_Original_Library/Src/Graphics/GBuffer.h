#pragma once
#include <windows.h>
#include <wrl/client.h>
#include <d3d12.h>
#include <array>
#include "GraphicsInternalType.h"
#include "GraphicsInternalConstant.h"
using Microsoft::WRL::ComPtr;

// Deferred用の描画先を2枚持ちサイズ変更や状態の切り替えを行う
class GBuffer
{
public:
	GBuffer() = default;
	~GBuffer() = default;

	GBuffer(const GBuffer& _other) = delete;
	GBuffer& operator=(const GBuffer& _other) = delete;

	// 初期化  両方同じ大きさを共有する
	bool Setup(ID3D12Device* _device, UINT _width, UINT _height);
	// 終了処理
	void Shutdown();

	// GBufferのサイズを変更する 両方同じ大きさを共有する
	bool Resize(UINT _width, UINT _height);

	// 描く状態に遷移する
	bool TransitionToWrite(ID3D12GraphicsCommandList* _cmd);
	// 前のフレームの値を消す 描く状態に遷移してから呼ぶ
	void Clear(ID3D12GraphicsCommandList* _cmd);
	// Shaderから読める状態に遷移する
	bool TransitionToRead(ID3D12GraphicsCommandList* _cmd);

	// CPUハンドルを両方取得するGetter
	std::array<D3D12_CPU_DESCRIPTOR_HANDLE, GBUFFER_RESOURCE_COUNT> GetRTVHandles() const { return { rtvHandles[0].cpu, rtvHandles[1].cpu}; }
	// GPUハンドルを両方取得するGetter
	std::array<D3D12_GPU_DESCRIPTOR_HANDLE, GBUFFER_RESOURCE_COUNT> GetSRVHandles() const { return { srvHandles[0].gpu, srvHandles[1].gpu}; }

private:
	// リソース,srv,rtvを作成する
	bool Create(UINT _width, UINT _height);
	// 遷移を一か所にまとめる
	bool Transition(ID3D12GraphicsCommandList* _commandList, D3D12_RESOURCE_STATES _nextState);

private:
	ID3D12Device* device{ nullptr }; // 渡されるデバイス
	std::array<ComPtr<ID3D12Resource>, GBUFFER_RESOURCE_COUNT> resources{}; // GBufferが持つリソース
	std::array<DescriptorHandle, GBUFFER_RESOURCE_COUNT> rtvHandles{}; // 描画先のハンドル
	std::array<DescriptorHandle, GBUFFER_RESOURCE_COUNT> srvHandles{}; // Shaderの読み込み先のハンドル
	D3D12_RESOURCE_STATES currentState{ D3D12_RESOURCE_STATE_RENDER_TARGET };// 書き込み先の状態から
	bool isInitialized{ false }; // 初期化されたか

};
