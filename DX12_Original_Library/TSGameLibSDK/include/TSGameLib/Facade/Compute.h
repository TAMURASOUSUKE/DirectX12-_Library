#pragma once
#include <cstddef>
#include "../Core/Handle/ComputePipelineHandle.h"
#include "../Core/Handle/GPUBufferHandle.h"
#include "../Core/Handle/TexHandle.h"
#include "../Core/Handle/ShaderHandle.h"
#include "../Graphics/GraphicsType.h"

// GPUによる汎用計算機能の提供
namespace Compute
{
	// ComputeShaderを読み込む
	ShaderHandle LoadShader(const wchar_t* _filePath);

	 // ComputeShaderからPipelineを作成する(b0, t0, u0のSpace0を使用する)
	ComputePipelineHandle CreateComputePipeline(ShaderHandle _computeShader);

	// StructuredBufferを作成し、必要なら初期転送を予約する
	GPUBufferHandle CreateGPUBuffer(const GPUBufferDesc& _desc, const void* _initialData = nullptr, std::size_t _dataSize = 0);

	// GPUから読み書き可能なテクスチャを生成する関数
	TexHandle CreateTexture(const TextureDesc& _desc);

	// Computeの実行要求を行う
	bool Dispatch(const ComputeDispatchDesc& _desc, const void* _data = nullptr, std::size_t _parameterSize = 0);

	// 同期ReadbackによってComputeの計算結果を返す GPUが終わるまでCPUが止まる 前のフレームまでに送信したDispatchの結果が読めます
	bool ReadBackBuffer(GPUBufferHandle _handle, void* _dst, std::size_t _size);

	// ComputeShaderの解放
	void Unload(ShaderHandle _handle);

	// ComputePipelineの解放
	void Unload(ComputePipelineHandle _handle);

	// GPUBufferの解放
	void Unload(GPUBufferHandle _handle);
}
