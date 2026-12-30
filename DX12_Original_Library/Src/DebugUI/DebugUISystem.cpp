#include <filesystem>
#include <vector>
#include <functional>
#include <string>
#include <algorithm>
#include <cfloat>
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

	// 入力した文字が今の容量を超える時にImGuiから呼ばれる
	int ResizeText(ImGuiInputTextCallbackData* _data)
	{
		if (_data->EventFlag != ImGuiInputTextFlags_CallbackResize) return 0;

		// 文字列を広げると置き場所が変わるので新しい場所をImGuiへ教える
		std::string* text{ static_cast<std::string*>(_data->UserData) };
		text->resize(static_cast<std::size_t>(_data->BufTextLen));
		_data->Buf = text->data();
		return 0;
	}

	// 正方形の枠を1つ置いて 画像を縦横比を保って中央へ収める 画像が無ければ枠だけ
	void AddThumbnail(const DebugUIImageItem& _item, float _side)
	{
		const ImVec2 start{ ImGui::GetCursorScreenPos() };
		const ImVec2 end{ start.x + _side, start.y + _side };
		ImGui::Dummy(ImVec2(_side, _side)); // 場所を取るだけの部品 押す操作は重ねた行が受け取る

		ImDrawList& drawList{ *ImGui::GetWindowDrawList() };
		drawList.AddRectFilled(start, end, ImGui::GetColorU32(ImGuiCol_FrameBg));
		if (_item.srv.ptr != 0 && _item.size.x > 0 && _item.size.y > 0)
		{
			// 長い方の辺を枠に合わせて 短い方の余りを両側へ分ける
			const float scale{ _side / static_cast<float>((std::max)(_item.size.x, _item.size.y)) };
			const ImVec2 margin{ (_side - static_cast<float>(_item.size.x) * scale) * 0.5f, (_side - static_cast<float>(_item.size.y) * scale) * 0.5f };
			drawList.AddImage(static_cast<ImTextureID>(_item.srv.ptr), ImVec2(start.x + margin.x, start.y + margin.y), ImVec2(end.x - margin.x, end.y - margin.y));
		}
		drawList.AddRect(start, end, ImGui::GetColorU32(ImGuiCol_Border));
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

	curveEditor.Close(); // 次の初期化の後に前の窓が残らないようにする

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
	curveEditor.BeginFrame();
	isFrameStarted = true;

	// F11で開発用の画面の表示を切り替える
	if(ImGui::IsKeyPressed(ImGuiKey::ImGuiKey_F11, false)) ToggleVisible();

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
	if (isVisible) curveEditor.EndFrame(); // 全部の欄が出終わった後に 相手の欄が無かったカーブの窓を出す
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
	return isInitialized && isVisible && ImGui::GetIO().WantCaptureMouse && !gameView.IsHovered(); // ゲームの絵の上ではゲームへ渡す
}

