#pragma once
#include <cstdint>
#include <cstddef>
#include <array>

// どのパスでカウントするかを分ける
enum class GraphicsPass : std::uint8_t
{
	BackgroundSprite,
	Shadow,
	OpaqueModel,
	Primitive3D,
	BlendModel,
	ForegroundSprite,
	Shape2D,
	DebugPreview,
	PostEffect,
	Terrain,
	VFXMesh, // ワールド空間のVFXメッシュ(板・帯)
	Compute, // ComputeShaderの実行(描画ではないが時間と回数を同じ仕組みで計測する)
	GBuffer, // Deferred用の材質と法線の書き込み
	DeferredLighting, // GBufferと深度を読む画面単位のライティング
	Bloom, // 明るい所から周りへ光をにじませる処理(PostEffectの時間にも含まれる)
	Count
};

// 完成した1フレーム分の描画統計
struct GraphicsFrameMetrics
{
	std::uint64_t drawCallCount{ 0 }; // 合計のドローコール
	std::array<std::uint64_t, static_cast<std::size_t>(GraphicsPass::Count)> passDrawCallCount{}; // パスごとのドローカウント
};

// GPU計測1項目の完成値
struct GraphicsGPUTimingValue
{
	double milliseconds{ 0.0 };
	bool valid{ false };
};

// 完成したGPU計測結果
struct GraphicsGPUTimingFrame
{
	// GPUフレーム全体
	GraphicsGPUTimingValue total{};

	// RenderPassごとのGPU時間
	std::array<GraphicsGPUTimingValue, static_cast<std::size_t>(GraphicsPass::Count)> passes{};
};

// Graphcis内部だけが書き込み、外部は完成値だけ読む名前空間
namespace GraphicsMetrics
{
	void BeginFrame();
	void EndFrame();

	// 実際にDraw命令を1回発行するときに呼ぶ
	void RecordDrawCall(GraphicsPass _pass);

	// ComputeのDispatch命令を1回発行するときに呼ぶ(全体のドローコールには数えない)
	void RecordDispatch();

	// 完成済みの前フレーム値を取得する
	const GraphicsFrameMetrics& GetLastFrame();
}
