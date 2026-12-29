#include "../DescriptorManager.h"
#include "../ShaderSystem.h"
#include "../GraphicsMetrics.h"
#include "../../Debug/DebugLogs.h"
#include "DebugTexturePreview.h"

bool DebugTexturePreview::Draw(ID3D12GraphicsCommandList* _cmd, const ShaderSystem& _shaderSystem, D3D12_CPU_DESCRIPTOR_HANDLE _rtv,
	D3D12_GPU_DESCRIPTOR_HANDLE _srv, const D3D12_RECT& _rect)
{
	if (!_cmd)
	{
		DEBUG_LOG_ERROR("渡されたcommandListが不正です\n");
		return false;
	}

	if (!_rtv.ptr)
	{
		DEBUG_LOG_ERROR("渡されたrtvが不正です\n");
		return false;
	}

	if (!_srv.ptr)
	{
		DEBUG_LOG_ERROR("渡されたsrvが不正です\n");
		return false;
	}

	const LONG height{ _rect.bottom - _rect.top };
	const LONG width{ _rect.right - _rect.left };
	if (height <= 0 || width <= 0)
	{
		DEBUG_LOG_ERROR("渡された範囲の幅か高さが不正です\n");
		return false;
	}

	ID3D12RootSignature* rootSig{ _shaderSystem.GetRootSignature(RootSigID::PostEffect) };
	if (!rootSig)
	{
		DEBUG_LOG_ERROR("RootSignatureの取得に失敗しました\n");
		return false;
	}
	ID3D12PipelineState* pipeline{ _shaderSystem.GetPipeline(PipelineID::PostEffect) };
	if (!pipeline)
	{
		DEBUG_LOG_ERROR("PipelineStateの取得に失敗しました\n");
		return false;
	}

	_cmd->OMSetRenderTargets(1, &_rtv, false, nullptr);

	D3D12_VIEWPORT viewport{ static_cast<float>(_rect.left), static_cast<float>(_rect.top), static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f };
	_cmd->RSSetViewports(1, &viewport);
	_cmd->RSSetScissorRects(1, &_rect);

	_cmd->SetGraphicsRootSignature(rootSig);
	_cmd->SetPipelineState(pipeline);

	// SRVなのでGPU可視DescriptorHeapが必要
	DescriptorManager::Instance().SetDiscriptor(_cmd);

	// PostEffectのRootParameter[0]はt0
	_cmd->SetGraphicsRootDescriptorTable(0, _srv);
	_cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	// PostEffectVSがSV_VertexIDからフルスクリーン三角形を作る
	GraphicsMetrics::RecordDrawCall(GraphicsPass::DebugPreview);
	_cmd->DrawInstanced(3, 1, 0, 0);
	return true;
}
