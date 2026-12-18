#include <filesystem>
#include <vector>
#include "../External/imgui/imgui.h"
#include "../External/imgui/imgui_internal.h"
#include "../External/imgui/imgui_impl_dx12.h"
#include "../External/imgui/imgui_impl_win32.h"
#include "../Debug/DebugLogs.h"
#include "../Graphics/DescriptorManager.h"
#include "../Graphics/GPUMarker.h"
#include "../Graphics/GraphicsDevice.h"
#include "../Graphics/GraphicsInternalConstant.h"
#include "DebugUIInternalConstant.h"
#include "DebugUISystem.h"

// ImGUIのヘッダでは宣言がコメントになっているのでここで宣言しておく
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND _hwnd, UINT _msg, WPARAM _wp, LPARAM _lp);

namespace
{
	constexpr DXGI_FORMAT DEBUG_UI_RTV_FORMAT{ DXGI_FORMAT_R8G8B8A8_UNORM }; // ImGUIの色は変換済みなのでSRGBではない形式で描く
	std::vector<DescriptorHandle> textureHandles{}; // ImGUIへ貸しているSRV
}

namespace
{
	// ImGuiが画像用のSRVを欲しい時に呼ばれる
	void AllocateTextureSRV(ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE* _outCpu, D3D12_GPU_DESCRIPTOR_HANDLE* _outGpu)
	{
		const DescriptorHandle handle{ DescriptorManager::Instance().Allocate(HeapKind::CBV_SRV_UAV) };
		if (!handle.IsValid()) DEBUG_LOG_ERROR("ImGUI用のSRVの確保に失敗しました\n");
		else textureHandles.push_back(handle);

		*_outCpu = handle.cpu;
		*_outGpu = handle.gpu;
	}

	// ImGUIが画像用のSRVを使い終えた後に呼ばれる
	void FreeTextureSRV(ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE _cpu, D3D12_GPU_DESCRIPTOR_HANDLE _gpu)
	{
		for (std::size_t i{ 0 }; i < textureHandles.size(); i++)
		{
			if (textureHandles[i].cpu.ptr != _cpu.ptr) continue;
			DescriptorManager::Instance().Free(HeapKind::CBV_SRV_UAV, textureHandles[i]);
			textureHandles.erase(textureHandles.begin() + i);
			return;
		}
		DEBUG_LOG_WARNING("貸していないSRVがImGuiから返されました\n");
	}
}

bool DebugUISystem::Setup(HWND _hwnd)
{
	GraphicsDevice& graphicsDevice{ GraphicsDevice::Instance() };
	if (!_hwnd || !graphicsDevice.GetDevice())
	{
		DEBUG_LOG_ERROR("DebugUIの初期化に必要なWindowかDeviceがありません\n");
		return false;
	}

	backBufferRTV = DescriptorManager::Instance().Allocate(HeapKind::RTV);
	if (!backBufferRTV.IsValid())
	{
		DEBUG_LOG_ERROR("DebugUI用のRTVの確保に失敗しました\n");
		return false;
	}

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable; // Window同士をくっつけられるようにする
	ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly = true; // ゲームの絵を押した時にWindowが動かないようにする
	ImGui::StyleColorsDark();
	LoadFont();

	if (!ImGui_ImplWin32_Init(_hwnd))
	{
		DEBUG_LOG_ERROR("ImGUIのWin32側の初期化に失敗しました\n");
		ImGui::DestroyContext();
		DescriptorManager::Instance().Free(HeapKind::RTV, backBufferRTV);
		backBufferRTV = {};
		return false;
	}

	ImGui_ImplDX12_InitInfo info{};
	info.Device = graphicsDevice.GetDevice();
	info.CommandQueue = graphicsDevice.GetCommandQueue();
	info.NumFramesInFlight = static_cast<int>(FRAME_BUFFER_COUNT);
	info.RTVFormat = DEBUG_UI_RTV_FORMAT;
	info.DSVFormat = DXGI_FORMAT_UNKNOWN; // 深度は使わない
	info.SrvDescriptorHeap = DescriptorManager::Instance().GetHeap(HeapKind::CBV_SRV_UAV);
	info.SrvDescriptorAllocFn = AllocateTextureSRV;
	info.SrvDescriptorFreeFn = FreeTextureSRV;
	if (!ImGui_ImplDX12_Init(&info))
	{
		DEBUG_LOG_ERROR("ImGuiのDirectX12側の初期化に失敗しました\n");
		ImGui_ImplWin32_Shutdown();
		ImGui::DestroyContext();
		DescriptorManager::Instance().Free(HeapKind::RTV, backBufferRTV);
		backBufferRTV = {};
		return false;
	}

	if (!gameView.Setup())
	{
		ImGui_ImplDX12_Shutdown();
		ImGui_ImplWin32_Shutdown();
		ImGui::DestroyContext();
		DescriptorManager::Instance().Free(HeapKind::RTV, backBufferRTV);
		backBufferRTV = {};
		return false;
	}

	isInitialized = true;
	return true;
}

void DebugUISystem::Shutdown()
{
	if (!isInitialized) return;

	// 作った順と逆に閉じる
	gameView.Shutdown();
	ImGui_ImplDX12_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
	DescriptorManager::Instance().Free(HeapKind::RTV, backBufferRTV);

	backBufferRTV = {};
	isFrameStarted = false;
	isInitialized = false;
}

