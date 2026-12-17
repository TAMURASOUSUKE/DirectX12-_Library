#include <algorithm>
#include "../External/Common/d3dx12.h"
#include "../External/imgui/imgui.h"
#include "../Debug/DebugLogs.h"
#include "../Graphics/DescriptorManager.h"
#include "../Graphics/GraphicsDevice.h"
#include "DebugUIInternalConstant.h"
#include "GameView.h"

bool GameView::Setup()
{
	Shutdown();
	rtv = DescriptorManager::Instance().Allocate(HeapKind::RTV);
	if (!rtv.IsValid())
	{
		DEBUG_LOG_ERROR("GameView用のRTVの確保に失敗しました\n");
		return false;
	}
	srv = DescriptorManager::Instance().Allocate(HeapKind::CBV_SRV_UAV);
	if (!srv.IsValid())
	{
		DEBUG_LOG_ERROR("GameView用のSRVの確保に失敗しました\n");
		DescriptorManager::Instance().Free(HeapKind::RTV, rtv);
		rtv = {};
		return false;
	}
	return true;
}

void GameView::Shutdown()
{
	texture.Reset();
	if (rtv.IsValid()) DescriptorManager::Instance().Free(HeapKind::RTV, rtv);
	if (srv.IsValid()) DescriptorManager::Instance().Free(HeapKind::CBV_SRV_UAV, srv);

	rtv = {};
	srv = {};
	textureSize = Vector2Int::Zero;
	ResetArea();
}

bool GameView::Resize(const Vector2Int& _size)
{
	// 最小化中は大きさが0になるので今のテクスチャを残す
	if (_size.x <= 0 || _size.y <= 0) return IsReady();
	if (texture && textureSize.x == _size.x && textureSize.y == _size.y) return true;

	// 前のフレームで使っているテクスチャを消さないようにGPUを待つ
	GraphicsDevice& graphicsDevice{ GraphicsDevice::Instance() };
	if (!graphicsDevice.WaitForGPU())
	{
		DEBUG_LOG_ERROR("GameViewを作り直す前のGPU待機に失敗しました\n");
		return false;
	}
	texture.Reset();

	// 書くときと読むときで形式を変えるためにTypelessで作る
	const CD3DX12_HEAP_PROPERTIES heapProperties(D3D12_HEAP_TYPE_DEFAULT);
	const CD3DX12_RESOURCE_DESC desc{ CD3DX12_RESOURCE_DESC::Tex2D(GAME_VIEW_RESOURCE_FORMAT, 
		static_cast<UINT64>(_size.x), static_cast<UINT>(_size.y), 1, 1, 1, 0, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET) };
	const CD3DX12_CLEAR_VALUE clearValue(GAME_VIEW_RTV_FORMAT, GAME_VIEW_CLEAR_COLOR);

	const HRESULT result{ graphicsDevice.GetDevice()->CreateCommittedResource(&heapProperties, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_RENDER_TARGET, &clearValue, IID_PPV_ARGS(&texture)) };
	if (FAILED(result))
	{
		DEBUG_LOG_ERROR("GameViewのテクスチャの作成に失敗しました Width : {} Height : {}\n", _size.x, _size.y);
		return false;
	}

	// ゲームはバックバッファと同じ形式で描く
	D3D12_RENDER_TARGET_VIEW_DESC rtvDesc{};
	rtvDesc.Format = GAME_VIEW_RTV_FORMAT;
	rtvDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
	graphicsDevice.GetDevice()->CreateRenderTargetView(texture.Get(), &rtvDesc, rtv.cpu);

	// ImGUIは色変換をしないので書かれた値のまま読み背景が透けないようにαは常に1
	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
	srvDesc.Format = GAME_VIEW_SRV_FORMAT;
	srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Shader4ComponentMapping = D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(0, 1, 2, D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1);
	srvDesc.Texture2D.MipLevels = 1;
	graphicsDevice.GetDevice()->CreateShaderResourceView(texture.Get(), &srvDesc, srv.cpu);

	textureSize = _size;
	return true;
}

void GameView::ShowWindow()
{
	ResetArea();

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
	const bool isOpen{ ImGui::Begin(GAME_VIEW_WINDOW_NAME, nullptr, 
		ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoCollapse) };
	ImGui::PopStyleVar();

	const ImVec2 available{ ImGui::GetContentRegionAvail() }; // 現在のカーソルからウィンドウ端までどのくらい空いているか
	if (isOpen && IsReady() && available.x >= 1.0f && available.y >= 1.0f)
	{
		// 縦横比を保ったまま収まる大きさにして中央へ置く
		const float scale{ (std::min)(available.x / static_cast<float>(textureSize.x), available.y / static_cast<float>(textureSize.y)) };
		size.x = (std::max)(1, static_cast<int>(static_cast<float>(textureSize.x) * scale));
		size.y = (std::max)(1, static_cast<int>(static_cast<float>(textureSize.y) * scale));
		const ImVec2 start{ ImGui::GetCursorScreenPos() };
		position.x = static_cast<int>(start.x + (available.x - static_cast<float>(size.x)) * 0.5f);
		position.y = static_cast<int>(start.y + (available.y - static_cast<float>(size.y)) * 0.5f);

		ImGui::SetCursorScreenPos(ImVec2(static_cast<float>(position.x), static_cast<float>(position.y)));
		ImGui::Image(static_cast<ImTextureID>(srv.gpu.ptr), ImVec2(static_cast<float>(size.x), static_cast<float>(size.y)));
		isHovered = ImGui::IsItemHovered();
	}
	ImGui::End();
}

void GameView::ResetArea()
{
	position = Vector2Int::Zero;
	size = Vector2Int::Zero;
	isHovered = false;
}

void GameView::TransitionToShaderResource(ID3D12GraphicsCommandList* _cmd)
{
	if (!_cmd || !texture) return;
	const CD3DX12_RESOURCE_BARRIER barrier{ CD3DX12_RESOURCE_BARRIER::Transition(texture.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE) };
	_cmd->ResourceBarrier(1, &barrier);
}

void GameView::TransitionToRenderTarget(ID3D12GraphicsCommandList* _cmd)
{
	if (!_cmd || !texture) return;
	const CD3DX12_RESOURCE_BARRIER barrier{ CD3DX12_RESOURCE_BARRIER::Transition(texture.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET) };
	_cmd->ResourceBarrier(1, &barrier);
}
