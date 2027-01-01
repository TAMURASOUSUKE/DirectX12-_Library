#pragma once
#include <windows.h>
#include <cstdint>
#include <vector>
#include <d3d12.h>
#include <functional>

struct ComputeDispatchRequest;
struct GraphicsFrameMetrics;
struct GraphicsGPUTimingFrame;
struct PostEffectParam;
class GraphicsGPUTimingSystem;
struct ModelRenderParam;
class RenderDebugSystem;
class ShaderReloadSystem;
class VFXPlaySystem;
enum class GraphicsPass : std::uint8_t;

// グラフィックに関する関数のInitialize等ユーザーに提供しない部分をまとめた関数
namespace GfxInternal
{
	// 初期化(ウィンドウのタイトルと幅と高さを設定)
	bool Initialize(HWND _hwnd,  int _clientWidth, int _clientHeight, int _virtualWidth, int _virtualHeight);
	// フレームの開始処理
	void BeginFrame();
	// フレームの終了処理
	void EndFrame();
	// 終了処理
	void Finish();

	// 次フレームの開始前に適用する画面サイズを予約する
	void RequestResize(int _width, int _height);

	// 画面の一番上へ描く処理を登録する 毎フレームの描画の最後に呼ばれる
	void SetOnOverlayDraw(std::function<void()> _func);

	// ゲーム最後の描き先を変える 空を渡すとバックバッファに描く
	void SetFinalOutput(D3D12_CPU_DESCRIPTOR_HANDLE _rtv);

	// リソースのUploadを記録する
	void RecordUpload();

	// GPU待機を行う 待機が完了したらtrue
	bool WaitForGPU();

	// 完成済みの前フレーム描画統計を取得する
	const GraphicsFrameMetrics& GetLastFrameMetrics();
	// 完成済みのGPU時間計測結果を取得する
	const GraphicsGPUTimingFrame& GetLastGPUTimingFrame();
	// VFXの再生管理がこのフレームに積んだCompute実行要求を取得する
	const std::vector<ComputeDispatchRequest>& GetVFXDispatchRequests();

	// 指定PassのGPU時間計測を開始する(Gfx以外のFacadeの計測をTSLibが仲介するために公開する)
	bool BeginGPUTimingPass(GraphicsPass _pass);
	// Beginに成功したPassのGPU時間計測を終了する
	void EndGPUTimingPass(GraphicsPass _pass, bool _isStarted);
	// 前フレームのVFXメッシュ描画の記録にかかったCPU時間(ミリ秒)を取得する
	double GetLastVFXFlushCpuMilliseconds();

	// 開発用の画面へ渡すために実体を返す
	RenderDebugSystem& GetRenderDebugSystem();
	// 演出の層が再生枠を使えるように再生管理の実体を返す
	VFXPlaySystem& GetVFXPlaySystem();
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	// Computeの命令ごとの時間も同じ仕組みで測れるように実体を返す
	GraphicsGPUTimingSystem& GetGPUTimingSystem();
	// ComputeのShaderも同じ仕組みで読み直せるように実体を返す
	ShaderReloadSystem& GetShaderReloadSystem();
	// 演出の後ろを1色で塗って 背景の明るさごとの見え方を確かめる 値はHDRの範囲を収める前のrgbで aが0なら塗らない
	void SetVFXBackground(const Vector4& _color);
#endif
	// Paramへ登録するために後処理の値の実体を返す
	PostEffectParam& GetPostEffectParam();
	// Paramへ登録するためにモデル描画の値の実体を返す
	ModelRenderParam& GetModelRenderParam();
}
