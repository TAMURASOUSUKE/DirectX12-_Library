#pragma once
#include <d3d12.h>
#include <array>
#include <cstddef>
#include <vector>
#include "BloomSystem.h"
#include "GraphicsInternalType.h"
#include "GraphicsType.h"
#include "PostEffectParam.h"
#include "../Core/Handle/MaterialHandle.h"

// ポインタや参照で受け取るだけなので前方宣言
class GraphicsGPUTimingSystem;
class GraphicsSystem;
class RingConstantBuffer;
class ShaderSystem;

// 画面全体へ1回掛ける後処理
struct PostEffectPass
{
	ID3D12PipelineState* sceneColorPipeline{ nullptr }; // 途中の画像へ書くPSO
	ID3D12PipelineState* finalOutputPipeline{ nullptr }; // 最後の描き先へ書くPSO
	MaterialParameterSet parameters{}; // 登録された時点のパラメータ
	MaterialResourceSet resources{}; // ユーザーが追加で渡すテクスチャ
};

// 画面全体への後処理を順番に掛けて、最後の描き先へ出すクラス
class PostEffectSystem
{
public:
	PostEffectSystem() = default;
	~PostEffectSystem() = default;

	// コピー代入禁止
	PostEffectSystem(const PostEffectSystem& _other) = delete;
	PostEffectSystem& operator=(const PostEffectSystem& _other) = delete;

	// 依存先を受け取り、内蔵のToneMappingとBloomを準備する
	bool Setup(const ShaderSystem* _shaderSystem, const GraphicsSystem* _graphicsSystem, RingConstantBuffer* _parameterRingCBV, ID3D12Resource* _zeroParameterBuffer, GraphicsGPUTimingSystem* _gpuTimingSystem);
	// 終了処理
	void Shutdown();
	// フレームの頭で呼ぶ 前のフレームに登録された効果を空にする
	void Reset();

	// このフレームで掛ける効果を登録する 同じタイミングの中では登録した順に掛かる
	bool Register(MaterialHandle _material, PostEffectTiming _timing);
	// 露出を段で設定する 1段上げると明るさが2倍 次に設定するまで残る
	void SetExposure(float _exposure);
	// 今の露出を段で返す
	float GetExposure() const { return param.exposure; }
	// Bloomの設定を変える 次に設定するまで残る
	void SetBloom(const BloomDesc& _desc);
	// 今のBloomの設定を返す
	BloomDesc GetBloom() const;
	// 色調補正の設定を変える 次に設定するまで残る
	void SetColorGrading(const ColorGradingDesc& _desc);
	// 今の色調補正の設定を返す
	ColorGradingDesc GetColorGrading() const;
	// Paramへ登録するために値の実体を返す
	PostEffectParam& GetParam() { return param; }
	// 登録された効果とToneMappingを掛けて最後の描き先へ出す
	bool Render(ID3D12GraphicsCommandList* _cmd, D3D12_CPU_DESCRIPTOR_HANDLE _finalOutput);

private:
	// 今の値をBloomとToneMappingのShaderへ渡す形にまとめる
	void ApplyParam();
	// 掛ける順番に並べる ToneMappingの前 ToneMapping ToneMappingの後
	void CollectPasses();
	// 2枚の画像を交互に使いながら、並べた効果を順番に掛ける
	void RunPasses(ID3D12GraphicsCommandList* _cmd, const std::array<const RenderTargetData*, SCENE_COLOR_TARGET_COUNT>& _images, D3D12_CPU_DESCRIPTOR_HANDLE _finalOutput) const;
	// _sourceを読みながら効果を1回掛けて_outputへ書く
	void DrawPass(ID3D12GraphicsCommandList* _cmd, const PostEffectPass& _pass, const RenderTargetData& _source, D3D12_CPU_DESCRIPTOR_HANDLE _output, bool _isFinalOutput) const;
	// 画像を書く状態から読む状態へ変える
	static void BeginRead(ID3D12GraphicsCommandList* _cmd, const RenderTargetData& _image);
	// 画像を読む状態から書く状態へ戻す
	static void EndRead(ID3D12GraphicsCommandList* _cmd, const RenderTargetData& _image);

private:
	// 所有しない依存先
	const ShaderSystem* shaderSystem{ nullptr }; // PSOとRootSignatureをもらう
	const GraphicsSystem* graphicsSystem{ nullptr }; // 交互に使う2枚の画像をもらう
	RingConstantBuffer* parameterRingCBV{ nullptr }; // パラメータをGPUへ送るRing
	ID3D12Resource* zeroParameterBuffer{ nullptr }; // 未設定のスロットへ渡すゼロ埋めCB

	PostEffectPass toneMappingPass{}; // 内蔵のToneMapping
	PostEffectParam param{}; // 露出とBloomと色調補正の今の値 ゲームもParamのWindowもここを書き換える
	BloomSystem bloomSystem{}; // ToneMappingの直前に光をにじませる
	std::vector<PostEffectPass> beforeToneMapping{}; // HDRのまま掛ける効果
	std::vector<PostEffectPass> afterToneMapping{}; // 0～1へ収めた後に掛ける効果
	std::vector<const PostEffectPass*> passes{}; // 掛ける順番に並べたもの
};
