#pragma once
#include <d3d12.h>
#include <array>
#include <cstddef>
#include "GraphicsInternalConstant.h"
#include "GraphicsInternalType.h"
#include "GraphicsType.h"
#include "../Core/Handle/RTHandle.h"

// ポインタや参照で受け取るだけなので前方宣言
class GraphicsGPUTimingSystem;
class RingConstantBuffer;
class ShaderSystem;

// 明るい所から周りへ光をにじませるクラス
// 半分ずつ縮めた画像を、広げながら1つ大きい画像へ足していき、最後にシーンへ足す
class BloomSystem
{
public:
	BloomSystem() = default;
	~BloomSystem() = default;

	// コピー代入禁止
	BloomSystem(const BloomSystem& _other) = delete;
	BloomSystem& operator=(const BloomSystem& _other) = delete;

	// 依存先を受け取り、PSOを準備する
	bool Setup(const ShaderSystem* _shaderSystem, RingConstantBuffer* _parameterRingCBV, GraphicsGPUTimingSystem* _gpuTimingSystem);
	// 終了処理
	void Shutdown();

	// 設定を変える 次に設定するまで残る
	void SetDesc(const BloomDesc& _desc);
	// 今の設定を返す
	const BloomDesc& GetDesc() const { return desc; }

	// シーンの大きさに合わせて縮めた画像を用意する 大きさが同じなら何もしない
	void Prepare(UINT _sceneWidth, UINT _sceneHeight);
	// にじませた光を_sceneへ足す RootSignatureはPostEffect用が設定済みで、_sceneは書く状態で受け取り書く状態で返す
	void Render(ID3D12GraphicsCommandList* _cmd, const RenderTargetData& _scene) const;

private:
	// 縮めた画像を解放待ちへ送る
	void UnloadImages();
	// _sourceを読んで_outputの全体へ描く _strengthは加算する時の強さ
	void Draw(ID3D12GraphicsCommandList* _cmd, ID3D12PipelineState* _pipeline, const RenderTargetData& _source, const RenderTargetData& _output, float _strength) const;

private:
	// 所有しない依存先
	const ShaderSystem* shaderSystem{ nullptr }; // PSOをもらう
	RingConstantBuffer* parameterRingCBV{ nullptr }; // パラメータをGPUへ送るRing
	GraphicsGPUTimingSystem* gpuTimingSystem{ nullptr }; // GPU時間を計測する

	ID3D12PipelineState* prefilterPipeline{ nullptr }; // 半分に縮めながら明るい分だけを取り出す
	ID3D12PipelineState* downsamplePipeline{ nullptr }; // 半分に縮める
	ID3D12PipelineState* upsamplePipeline{ nullptr }; // 広げながら足す

	BloomDesc desc{}; // 今の設定
	std::array<RTHandle, BLOOM_LEVEL_COUNT> images{}; // 0番がシーンの半分 番号が1つ増えるごとに半分になる
	UINT sceneWidth{ 0 }; // 画像を用意した時のシーンの横幅
	UINT sceneHeight{ 0 }; // 画像を用意した時のシーンの縦幅
};