bool DebugUISystem::IsKeyboardCaptured() const
{
	return isInitialized && isVisible && ImGui::GetIO().WantCaptureKeyboard && !gameView.IsHovered(); // ゲームの絵の上ではゲームへ渡す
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

void DebugUISystem::Window(const std::string& _name, const std::function<void()>& _content, const Vector2Int& _firstSize)
{
	if (!CanShowItem(_name) || !_content) return;

	if (_firstSize.x > 0 && _firstSize.y > 0) ImGui::SetNextWindowSize(ImVec2(static_cast<float>(_firstSize.x), static_cast<float>(_firstSize.y)), ImGuiCond_FirstUseEver);

	// たたまれている時はfalseになるので中身を呼ばない
	if (ImGui::Begin(_name.c_str())) _content();
	ImGui::End(); // Beginの結果に関係なく必ず閉じる
}

void DebugUISystem::ArrangeWindows(const std::string& _name, const std::vector<DebugUIWindowArea>& _areas, const Vector2Int& _size)
{
	if (!CanShowItem(_name) || _areas.empty()) return;
	for (const DebugUIWindowArea& area : _areas)
	{
		// 1度でも出したWindowと 前の起動で並びを記録したWindowは動かさない
		if (ImGui::FindWindowByName(area.windowName.c_str()) || ImGui::FindWindowSettingsByID(ImHashStr(area.windowName.c_str()))) return;
	}

	// 画面の中央に台を浮かべて 前から順に端を切り取り 最後のWindowが残りを使う
	const ImGuiViewport* viewport{ ImGui::GetMainViewport() };
	const ImVec2 size{ (std::min)(static_cast<float>(_size.x), viewport->WorkSize.x), (std::min)(static_cast<float>(_size.y), viewport->WorkSize.y) };
	const ImGuiID root{ ImGui::DockBuilderAddNode(ImGui::GetID(_name.c_str())) };
	ImGui::DockBuilderSetNodePos(root, ImVec2{ viewport->WorkPos.x + (viewport->WorkSize.x - size.x) * 0.5f, viewport->WorkPos.y + (viewport->WorkSize.y - size.y) * 0.5f });
	ImGui::DockBuilderSetNodeSize(root, size);

	ImGuiID rest{ root };
	for (std::size_t i{ 0 }; i < _areas.size(); i++)
	{
		ImGuiID node{ rest };
		if (i + 1 < _areas.size()) ImGui::DockBuilderSplitNode(rest, _areas[i].side == DebugUISide::Left ? ImGuiDir_Left : ImGuiDir_Up, _areas[i].ratio, &node, &rest);
		ImGui::DockBuilderDockWindow(_areas[i].windowName.c_str(), node);
	}
	ImGui::DockBuilderFinish(root);
}

void DebugUISystem::Text(const std::string& _text)
{
	if (!isFrameStarted || !isVisible) return;
	ImGui::TextUnformatted(_text.c_str()); // 文字の中の%を書式として読ませない
}

void DebugUISystem::Text(const std::string& _text, const Vector4& _color, bool _isWrapped)
{
	if (!isFrameStarted || !isVisible) return;
	ImGui::PushTextWrapPos(_isWrapped ? 0.0f : -1.0f); // 0はWindowの右端で折り返し 負の値は折り返さない
	ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ _color.x, _color.y, _color.z, _color.w });
	ImGui::TextUnformatted(_text.c_str());
	ImGui::PopStyleColor();
	ImGui::PopTextWrapPos();
}

bool DebugUISystem::Button(const std::string& _name)
{
	return CanShowItem(_name) && ImGui::Button(_name.c_str());
}

bool DebugUISystem::Toggle(const std::string& _name, bool& _value)
{
	if (!CanShowItem(_name)) return false;

	// 押した時に値が変わるので 色を戻すかは押す前の値で決める
	const bool isColored{ _value };
	if (isColored) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
	const bool isPressed{ ImGui::Button(_name.c_str()) };
	if (isColored) ImGui::PopStyleColor();
	if (isPressed) _value = !_value;
	return isPressed;
}

void DebugUISystem::MenuButton(const std::string& _name, const std::function<void()>& _content)
{
	if (!CanShowItem(_name) || !_content) return;

	if (ImGui::Button(_name.c_str())) ImGui::OpenPopup(_name.c_str());
	if (!ImGui::BeginPopup(_name.c_str())) return;
	_content();
	ImGui::EndPopup(); // BeginPopupがtrueの時だけ閉じる
}

void DebugUISystem::Menu(const std::string& _name, const std::function<void()>& _content)
{
	if (!CanShowItem(_name) || !_content) return;

	if (!ImGui::BeginMenu(_name.c_str())) return;
	_content();
	ImGui::EndMenu(); // BeginMenuがtrueの時だけ閉じる
}

bool DebugUISystem::MenuItem(const std::string& _name)
{
	return CanShowItem(_name) && ImGui::MenuItem(_name.c_str());
}

