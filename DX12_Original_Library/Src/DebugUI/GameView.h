#pragma once
#include <d3d12.h>
#include "../Graphics/GraphicsInternalType.h"
#include "../Math/TSMath.h"

// ゲーム完成した描画を受け取りGameのwindowへ貼るクラス
class GameView
{
public:
	GameView() = default;
	~GameView() = default;

	// コピー代入禁止
	GameView(const GameView& _other) = delete;
	GameView& operator=(const GameView& _other) = delete;

	// 初期化関数
	bool Setup();
	// 終了関数
	void Shutdown();

	// 画面と大きさが違う時だけテクスチャを作り直す
	bool Resize(const Vector2Int& _size);

	// GameのWindowを出して絵を貼った場所を記録する
	void ShowWindow();
	// 絵を出していない状態に戻す
	void ResetArea();

	// 描き終わった絵をシェーダーで読める状態にする
	void TransitionToShaderResource(ID3D12GraphicsCommandList* _cmd);
	// 次のフレームで描ける状態に戻す
	void TransitionToRenderTarget(ID3D12GraphicsCommandList* _cmd);

	// 絵を受け取れる状態か
	bool IsReady() const { return texture != nullptr; }
	// マウスが絵の上にあるか
	bool IsHovered() const { return isHovered; }
	// 絵を貼った左上の位置
	Vector2Int GetPosition() const { return position; }
	// 絵を貼った大きさ
	Vector2Int GetSize() const { return size; }
	// ゲームの最後の描き先
	D3D12_CPU_DESCRIPTOR_HANDLE GetRTV() const { return rtv.cpu; }

private:
	ComPtr<ID3D12Resource> texture{}; // ゲームの完成した絵
	DescriptorHandle rtv{}; // ゲームが描くためのRTV
	DescriptorHandle srv{}; // ImGuiが読むためのSRV
	Vector2Int textureSize{ Vector2Int::Zero }; // テクスチャの大きさ
	Vector2Int position{ Vector2Int::Zero }; // 絵を貼った左上の位置
	Vector2Int size{ Vector2Int::Zero }; // 絵を貼った大きさ
	bool isHovered{ false }; // マウスが絵の上にあるか
};