void DebugUISystem::BeginFrame(bool _isCursorLocked, Vector2Int _clientSize)
{
	if (!isInitialized) return;

	// 前のフレームが描かれずに終わっていたら閉じてから始める
	if (isFrameStarted) ImGui::EndFrame();

	// カーソル固定中と開発画面を隠している間はWindowがマウスを取らないようにする
	ImGuiIO& io{ ImGui::GetIO() };
	if (_isCursorLocked || !isVisible) io.ConfigFlags |= ImGuiConfigFlags_NoMouse;
	else io.ConfigFlags &= ~ImGuiConfigFlags_NoMouse;

	ImGui_ImplDX12_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();
	isFrameStarted = true;

	// F11で全画面へ
	if(ImGui::IsKeyPressed(ImGuiKey::ImGuiKey_F11)) ToggleVisible();

	if (!isVisible || !gameView.Resize(_clientSize))
	{
		gameView.ResetArea(); // ゲームはバックバッファへ直接描く
		return;
	}
	ShowDockSpace();
	gameView.ShowWindow();
}

void DebugUISystem::Render()
{
	if (!isInitialized || !isFrameStarted) return;
	ImGui::Render(); // 溜めた窓を頂点へ変える
	isFrameStarted = false;

	if (!isVisible) return; // 全画面のゲームの上には何も描かない

	GraphicsDevice& graphicsDevice{ GraphicsDevice::Instance() };
	ID3D12GraphicsCommandList* cmd{ graphicsDevice.GetCommandList() };
	GPU_MARKER("DebugUI");

	// リサイズでバックバッファが作り直されても古い物を指さないように毎フレーム作り直す
	D3D12_RENDER_TARGET_VIEW_DESC rtvDesc{};
	rtvDesc.Format = DEBUG_UI_RTV_FORMAT;
	rtvDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
	graphicsDevice.GetDevice()->CreateRenderTargetView(graphicsDevice.GetCurrentBackBuffer(), &rtvDesc, backBufferRTV.cpu);

	cmd->OMSetRenderTargets(1, &backBufferRTV.cpu, FALSE, nullptr);
	DescriptorManager::Instance().SetDiscriptor(cmd);
	
	// ゲームの絵をテクスチャへ描いたのでバックバッファには前の絵が残っている
	if (gameView.IsReady()) cmd->ClearRenderTargetView(backBufferRTV.cpu, DEBUG_UI_CLEAR_COLOR, 0, nullptr);

	gameView.TransitionToShaderResource(cmd);
	ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), cmd);
	gameView.TransitionToRenderTarget(cmd);
}

bool DebugUISystem::HandleMessage(HWND _hwnd, UINT _msg, WPARAM _wp, LPARAM _lp)
{
	if (!isInitialized) return false;
	return ImGui_ImplWin32_WndProcHandler(_hwnd, _msg, _wp, _lp) != 0;
}

bool DebugUISystem::IsMouseCaptured() const
{
	return isInitialized && ImGui::GetIO().WantCaptureMouse && !gameView.IsHovered(); // ゲームの絵の上ではゲームへ渡す
}

bool DebugUISystem::IsKeyboardCaptured() const
{
	return isInitialized && ImGui::GetIO().WantCaptureKeyboard && !gameView.IsHovered(); // ゲームの絵の上ではゲームへ渡す
}

D3D12_CPU_DESCRIPTOR_HANDLE DebugUISystem::GetGameViewRTV() const
{
	if (!isVisible || !gameView.IsReady()) return {};
	return gameView.GetRTV();
}

void DebugUISystem::ShowDemoWindow()
{
	if (!isFrameStarted) return;
	ImGui::ShowDemoWindow();
}

void DebugUISystem::LoadFont()
{
	ImGuiIO& io{ ImGui::GetIO() };

	// 無いファイルを渡すとImGuiが止まるので先に調べる
	if (std::filesystem::exists(DEBUG_UI_FONT_PATH) && io.Fonts->AddFontFromFileTTF(DEBUG_UI_FONT_PATH, DEBUG_UI_FONT_SIZE)) return;

	DEBUG_LOG_WARNING("日本語フォントを読み込めないためImGuiの最初の文字を使います\n");
	io.Fonts->AddFontDefault();
}

void DebugUISystem::ShowDockSpace()
{
	const ImGuiID dockSpaceID{ ImGui::GetID(DEBUG_UI_DOCK_SPACE_NAME) };
	const bool isFirst{ ImGui::DockBuilderGetNode(dockSpaceID) == nullptr }; // 並びの記録が無いか
	ImGui::DockSpaceOverViewport(dockSpaceID);

	if (isFirst) ImGui::DockBuilderDockWindow(GAME_VIEW_WINDOW_NAME, dockSpaceID);
}

void DebugUISystem::ToggleVisible()
{
	isVisible = !isVisible;
	if (!isVisible) ImGui::SetWindowFocus(nullptr); // 隠したWindowの文字の欄へ入力が続かないようにする
}

bool DebugUISystem::Edit(const std::string& _name, long& _value)
{

}

bool DebugUISystem::Edit(const std::string& _name, double& _value)
{

}

bool DebugUISystem::Edit(const std::string& _name, char& _value)
{

}

bool DebugUISystem::Edit(const std::string& _name, Vector2& _value)
{

}

bool DebugUISystem::Edit(const std::string& _name, Vector3& _value)
{

}

bool DebugUISystem::Edit(const std::string& _name, Vector4& _value)
{

}

bool DebugUISystem::Edit(const std::string& _name, int& _value, int _min, int _max)
{

}

bool DebugUISystem::Edit(const std::string& _name, float& _value, float _min, float _max)
{

}

bool DebugUISystem::EditColor(const std::string& _name, Vector4& _color)
{

}

bool DebugUISystem::Select(const std::string& _name, int& _index, const std::vector<std::string>& _items)
{

}

void DebugUISystem::Tree(const std::string& _name, const std::function<void()>& _content)
{

}

void DebugUISystem::SameLine()
{

}

void DebugUISystem::Separator()
{

}