bool DebugUISystem::Confirm(const std::string& _name, const std::string& _message, bool& _isRequested)
{
	if (!CanShowItem(_name)) return false;

	if (_isRequested) ImGui::OpenPopup(_name.c_str());
	_isRequested = false;
	if (!ImGui::BeginPopupModal(_name.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return false;

	ImGui::TextUnformatted(_message.c_str());
	const bool isAccepted{ ImGui::Button("実行") };
	ImGui::SameLine();
	const bool isCanceled{ ImGui::Button("やめる") };
	if (isAccepted || isCanceled) ImGui::CloseCurrentPopup();
	ImGui::EndPopup();
	return isAccepted;
}

bool DebugUISystem::Edit(const std::string& _name, int& _value)
{
	return CanShowItem(_name) && ImGui::DragInt(BeginField(_name).c_str(), &_value);
}

bool DebugUISystem::Edit(const std::string& _name, float& _value)
{
	return CanShowItem(_name) && ImGui::DragFloat(BeginField(_name).c_str(), &_value, DEBUG_UI_EDIT_FLOAT_SPEED);
}

bool DebugUISystem::Edit(const std::string& _name, bool& _value)
{
	return CanShowItem(_name) && ImGui::Checkbox(BeginField(_name).c_str(), &_value);
}

bool DebugUISystem::Edit(const std::string& _name, std::string& _value)
{
	if (!CanShowItem(_name)) return false;

	// 容量に終わりの印の1文字を足した大きさを渡す 足りなくなったらResizeTextが広げる
	return ImGui::InputText(BeginField(_name).c_str(), _value.data(), _value.capacity() + 1, ImGuiInputTextFlags_CallbackResize, ResizeText, &_value);
}

bool DebugUISystem::Edit(const std::string& _name, long& _value)
{
	return CanShowItem(_name) && ImGui::DragScalar(BeginField(_name).c_str(), ImGuiDataType_S32, &_value);
}

bool DebugUISystem::Edit(const std::string& _name, double& _value)
{
	return CanShowItem(_name) && ImGui::DragScalar(BeginField(_name).c_str(), ImGuiDataType_Double, &_value, DEBUG_UI_EDIT_FLOAT_SPEED);
}

bool DebugUISystem::Edit(const std::string& _name, char& _value)
{
	if (!CanShowItem(_name)) return false;

	// 1文字と終わりの印の置き場へ写してから渡す
	char text[DEBUG_UI_CHAR_BUFFER_SIZE]{ _value, '\0' };
	if (!ImGui::InputText(BeginField(_name).c_str(), text, DEBUG_UI_CHAR_BUFFER_SIZE)) return false;

	// 消されて空になった時は元の値を残す
	if (text[0] == '\0') return false;
	_value = text[0];
	return true;
}

bool DebugUISystem::Edit(const std::string& _name, Vector2& _value)
{
	if (!CanShowItem(_name)) return false;

	// ImGUIはfloatの並びを受け取るのでfloat配列にしてから渡す
	float values[2]{ _value.x, _value.y };
	if (!ImGui::DragFloat2(BeginField(_name).c_str(), values, DEBUG_UI_EDIT_FLOAT_SPEED)) return false;
	_value.x = values[0];
	_value.y = values[1];
	return true;
}

bool DebugUISystem::Edit(const std::string& _name, Vector3& _value)
{
	if (!CanShowItem(_name)) return false;

	// ImGUIはfloatの並びを受け取るのでfloat配列にしてから渡す
	float values[3]{ _value.x, _value.y, _value.z };
	if (!ImGui::DragFloat3(BeginField(_name).c_str(), values, DEBUG_UI_EDIT_FLOAT_SPEED)) return false;
	_value.x = values[0];
	_value.y = values[1];
	_value.z = values[2];
	return true;
}

bool DebugUISystem::Edit(const std::string& _name, Vector4& _value)
{
	if (!CanShowItem(_name)) return false;

	// ImGUIはfloatの並びを受け取るのでfloat配列にしてから渡す
	float values[4]{ _value.x, _value.y, _value.z, _value.w };
	if (!ImGui::DragFloat4(BeginField(_name).c_str(), values, DEBUG_UI_EDIT_FLOAT_SPEED)) return false;
	_value.x = values[0];
	_value.y = values[1];
	_value.z = values[2];
	_value.w = values[3];
	return true;
}

bool DebugUISystem::Edit(const std::string& _name, Transform& _transform)
{
	if (!CanShowItem(_name) || !ImGui::TreeNode(_name.c_str())) return false;

	// メンバを直接書かずSetを通す 行列のキャッシュを作り直させるため
	bool isChanged{ false };
	Vector3 position{ _transform.GetPosition() };
	if (Edit("位置", position))
	{
		_transform.SetPosition(position);
		isChanged = true;
	}

	// 回転は読みやすい度で出して 変わった時だけ四元数へ戻す
	const Vector3 radians{ _transform.GetRotation().ToEuler() };
	Vector3 degrees{ radians.x * Math::RAD_TO_DEG, radians.y * Math::RAD_TO_DEG, radians.z * Math::RAD_TO_DEG };
	if (Edit("回転", degrees))
	{
		_transform.SetRotation(Quaternion::FromEuler(degrees.x * Math::DEG_TO_RAD, degrees.y * Math::DEG_TO_RAD, degrees.z * Math::DEG_TO_RAD));
		isChanged = true;
	}

	Vector3 scale{ _transform.GetScale() };
	if (Edit("拡縮", scale))
	{
		_transform.SetScale(scale);
		isChanged = true;
	}

	ImGui::TreePop();
	return isChanged;
}

bool DebugUISystem::Edit(const std::string& _name, Curve& _curve)
{
	return CanShowItem(_name) && curveEditor.Edit(BeginField(_name), _curve);
}

bool DebugUISystem::Edit(const std::string& _name, int& _value, int _min, int _max)
{
	return CanShowItem(_name) && ImGui::DragInt(BeginField(_name).c_str(), &_value, 1.0f, _min, _max, "%d", ImGuiSliderFlags_AlwaysClamp);
}

bool DebugUISystem::Edit(const std::string& _name, float& _value, float _min, float _max)
{
	return CanShowItem(_name) && ImGui::DragFloat(BeginField(_name).c_str(), &_value, DEBUG_UI_EDIT_FLOAT_SPEED, _min, _max, "%.3f", ImGuiSliderFlags_AlwaysClamp);
}

bool DebugUISystem::Slider(const std::string& _name, float& _value, float _min, float _max)
{
	return CanShowItem(_name) && ImGui::SliderFloat(BeginField(_name).c_str(), &_value, _min, _max, "%.1f", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
}

bool DebugUISystem::EditColor(const std::string& _name, Vector4& _color)
{
	if (!CanShowItem(_name)) return false;

	float values[4]{ _color.x, _color.y, _color.z, _color.w };
	if (!ImGui::ColorEdit4(BeginField(_name).c_str(), values)) return false;
	_color.x = values[0];
	_color.y = values[1];
	_color.z = values[2];
	_color.w = values[3];
	return true;
}

bool DebugUISystem::Select(const std::string& _name, int& _index, const std::vector<std::string>& _items)
{
	if (!CanShowItem(_name) || _items.empty()) return false;

	// 範囲の外の番号では今の選択を空で出す
	const bool isValid{ _index >= 0 && _index < static_cast<int>(_items.size()) };
	if (!ImGui::BeginCombo(BeginField(_name).c_str(), isValid ? _items[_index].c_str() : "")) return false;

	bool isChanged{ false };
	for (int i = 0; i < static_cast<int>(_items.size()); i++)
	{
		// 同じ文字の選択肢があっても見分けられるように番号を印にする
		ImGui::PushID(i);
		if (ImGui::Selectable(_items[i].c_str(), i == _index) && i != _index)
		{
			_index = i;
			isChanged = true;
		}
		ImGui::PopID();
	}
	ImGui::EndCombo(); // BeginComboがtrueの時だけ閉じる
	return isChanged;
}

bool DebugUISystem::SelectImage(const std::string& _name, int& _index, const std::vector<DebugUIImageItem>& _items)
{
	if (!CanShowItem(_name) || _items.empty()) return false;

	// 今選んでいる画像を選ぶ欄の左に出す 範囲の外の番号では枠だけになる
	const bool isValid{ _index >= 0 && _index < static_cast<int>(_items.size()) };
	const DebugUIImageItem current{ isValid ? _items[_index] : DebugUIImageItem{} };
	const std::string fieldName{ BeginField(_name) };
	AddThumbnail(current, DEBUG_UI_THUMBNAIL_SIZE);
	if (current.srv.ptr != 0 && ImGui::IsItemHovered() && ImGui::BeginTooltip())
	{
		AddThumbnail(current, DEBUG_UI_THUMBNAIL_LARGE_SIZE);
		ImGui::EndTooltip();
	}
	ImGui::SameLine();
	if (isLabelLeft) ImGui::SetNextItemWidth(-FLT_MIN); // 幅の指定は画像を出した時に使われて消えるのでもう一度決める
	if (!ImGui::BeginCombo(fieldName.c_str(), current.name.c_str(), ImGuiComboFlags_HeightLarge)) return false;

	bool isChanged{ false };
	for (int i{ 0 }; i < static_cast<int>(_items.size()); i++)
	{
		// 行全体を押せるようにして その上に画像と名前を重ねる
		ImGui::PushID(i);
		const ImVec2 start{ ImGui::GetCursorPos() };
		if (ImGui::Selectable("##item", i == _index, ImGuiSelectableFlags_AllowOverlap, ImVec2(0.0f, DEBUG_UI_THUMBNAIL_SIZE)) && i != _index)
		{
			_index = i;
			isChanged = true;
		}
		ImGui::SetCursorPos(start);
		AddThumbnail(_items[i], DEBUG_UI_THUMBNAIL_SIZE);
		ImGui::SameLine();
		ImGui::SetCursorPosY(start.y + (DEBUG_UI_THUMBNAIL_SIZE - ImGui::GetTextLineHeight()) * 0.5f); // 名前を行の高さの真ん中へ置く
		ImGui::TextUnformatted(_items[i].name.c_str()); // 次の行は画像の高さの下から始まる
		ImGui::PopID();
	}
	ImGui::EndCombo(); // BeginComboがtrueの時だけ閉じる
	return isChanged;
}

void DebugUISystem::Tree(const std::string& _name, const std::function<void()>& _content)
{
	if (!CanShowItem(_name) || !_content) return;

	// 開いている時だけtrueになる 閉じるのもtrueの時だけ
	if (!ImGui::TreeNode(_name.c_str())) return;
	_content();
	ImGui::TreePop();
}

bool DebugUISystem::SelectTree(const std::string& _name, bool _isSelected, const std::function<void()>& _menu, const std::function<void()>& _content)
{
	if (!CanShowItem(_name)) return false;

	// 三角を押した時だけ開閉して それ以外の場所は選ぶのに使う 子が無い行は三角を出さない
	ImGuiTreeNodeFlags flags{ ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_SpanAvailWidth };
	if (_isSelected) flags |= ImGuiTreeNodeFlags_Selected;
	if (!_content) flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
	const bool isOpen{ ImGui::TreeNodeEx(_name.c_str(), flags) };

	// 右クリックでも選ぶ メニューの操作がどの行の物か見えるようにする
	const bool isLeftClicked{ ImGui::IsItemClicked(ImGuiMouseButton_Left) && !ImGui::IsItemToggledOpen() };
	const bool isRightClicked{ ImGui::IsItemClicked(ImGuiMouseButton_Right) };
	if (_menu && ImGui::BeginPopupContextItem())
	{
		_menu();
		ImGui::EndPopup();
	}
	if (isOpen && _content)
	{
		_content();
		ImGui::TreePop();
	}
	return isLeftClicked || isRightClicked;
}

bool DebugUISystem::DragItem(const std::string& _group, int _id, int& _outDropped)
{
	if (!CanShowItem(_group)) return false;

	// 掴んだ物の番号を運ぶ GetIDは今いる木の行でも変わるので 他の行の下からは受け取らない
	const std::string type{ std::to_string(ImGui::GetID(_group.c_str())) };
	if (ImGui::BeginDragDropSource())
	{
		ImGui::SetDragDropPayload(type.c_str(), &_id, sizeof(_id));
		ImGui::EndDragDropSource();
	}
	if (!ImGui::BeginDragDropTarget()) return false;
	const ImGuiPayload* payload{ ImGui::AcceptDragDropPayload(type.c_str()) };
	if (payload) _outDropped = *static_cast<const int*>(payload->Data);
	ImGui::EndDragDropTarget();
	return payload != nullptr;
}

void DebugUISystem::Foldout(const std::string& _name, const std::function<void()>& _content)
{
	if (!CanShowItem(_name) || !_content) return;

	if (!ImGui::CollapsingHeader(_name.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) return;
	ImGui::PushID(_name.c_str()); // 他の見出しの中に同じ名前の欄があっても別の欄として動かす
	_content();
	ImGui::PopID();
}

void DebugUISystem::LabelLeft(const std::function<void()>& _content)
{
	if (!_content) return;
	isLabelLeft = true;
	_content();
	isLabelLeft = false;
}

void DebugUISystem::PlotLines(const std::string& _name, const float* _values, int _count, int _offset, const Vector4& _color)
{
	if (!CanShowItem(_name) || !_values) return;

	// 下の端を0にして小さな揺れが大きく見えないようにする 負の値があればそこまで下げる
	const float minimum{ _count > 0 ? (std::min)(0.0f, *std::min_element(_values, _values + _count)) : 0.0f };
	ImGui::PushID(_name.c_str());
	ImGui::PushStyleColor(ImGuiCol_PlotLines, ImVec4{ _color.x, _color.y, _color.z, _color.w });
	ImGui::PlotLines("##plot", _values, _count, _offset, nullptr, minimum, FLT_MAX, { -1.0f, DEBUG_UI_PLOT_HEIGHT }); // 幅はWindowの右端まで
	ImGui::PopStyleColor();
	ImGui::PopID();
}

bool DebugUISystem::Image(D3D12_GPU_DESCRIPTOR_HANDLE _srv, const Vector2Int& _imageSize)
{
	if (!isFrameStarted || !isVisible || _srv.ptr == 0 || _imageSize.x <= 0 || _imageSize.y <= 0) return false;

	const ImVec2 available{ ImGui::GetContentRegionAvail() };
	if (available.x < 1.0f || available.y < 1.0f) return false;

	// 縦横比を保ったまま収まる大きさにして中央へ置く
	const float scale{ (std::min)(available.x / static_cast<float>(_imageSize.x), available.y / static_cast<float>(_imageSize.y)) };
	const ImVec2 size{ static_cast<float>(_imageSize.x) * scale, static_cast<float>(_imageSize.y) * scale };
	const ImVec2 start{ ImGui::GetCursorScreenPos() };
	ImGui::SetCursorScreenPos(ImVec2(start.x + (available.x - size.x) * 0.5f, start.y + (available.y - size.y) * 0.5f));
	ImGui::Image(static_cast<ImTextureID>(_srv.ptr), size);
	return true;
}

void DebugUISystem::SameLine()
{
	if (!isFrameStarted || !isVisible) return;
	ImGui::SameLine();
}

void DebugUISystem::Separator()
{
	if (!isFrameStarted || !isVisible) return;
	ImGui::Separator();
}

void DebugUISystem::Table(const std::string& _name, const std::vector<std::string>& _columns, int _rowCount, const std::function<void(int _row)>& _content, float _height, bool _isFollowingBottom)
{
	if (!CanShowItem(_name) || _columns.empty() || !_content) return;

	// 高さが0なら行の数だけ伸ばし それ以外は表の中でスクロールさせる 列の幅は見えている中身に毎フレーム合わせる
	const bool isScrolling{ _height != 0.0f };
	const ImGuiTableFlags flags{ ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit | (isScrolling ? ImGuiTableFlags_ScrollY : 0) };
	if (!ImGui::BeginTable(_name.c_str(), static_cast<int>(_columns.size()), flags, ImVec2(0.0f, _height))) return;

	if (isScrolling) ImGui::TableSetupScrollFreeze(0, 1); // 見出しの行は動かさない
	for (std::size_t i{ 0 }; i < _columns.size(); i++)
	{
		// 左側の列は幅を合わせて最後の幅だけフルでとる
		ImGui::TableSetupColumn(_columns[i].c_str(), i + 1 == _columns.size() ? ImGuiTableColumnFlags_WidthStretch : ImGuiTableColumnFlags_WidthFixed);
	}
	ImGui::TableHeadersRow();

	// 行が多くても見えている分だけ呼ぶ
	ImGuiListClipper clipper{};
	clipper.Begin(_rowCount);
	while (clipper.Step())
	{
		for (int i{ clipper.DisplayStart }; i < clipper.DisplayEnd; i++)
		{
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			ImGui::PushID(i);
			_content(i);
			ImGui::PopID();
		}
	}

	// 一番下を見ている時だけ新しい行へついて行く 上を読んでいる時は動かさない
	if (isScrolling && _isFollowingBottom && ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) ImGui::SetScrollHereY(1.0f);
	ImGui::EndTable();
}

void DebugUISystem::NextColumn()
{
	if (!isFrameStarted || !isVisible) return;
	ImGui::TableNextColumn();
}

bool DebugUISystem::SelectRow(const std::string& _name, bool _isSelected)
{
	return CanShowItem(_name) && ImGui::Selectable(_name.c_str(), _isSelected, ImGuiSelectableFlags_SpanAllColumns);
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

bool DebugUISystem::CanShowItem(const std::string& _name) const
{
	// 名前はImGUIが部品を見分けるしるしにも使うので空では出さない
	return isFrameStarted && isVisible && !_name.empty();
}

std::string DebugUISystem::BeginField(const std::string& _name) const
{
	if (!isLabelLeft) return _name;

	// 欄の始まりをWindowの幅の割合でそろえる 名前が長い時は名前の右から始める
	const float labelEnd{ ImGui::GetCursorPosX() + ImGui::CalcTextSize(_name.c_str(), nullptr, true).x + ImGui::GetStyle().ItemSpacing.x };
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted(_name.c_str(), ImGui::FindRenderedTextEnd(_name.c_str())); // ##の後ろは出さない
	ImGui::SameLine((std::max)(ImGui::GetWindowWidth() * DEBUG_UI_LABEL_WIDTH_RATE, labelEnd));
	ImGui::SetNextItemWidth(-FLT_MIN); // 負の値は右端までの残り全部
	return "##" + _name; // ##の後ろは画面に出ないが 欄を見分けるしるしには使われる
}
