#pragma once
#include <windows.h>
#include <d3d12.h>
#include <wrl/client.h>
#include <cstdint>
#include "../GraphicsInternalType.h"
#include "../RingConstantBuffer.h"
#include "../../Math/TSMath.h"
using Microsoft::WRL::ComPtr;

// ポインタや参照で受け取るだけなので前方宣言
class CameraSystem;
class DebugUISystem;
class GraphicsSystem;
class ShaderSystem;
class ShadowSystem;

// 開発用の画面で見る描画の途中の画像 RenderDebugPS.hlslの番号と同じ順番にする
enum class RenderDebugView : std::uint32_t
{
	BaseColor,
	Metallic,
	Normal,
	Roughness,
	ShadingModelID, // ここまでがGBuffer
	Depth,
	ShadowMap,
	None, // 表示しない
	Count,
};

// 描画の途中の画像を見やすい色で専用のテクスチャへ描き、開発用の画面かゲームの絵の上へ出すクラス
class RenderDebugSystem
{
public:
	RenderDebugSystem() = default;
	~RenderDebugSystem() = default;

	// コピー代入禁止
	RenderDebugSystem(const RenderDebugSystem& _other) = delete;
	RenderDebugSystem& operator=(const RenderDebugSystem& _other) = delete;

	// 初期化 テクスチャは画像を選ぶまで作らない
	bool Setup(const ShaderSystem* _shaderSystem, GraphicsSystem* _graphicsSystem, const ShadowSystem* _shadowSystem, const CameraSystem* _cameraSystem);
	// 終了処理 GPUの待機の後に呼ぶ
	void Shutdown();

	// Windowを出す 照らし方が選び直されたフレームだけ_renderPathを書き換えてtrueを返す
	bool Draw(DebugUISystem& _debugUI, const Vector2Int& _screenSize, RenderPath& _renderPath);

	// このフレームで描く画像があるか
	bool IsRenderNeeded(RenderPath _renderPath) const;
	// 選んだ画像を専用のテクスチャへ描く 全画面の時は最後の描き先へも貼る
	bool Render(ID3D12GraphicsCommandList* _cmd, D3D12_CPU_DESCRIPTOR_HANDLE _finalOutput);

private:
	// 画面と大きさが違う時だけテクスチャを作り直す
	bool Resize(const Vector2Int& _size);
	// 選んだ画像を読める状態にしてSRVを返す 失敗したら空
	D3D12_GPU_DESCRIPTOR_HANDLE PrepareSource(ID3D12GraphicsCommandList* _cmd) const;
	// 選んだ画像を見やすい色に変えて専用のテクスチャへ描く
	bool DrawView(ID3D12GraphicsCommandList* _cmd);
	// 選んだ画像がGBufferの中身か
	bool IsGBufferView() const { return view < RenderDebugView::Depth; }

private:
	// 所有しない依存先
	const ShaderSystem* shaderSystem{ nullptr }; // PSOとRootSignatureをもらう
	GraphicsSystem* graphicsSystem{ nullptr }; // GBufferと深度をもらう
	const ShadowSystem* shadowSystem{ nullptr }; // ShadowMapをもらう
	const CameraSystem* cameraSystem{ nullptr }; // 深度を距離へ戻すためのClip距離をもらう

	ComPtr<ID3D12Resource> texture{}; // 見やすい色に変えた画像 描く時以外はShaderから読める状態にしておく
	DescriptorHandle rtv{}; // 描くためのRTV
	DescriptorHandle uiSRV{}; // ImGuiが読むためのSRV 色変換をしない
	DescriptorHandle fullScreenSRV{}; // 最後の描き先へ貼る時に読むSRV RTVが行う色変換を先に戻す
	RingConstantBuffer ringCBV{}; // Shaderへ渡す値をGPUへ送るRing
	Vector2Int textureSize{ Vector2Int::Zero }; // テクスチャの大きさ

	RenderDebugView view{ RenderDebugView::None }; // 選んだ画像
	float depthDisplayDistance{ 50.0f }; // 深度を白で表示する距離
	bool isFullScreen{ false }; // ゲームの絵の上へ全画面で出すか
	bool isImageShown{ false }; // このフレームでWindowの中に画像を出したか
};
