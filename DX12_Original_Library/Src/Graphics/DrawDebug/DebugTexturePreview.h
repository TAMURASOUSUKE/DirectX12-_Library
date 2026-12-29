#pragma once
#include <d3d12.h>

class ShaderSystem; // pipelineとrootSigをもらうため

// viewportとscissorを決めてposteffectのpipelineで三角形を一枚描く
namespace DebugTexturePreview
{
	// 渡された範囲とRTV,SRVからそのテクスチャを描画する
	bool Draw(ID3D12GraphicsCommandList* _cmd, const ShaderSystem& _shaderSystem, D3D12_CPU_DESCRIPTOR_HANDLE _rtv,
		D3D12_GPU_DESCRIPTOR_HANDLE _srv, const D3D12_RECT& _rect);
}
