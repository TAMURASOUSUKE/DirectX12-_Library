#pragma once
#include <vector>

class GraphicsGPUTimingSystem;
class ShaderReloadSystem;
struct ComputeDispatchRequest;

// Computeに関するユーザーから隠蔽するべき機能を作成する
namespace ComputeInternal
{
	// 初期化
	bool Initialize();

	// フレームの開始処理
	void BeginFrame();

	// フレームの終了処理
	void EndFrame();

	// 終了処理
	void Finish();

	// Compute実行要求を登録する
	void RegisterDispatches(const std::vector<ComputeDispatchRequest>& _requests);

#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	// Dispatch1回ごとのGPU時間を測る仕組みを受け取る 実体は描画機能が持つのでTSLibが仲介して渡す
	void SetGPUTimingSystem(GraphicsGPUTimingSystem& _gpuTimingSystem);

	// 書き換えられたHLSLを読み直す仕組みを受け取る 実体は描画機能が持つのでTSLibが仲介して渡す
	void SetShaderReloadSystem(ShaderReloadSystem& _shaderReloadSystem);
#endif
}
