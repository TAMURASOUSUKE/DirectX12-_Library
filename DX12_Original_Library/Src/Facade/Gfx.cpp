#include <chrono>
#include <cmath>
#include <limits>
#include <utility>
#include <algorithm>
#include <array>
#include <exception>
#include "../External/Common/d3dx12.h"
#include "../External/cgltf.h"
#include "../Debug/DebugLogs.h"
#include "../Graphics/GraphicsMetrics.h"
#include "../Graphics/DrawDebug/RenderDebugSystem.h"
#include "../Graphics/GraphicsDevice.h"
#include "../Graphics/DescriptorManager.h"
#include "../Graphics/ShaderSystem.h"
#include "../Graphics/ShaderReload/ShaderReloadSystem.h"
#include "../Graphics/PipelineFactory.h"
#include "../Graphics/PostEffectSystem.h"
#include "../Graphics/GraphicsResourceManager.h"
#include "../Graphics/GraphicsGPUTimingSystem.h"
#include "../Graphics/SpriteBatch.h"
#include "../Graphics/ShapeBatch.h"
#include "../Graphics/RingConstantBuffer.h"
#include "../Graphics/GPUMarker.h"
#include "../Graphics/ModelRenderSystem.h"
#include "../Graphics/TerrainSystem.h"
#include "../Graphics/ShadowSystem.h"
#include "../Math/TSMath.h"
#include "../Graphics/GraphicsInternalConstant.h"
#include "../Graphics/GraphicsInternalType.h"
#include "../Graphics/InternalResource/DefaultFontData.h"
#include "../Animation/AnimationSystem.h"
#include "../Graphics/Primitive3DSystem.h"
#include "../Graphics/CameraSystem.h"
#include "../Graphics/LightSystem.h"
#include "../Graphics/GraphicsSystem.h"
#include "../Graphics/VFXMeshSystem.h"
#include "../Graphics/VFXPlaySystem.h"
#include "GfxInternal.h" // 外部公開しないもの
#include "Gfx.h" // 外部公開するもの

// 無名名前空間で変数を保持する
namespace {
	D3D12_CPU_DESCRIPTOR_HANDLE currentRTV{}; // 現在OMSetRenderTargetsで設定しているRTV
	ShaderSystem shaderSystem; // Shader読み込みなどを管理するファイル
	ConstantBufferData orthConstantBufferData; // 正射影行列用定数バッファのデータメンバ
	DynamicBuffer zeroMaterialParameterBuffer{}; // パラメータ未設定スロットへバインドするゼロ埋めCB 全スロットで同じGPUアドレス
	RingConstantBuffer userMaterialParameterRingCBV{}; // 外部MaterialのユーザーパラメータをGPUへ送るRing, PostEffectとSpriteで将来共有する
	RingConstantBuffer deferredLightingFrameRingCBV{}; // ライティングPassが使う逆行列とカメラ位置をGPUへ送るRing
	// 全Terrain描画で共有するグリッド
	SpriteBatch fgBatch; // 手前のスプライトバッチ処理
	SpriteBatch bgBatch; // 背景のスプライトバッチ処理
	ShapeBatch shapeBatch; // 基本図形のバッチ処理
	AnimationSystem animSystem; // 3Dモデルのアニメーションシステム
	Primitive3DSystem primitive3DSystem; // 3D基礎図形描画のシステム
	CameraSystem cameraSystem; // カメラ制御システム
	LightSystem lightSystem; // ライト管理システム
	GraphicsSystem graphicsSystem; // Graphics全体のサイズ依存状態を統括
	ModelRenderSystem modelRenderSystem{}; // モデルを描画するためのシステム
	TerrainSystem terrainSystem{}; // テライン描画を行うためのシステム
	ShadowSystem shadowSystem{}; // 平行光源ShadowMapを管理
	VFXMeshSystem vfxMeshSystem{}; // VFXのシステム
	VFXPlaySystem vfxPlaySystem{}; // VFXの再生管理
	RenderDebugSystem renderDebugSystem{}; // 描画の途中の画像を見るためのシステム
	BitmapFont defaultFont; // デフォルト用の文字列
	D3D12_CPU_DESCRIPTOR_HANDLE finalOutputRTV{}; // ゲームの最後の描き先
	std::function<void()> onOverlayDraw{}; // 画面の一番上へ描く処理
	bool isSceneRenderTargetActive{ false }; 	// このフレームでシーンRTを描画先として使用できたか
	PostEffectSystem postEffectSystem{}; // 画面全体への後処理を順番に掛ける
	DirectionalShadowSettings shadowSettings{}; // 最初は固定範囲でShadow Mappingを検証する
	RenderPath renderPath{ RenderPath::Forward }; // 不透明モデルとTerrainの照らし方
	GraphicsGPUTimingSystem gpuTimingSystem; // GPU実行時間を計測するシステム
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	ShaderReloadSystem shaderReloadSystem{}; // 書き換えられたHLSLを動かしたまま読み直すシステム
	Vector4 vfxBackground{}; // 演出の後ろを塗る色 aが0なら塗らない
#endif
	std::vector<VFXVertex> trailVertexScratch{}; // DrawTrail3Dが毎回確保しないための使い回し領域
	double lastVFXFlushCpuMilliseconds{ 0.0 }; // 前フレームのVFXメッシュ描画の記録にかかったCPU時間

	constexpr GraphicsPipelineDesc PIPELINE_TABLE[]{
		// 図形塗りつぶし
		{ .rootSignatureID = RootSigID::Shape, .pipelineID = PipelineID::ShapeFill,
		  .vs = BuiltinShaderID::ShapeVS, .ps = BuiltinShaderID::ShapePS,
		  .layout = InputLayout::Shape, .blend = BlendMode::Alpha, .depth = DepthParam::None,
		  .colorTarget = ColorTargetParam::FinalOutput },
		  // 図形ワイヤー
		{ .rootSignatureID = RootSigID::Shape, .pipelineID = PipelineID::ShapeWire,
		  .vs = BuiltinShaderID::ShapeVS, .ps = BuiltinShaderID::ShapePS,
		  .layout = InputLayout::Shape, .blend = BlendMode::Alpha, .depth = DepthParam::None,
		  .colorTarget = ColorTargetParam::FinalOutput, .topology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE },
		  // 3Dモデル
		{ .rootSignatureID = RootSigID::Model, .pipelineID = PipelineID::Model,
		 .vs = BuiltinShaderID::ModelVS, .ps = BuiltinShaderID::ModelPS,
		 .layout = InputLayout::Model, .blend = BlendMode::Opaque, .depth = DepthParam::ReadWrite,
		 .cullMode = D3D12_CULL_MODE_BACK },
		 // ShadowMapへモデルの深度を書き込む
		{ .rootSignatureID = RootSigID::Model, .pipelineID = PipelineID::ModelShadow,
		 .vs = BuiltinShaderID::ModelShadowVS, .ps = BuiltinShaderID::None, // 深度はラスタライザがSV_POSITIONが生成するので不要
		 .layout = InputLayout::Model, .blend = BlendMode::Opaque, .depth = DepthParam::ShadowWrite,
		 .colorTarget = ColorTargetParam::None, .cullMode = D3D12_CULL_MODE_BACK, // ShadowPassでは色を描画しない
		 .topology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE, .fillMode = D3D12_FILL_MODE_SOLID,
		 // ShadowAcneを抑える初期調整値
		.depthBias = 1000, .depthBiasClamp = 0.0f, .slopeScaledDepthBias = 2.0f
		},
		// 両面描画モデル
	   { .rootSignatureID = RootSigID::Model, .pipelineID = PipelineID::ModelDoubleSided,
		.vs = BuiltinShaderID::ModelVS, .ps = BuiltinShaderID::ModelPS,
		.layout = InputLayout::Model, .blend = BlendMode::Opaque, .depth = DepthParam::ReadWrite,
		.cullMode = D3D12_CULL_MODE_NONE // 両面なのでNONE
	   },
		// ブレンド状態のモデル
		{ .rootSignatureID = RootSigID::Model, .pipelineID = PipelineID::ModelBlend,
		 .vs = BuiltinShaderID::ModelVS, .ps = BuiltinShaderID::ModelPS,
		 .layout = InputLayout::Model, .blend = BlendMode::Alpha, .depth = DepthParam::ReadOnly, // 読むだけ
		 .cullMode = D3D12_CULL_MODE_BACK
		},
		// ブレンド状態のモデルの両面描画
		{ .rootSignatureID = RootSigID::Model, .pipelineID = PipelineID::ModelBlendDoubleSided,
		 .vs = BuiltinShaderID::ModelVS, .ps = BuiltinShaderID::ModelPS,
		 .layout = InputLayout::Model, .blend = BlendMode::Alpha, .depth = DepthParam::ReadOnly,
		 .cullMode = D3D12_CULL_MODE_NONE // 両面なのでNONE
		},
		// テクスチャ 
		{ .rootSignatureID = RootSigID::Texture, .pipelineID = PipelineID::Sprite,
		 .vs = BuiltinShaderID::TextureVS, .ps = BuiltinShaderID::TexturePS,
		 .layout = InputLayout::Sprite, .blend = BlendMode::Alpha, .depth = DepthParam::None },
		// ToneMappingの後の画面へ描くテクスチャ
		{ .rootSignatureID = RootSigID::Texture, .pipelineID = PipelineID::SpriteFinalOutput,
		 .vs = BuiltinShaderID::TextureVS, .ps = BuiltinShaderID::TexturePS,
		 .layout = InputLayout::Sprite, .blend = BlendMode::Alpha, .depth = DepthParam::None,
		 .colorTarget = ColorTargetParam::FinalOutput },
		// Terrain
	  { .rootSignatureID = RootSigID::Terrain, .pipelineID = PipelineID::TerrainWire,
	  .vs = BuiltinShaderID::TerrainVS, .ps = BuiltinShaderID::TerrainPS,
	  .hs = BuiltinShaderID::TerrainHS, .ds = BuiltinShaderID::TerrainDS,
	  .layout = InputLayout::Texture, .blend = BlendMode::Opaque, .depth = DepthParam::ReadWrite, // textureを流用できる
	  .topology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_PATCH, .fillMode = D3D12_FILL_MODE_WIREFRAME },// hsとdsを使うのでパッチ系のpipelineという大分類にする , 分割された三角形を確認できるようにワイヤー
		// PostEffect
		{ .rootSignatureID = RootSigID::PostEffect, .pipelineID = PipelineID::PostEffect,
		 .vs = BuiltinShaderID::PostEffectVS, .ps = BuiltinShaderID::PostEffectPS,
		 .layout = InputLayout::None, .blend = BlendMode::Opaque, // レイアウトはSV_VertexIDから直接作るので頂点入力はない、Blendも完全に画面を置き換えるのでブレンド無し
		 .depth = DepthParam::None, .colorTarget = ColorTargetParam::FinalOutput, .topology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE }, // 2D画像を画面へ貼るだけなので深度は使わない
		// 3DPrimitiveFill
		{ .rootSignatureID = RootSigID::Primitive3D, .pipelineID = PipelineID::Primitive3DFill,
		 .vs = BuiltinShaderID::Primitive3DVS, .ps = BuiltinShaderID::Primitive3DLitPS,
		 .layout = InputLayout::Primitive3D, .blend = BlendMode::Opaque,
		 .depth = DepthParam::ReadWrite, .topology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE,
		 .fillMode = D3D12_FILL_MODE_SOLID },
		// 3DPrimitiveMeshWire
	   { .rootSignatureID = RootSigID::Primitive3D, .pipelineID = PipelineID::Primitive3DMeshWire,
		.vs = BuiltinShaderID::Primitive3DVS, .ps = BuiltinShaderID::Primitive3DLitPS, // テスト用に光を受ける
		.layout = InputLayout::Primitive3D, .blend = BlendMode::Opaque,
		.depth = DepthParam::ReadWrite, .topology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE,
		.fillMode = D3D12_FILL_MODE_WIREFRAME },
		// 3DPrimitiveDebugLine
	   { .rootSignatureID = RootSigID::Primitive3D, .pipelineID = PipelineID::Primitive3DDebugLine,
		.vs = BuiltinShaderID::Primitive3DVS, .ps = BuiltinShaderID::Primitive3DUnlitPS,
		.layout = InputLayout::Primitive3D, .blend = BlendMode::Opaque,
		.depth = DepthParam::ReadOnly, .topology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE,
		.fillMode = D3D12_FILL_MODE_SOLID },
		// モデルをGBufferへ描画
		{ .rootSignatureID = RootSigID::Model, .pipelineID = PipelineID::ModelGBuffer,
		 .vs = BuiltinShaderID::ModelVS, .ps = BuiltinShaderID::ModelGBufferPS,
		 .layout = InputLayout::Model, .blend = BlendMode::Opaque, .depth = DepthParam::ReadWrite,
		 .colorTarget = ColorTargetParam::GBuffer, .cullMode = D3D12_CULL_MODE_BACK },
		// モデルをGBufferへ両面描画
		{ .rootSignatureID = RootSigID::Model, .pipelineID = PipelineID::ModelGBufferDoubleSided,
		 .vs = BuiltinShaderID::ModelVS, .ps = BuiltinShaderID::ModelGBufferPS,
		 .layout = InputLayout::Model, .blend = BlendMode::Opaque, .depth = DepthParam::ReadWrite,
		 .colorTarget = ColorTargetParam::GBuffer, .cullMode = D3D12_CULL_MODE_NONE }, // 両面なのでNONE
		// TerrainをGBufferへ描画
		{ .rootSignatureID = RootSigID::Terrain, .pipelineID = PipelineID::TerrainGBuffer,
		 .vs = BuiltinShaderID::TerrainVS, .ps = BuiltinShaderID::TerrainGBufferPS,
		 .hs = BuiltinShaderID::TerrainHS, .ds = BuiltinShaderID::TerrainGBufferDS, // DSで法線も求める
		 .layout = InputLayout::Texture, .blend = BlendMode::Opaque, .depth = DepthParam::ReadWrite,
		 .colorTarget = ColorTargetParam::GBuffer, .topology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_PATCH,
		 .fillMode = D3D12_FILL_MODE_SOLID }, // 照らした結果を見るため塗りつぶす
		// GBufferと深度を読んで画面全体を照らす
		{ .rootSignatureID = RootSigID::DeferredLighting, .pipelineID = PipelineID::DeferredLighting,
		 .vs = BuiltinShaderID::PostEffectVS, .ps = BuiltinShaderID::DeferredLightingPS,
		 .layout = InputLayout::None, .blend = BlendMode::Additive, .depth = DepthParam::None, // 発光の上へ足す 深度はSRVとして読むので深度テストはしない
		 .topology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE },
		// ToneMapping
		{ .rootSignatureID = RootSigID::PostEffect, .pipelineID = PipelineID::ToneMapping,
		 .vs = BuiltinShaderID::PostEffectVS, .ps = BuiltinShaderID::ToneMappingPS,
		 .layout = InputLayout::None, .blend = BlendMode::Opaque, .depth = DepthParam::None, .colorTarget = ColorTargetParam::FinalOutput,
		 .topology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE },
		// 後にPostEffectが続く時のToneMapping
		{ .rootSignatureID = RootSigID::PostEffect, .pipelineID = PipelineID::ToneMappingSceneColor,
		 .vs = BuiltinShaderID::PostEffectVS, .ps = BuiltinShaderID::ToneMappingPS,
		 .layout = InputLayout::None, .blend = BlendMode::Opaque, .depth = DepthParam::None, .colorTarget = ColorTargetParam::SceneColor,
		 .topology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE },
		// Bloom シーンを縮めながら明るい分だけを取り出す
		{ .rootSignatureID = RootSigID::PostEffect, .pipelineID = PipelineID::BloomPrefilter,
		 .vs = BuiltinShaderID::PostEffectVS, .ps = BuiltinShaderID::BloomPrefilterPS,
		 .layout = InputLayout::None, .blend = BlendMode::Opaque, .depth = DepthParam::None, .colorTarget = ColorTargetParam::SceneColor,
		 .topology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE },
		// Bloom 半分に縮める
		{ .rootSignatureID = RootSigID::PostEffect, .pipelineID = PipelineID::BloomDownsample,
		 .vs = BuiltinShaderID::PostEffectVS, .ps = BuiltinShaderID::BloomDownsamplePS,
		 .layout = InputLayout::None, .blend = BlendMode::Opaque, .depth = DepthParam::None, .colorTarget = ColorTargetParam::SceneColor,
		 .topology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE },
		// Bloom 広げながら1つ大きい画像へ足す
		{ .rootSignatureID = RootSigID::PostEffect, .pipelineID = PipelineID::BloomUpsample,
		 .vs = BuiltinShaderID::PostEffectVS, .ps = BuiltinShaderID::BloomUpsamplePS,
		 .layout = InputLayout::None, .blend = BlendMode::Additive, .depth = DepthParam::None, .colorTarget = ColorTargetParam::SceneColor,
		 .topology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE },
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
		// 描画の途中の画像を見やすい色に変える
		{ .rootSignatureID = RootSigID::PostEffect, .pipelineID = PipelineID::RenderDebug,
		 .vs = BuiltinShaderID::PostEffectVS, .ps = BuiltinShaderID::RenderDebugPS,
		 .layout = InputLayout::None, .blend = BlendMode::Opaque, .depth = DepthParam::None, .colorTarget = ColorTargetParam::FinalOutput,
		 .topology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE },
#endif
	};

	namespace {
		// ゲームの最後の描き先を返す
		D3D12_CPU_DESCRIPTOR_HANDLE GetFinalOutputRTV()
		{
			return finalOutputRTV.ptr != 0 ? finalOutputRTV : GraphicsDevice::Instance().GetCurrentRTV();
		}

		// 指定PassのGPU時間計測を開始する
		bool BeginGPUTimingPass(GraphicsPass _pass)
		{
			ID3D12GraphicsCommandList* commandList{ GraphicsDevice::Instance().GetCommandList() };
			if (!gpuTimingSystem.BeginPass(commandList, _pass))
			{
				DEBUG_LOG("指定されたPassのGPU計測開始に失敗しました\n");
				return false;
			}
			return true;
		}

		// Beginに成功したPassのGPU時間計測を終了する
		void EndGPUTimingPass(GraphicsPass _pass, bool _isStarted)
		{
			if (!_isStarted) return;

			ID3D12GraphicsCommandList* commandList{ GraphicsDevice::Instance().GetCommandList() };
			if (!gpuTimingSystem.EndPass(commandList, _pass))
			{
				DEBUG_LOG_ERROR("GPU Pass計測の終了に失敗しました\n");
			}
		}

		// 指定したアトラスのセル番号からUV範囲を計算する
		bool TryCalculateAtlasUV(const TextureAtlas& _atlas, int _frameIndex, Vector2& _outUVMin, Vector2& _outUVMax)
		{
			// 失敗時に以前の結果が残らないように初期化
			_outUVMax = Vector2::Zero;
			_outUVMin = Vector2::Zero;
			// 無効データなら計算しない
			if (!_atlas.IsValid())
			{
				DEBUG_LOG_ERROR("無効なTextureAtlasが指定されました\n");
				return false;
			}

			// IsValidを通っているのでframeCountは実際に使用できる数
			if (_frameIndex < 0 || _frameIndex >= _atlas.frameCount)
			{
				DEBUG_LOG_ERROR("アトラスのframeIndexは0以上frameCount未満にしてください\n");
				return false;
			}

			// 1次元のセル番号を列と行に変換
			const int column{ _frameIndex % _atlas.columns };
			const int row{ _frameIndex / _atlas.columns };

			// セル一つがテクスチャの何割を占めるか
			const float cellUVWidth{ 1.0f / static_cast<float>(_atlas.columns) };
			const float cellUVHeight{ 1.0f / static_cast<float>(_atlas.rows) };

			// セル左上
			_outUVMin = { column * cellUVWidth, row * cellUVHeight };

			// セル右下
			_outUVMax = { (column + 1) * cellUVWidth, (row + 1) * cellUVHeight };
			return true;
		}

		// UV計算をおこない指定フラグから画像を反転させるなどする
		void ApplySpriteFlip(SpriteFlip _flip, Vector2& _uvMin, Vector2& _uvMax)
		{
			switch (_flip)
			{
			case SpriteFlip::None:
				// そのまま反転なし
				break;
			case SpriteFlip::Horizontal:
				// 水平反転
				std::swap(_uvMin.x, _uvMax.x);
				break;
			case SpriteFlip::Vertical:
				// 垂直反転
				std::swap(_uvMin.y, _uvMax.y);
				break;
			case SpriteFlip::Both:
				// 両方
				std::swap(_uvMin.x, _uvMax.x);
				std::swap(_uvMin.y, _uvMax.y);
				break;
			default:
				break;
			}
		}

		// 3D基礎図形の描画方法を内部の型に変換するヘルパー
		Primitive3DDrawMode ConvertPrimitive3DStyle(Primitive3DStyle _style)
		{
			switch (_style)
			{
			case Primitive3DStyle::Fill:
				return Primitive3DDrawMode::Fill;
			case Primitive3DStyle::MeshWireframe:
				return Primitive3DDrawMode::MeshWireframe;
			case Primitive3DStyle::DebugLine:
				return Primitive3DDrawMode::DebugLine;
			default:
				return Primitive3DDrawMode::Fill;
			}
		}

		// ShadowPassはViewportとDSVを変更するので終了後通常画面状態へ戻す必要がある
		bool BindMainRenderState()
		{
			auto* cmd{ GraphicsDevice::Instance().GetCommandList() };

			if (!cmd || currentRTV.ptr == 0)
			{
				DEBUG_LOG_ERROR("通常描画状態を設定できません\n");
				return false;
			}

			const D3D12_CPU_DESCRIPTOR_HANDLE dsv{ graphicsSystem.GetSceneDepth().GetDSV() };

			// 通常描画では色と深度の両方を使用する
			cmd->OMSetRenderTargets(1, &currentRTV, FALSE, &dsv);

			const Vector2Int screenSize{ graphicsSystem.GetScreenSize() };

			const D3D12_VIEWPORT viewport{ 0.0f, 0.0f, static_cast<float>(screenSize.x), static_cast<float>(screenSize.y), 0.0f, 1.0f };

			const D3D12_RECT scissorRect{ 0, 0, screenSize.x, screenSize.y };

			cmd->RSSetViewports(1, &viewport);
			cmd->RSSetScissorRects(1, &scissorRect);

			return true;
		}

		// ライティングPassで画面全体が共有するデータ
		struct DeferredLightingFrameCB
		{
			Mat4x4 inverseViewProjection{ Mat4x4::Identity }; // 深度からワールド座標へ戻す
			Vector4 cameraPosition{}; // wは未使用
		};
		static_assert(sizeof(DeferredLightingFrameCB) == 80, "DeferredLightingFrameCBのサイズがHLSLと一致しません");

		// 描画先をGBufferの2枚と画面の色へ切り替える ViewportとScissorは通常描画と同じなので変更しない
		bool BindGBufferRenderState()
		{
			auto* cmd{ GraphicsDevice::Instance().GetCommandList() };
			GBuffer& gbuffer{ graphicsSystem.GetGBuffer() };
			if (!gbuffer.TransitionToWrite(cmd)) return false; // ログは関数内で出す
			gbuffer.Clear(cmd); // 何も描かれない所に前のフレームの値を残さない

			const std::array<D3D12_CPU_DESCRIPTOR_HANDLE, GBUFFER_RESOURCE_COUNT> gbufferRTVs{ gbuffer.GetRTVHandles() };
			const std::array<D3D12_CPU_DESCRIPTOR_HANDLE, GBUFFER_RESOURCE_COUNT + 1> rtvs{ gbufferRTVs[0], gbufferRTVs[1], currentRTV }; // 3枚目は発光を書く画面の色
			const D3D12_CPU_DESCRIPTOR_HANDLE dsv{ graphicsSystem.GetSceneDepth().GetDSV() };
			cmd->OMSetRenderTargets(static_cast<UINT>(rtvs.size()), rtvs.data(), FALSE, &dsv);
			return true;
		}

		// GBufferと深度を読んで画面全体を1回だけ照らす GBufferと深度は読める状態にしておくこと
		bool DrawDeferredLighting(D3D12_GPU_VIRTUAL_ADDRESS _shadowFrameAddress, D3D12_GPU_DESCRIPTOR_HANDLE _shadowMapSRV)
		{
			const Vector3 cameraPosition{ cameraSystem.GetCameraPosition() };
			const DeferredLightingFrameCB frameData{ cameraSystem.GetInverseViewProjectionMatrix(),{ cameraPosition.x, cameraPosition.y, cameraPosition.z, 0.0f } };
			const D3D12_GPU_VIRTUAL_ADDRESS frameAddress{ deferredLightingFrameRingCBV.Update(&frameData, static_cast<UINT>(sizeof(frameData))) };
			const D3D12_GPU_VIRTUAL_ADDRESS lightAddress{ lightSystem.GetFrameGPUAddress() };
			if (frameAddress == 0 || lightAddress == 0 || _shadowFrameAddress == 0 || _shadowMapSRV.ptr == 0)
			{
				DEBUG_LOG_ERROR("ライティングPassの共通データ取得に失敗しました\n");
				return false;
			}

			auto* cmd{ GraphicsDevice::Instance().GetCommandList() };
			const std::array<D3D12_GPU_DESCRIPTOR_HANDLE, GBUFFER_RESOURCE_COUNT> gbufferSRVs{ graphicsSystem.GetGBuffer().GetSRVHandles() };
			cmd->SetGraphicsRootSignature(shaderSystem.GetRootSignature(RootSigID::DeferredLighting));
			cmd->SetPipelineState(shaderSystem.GetPipeline(PipelineID::DeferredLighting));
			DescriptorManager::Instance().SetDiscriptor(cmd); // SRVを使うのでDescriptorHeapをセット
			cmd->SetGraphicsRootConstantBufferView(0, frameAddress); // 逆ViewProjectionとカメラ位置(b0)
			cmd->SetGraphicsRootConstantBufferView(1, lightAddress); // シーンライト(b3)
			cmd->SetGraphicsRootConstantBufferView(2, _shadowFrameAddress); // 影の光源ViewProjection(b5)
			cmd->SetGraphicsRootDescriptorTable(3, gbufferSRVs[0]); // BaseColor + Metallic(t0)
			cmd->SetGraphicsRootDescriptorTable(4, gbufferSRVs[1]); // 法線 + Roughness(t1)
			cmd->SetGraphicsRootDescriptorTable(5, _shadowMapSRV); // ShadowMap(t2)
			cmd->SetGraphicsRootDescriptorTable(6, graphicsSystem.GetSceneDepth().GetSRV()); // 深度(t3)
			cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
			GraphicsMetrics::RecordDrawCall(GraphicsPass::DeferredLighting);
			cmd->DrawInstanced(3, 1, 0, 0); // SV_VertexIDから画面全体を覆う三角形を作る
			return true;
		}

#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
		// 演出より前に描いた物を1色で隠す 深度も消すので 見えなくなった地面で演出が欠けない
		void FillVFXBackground()
		{
			auto* cmd{ GraphicsDevice::Instance().GetCommandList() };
			const float color[]{ vfxBackground.x, vfxBackground.y, vfxBackground.z, 1.0f };
			cmd->ClearRenderTargetView(currentRTV, color, 0, nullptr);
			if (!graphicsSystem.GetSceneDepth().Clear(cmd)) DEBUG_LOG_ERROR("演出の背景を塗る時の深度のクリアに失敗しました\n");
		}
#endif

		// GBufferと深度の状態を切り替えながらライティングPassを実行する
		bool ExecuteDeferredLightingPass(D3D12_GPU_VIRTUAL_ADDRESS _shadowFrameAddress, D3D12_GPU_DESCRIPTOR_HANDLE _shadowMapSRV)
		{
			auto* cmd{ GraphicsDevice::Instance().GetCommandList() };
			SceneDepth& sceneDepth{ graphicsSystem.GetSceneDepth() };

			// 描画先に付いたままでは読めないので、GBufferとDSVを外してから遷移する
			cmd->OMSetRenderTargets(1, &currentRTV, FALSE, nullptr);
			bool succeeded{ graphicsSystem.GetGBuffer().TransitionToRead(cmd) && sceneDepth.TransitionToRead(cmd) };
			if (succeeded) succeeded = DrawDeferredLighting(_shadowFrameAddress, _shadowMapSRV);

			// 照らせなかった場合も、後ろのForward描画が深度を使うので必ず書き込める状態へ戻す
			const bool isRestored{ sceneDepth.TransitionToWrite(cmd) && BindMainRenderState() };
			return succeeded && isRestored;
		}

		// Gfx内のメンバの掃除
		void ShutdownGfxOwnedResources()
		{
			renderDebugSystem.Shutdown();
			postEffectSystem.Shutdown();
			shadowSystem.Shutdown();
			modelRenderSystem.Shutdown();
			animSystem.Shutdown();
			graphicsSystem.Shutdown();
			terrainSystem.Shutdown();
			userMaterialParameterRingCBV.Shutdown();
			deferredLightingFrameRingCBV.Shutdown();
			zeroMaterialParameterBuffer = DynamicBuffer{}; // 解放
			// Batchが所有するVB,IBを解放
			fgBatch.Shutdown();
			bgBatch.Shutdown();
			shapeBatch.Shutdown();
			primitive3DSystem.Shutdown();
			lightSystem.Shutdown();
			vfxPlaySystem.Shutdown();
			vfxMeshSystem.Shutdown();


			// 正射影CBを解放する
			if (orthConstantBufferData.cbvHandle.IsValid())
			{
				DescriptorManager::Instance().Free(HeapKind::CBV_SRV_UAV, orthConstantBufferData.cbvHandle);
			}

			orthConstantBufferData = ConstantBufferData{};
			currentRTV = {};
			renderPath = RenderPath::Forward;
		}
	}

	// アニメーション個体が使っているモデルを探す 見つからなければログを出してnullptrを返す
	const ModelData* FindAnimModel(AnimInstanceHandle _handle)
	{
		const AnimInstanceData* animData{ animSystem.Lookup(_handle) };
		if (!animData)
		{
			DEBUG_LOG_ERROR("指定されたAnimHandleが不正です\n");
			return nullptr;
		}

		const ModelData* modelData{ GraphicsResourceManager::Instance().Lookup(animData->modelHandle) };
		if (!modelData) DEBUG_LOG_ERROR("中のModelHandleが不正です\n");
		return modelData;
	}

	// アニメーション番号がモデルの持つ範囲に入っているか 外れていればログを出す
	bool IsValidClipIndex(const ModelData& _modelData, int _clipIndex)
	{
		const bool isValid{ _clipIndex >= 0 && static_cast<std::size_t>(_clipIndex) < _modelData.animations.size() };
		if (!isValid) DEBUG_LOG_ERROR("アニメーション番号{}はモデルの持つ範囲の外です\n", _clipIndex);
		return isValid;
	}
}

// 初期化処理(これを呼ぶだけで初期化処理が済むようにする)
bool GfxInternal::Initialize(HWND _hwnd, int _clientWidth, int _clientHeight, int _virtualWidth, int _virtualHeight)
{
	if (_clientWidth <= 0 || _clientHeight <= 0 || _virtualWidth <= 0 || _virtualHeight <= 0)
	{
		DEBUG_LOG_ERROR("ウィンドウサイズと仮想解像度には0より大きい値を指定してください\n");
		return false;
	}
	GraphicsDevice& graphicsDevice{ GraphicsDevice::Instance() };
	graphicsDevice.Setup(_hwnd, _clientWidth, _clientHeight); // デバイスの初期化
	if (!graphicsDevice.GetDevice())
	{
		DEBUG_LOG_ERROR("デバイスの読み込みに失敗しました\n");
		return false; // デバイス読み込み失敗したらfalse
	}

	const UINT64 timestampFrequency{ graphicsDevice.GetTimestampFrequency() };
	if (!gpuTimingSystem.Initialize(graphicsDevice.GetDevice(), timestampFrequency))
	{
		DEBUG_LOG_ERROR("GPUTimingSystemの初期化に失敗しました\n");
		return false;
	}

	DescriptorManager::Instance().Setup(graphicsDevice.GetDevice()); // ディスクリプタマネージャーをデバイスを使って初期化

	shaderSystem.Setup(graphicsDevice.GetDevice()); // ShaderSystemの初期化

	// 汎用するRootSignatureの作成
	const std::vector<RootSignatureDesc> rootSignatureDescs{ shaderSystem.MakeRootSignatureDescs() };
	for (const RootSignatureDesc& desc : rootSignatureDescs)
	{
		if (!shaderSystem.RegisterBuiltinRootSignature(desc))
		{
			DEBUG_LOG_ERROR("RootSignatureの作成に失敗しました\n");
			return false;
		}
	}

	// rootSignatureをつかってPSOを作成
	for (const GraphicsPipelineDesc& desc : PIPELINE_TABLE)
	{
		if (!shaderSystem.RegisterBuiltinPipeline(desc))
		{
			DEBUG_LOG_ERROR("GraphicsPipelineの作成に失敗しました\n");
			return false;
		}
	}

	// リソース管理ファイルの初期化
	if (!GraphicsResourceManager::Instance().Setup(GraphicsDevice::Instance().GetDevice()))
	{
		DEBUG_LOG_ERROR("GraphicsResourceManagerの初期化に失敗しました\n");
		return false;
	}

	if (!shadowSystem.Setup(GraphicsDevice::Instance().GetDevice(), SHADOW_MAP_RESOLUTION))
	{
		DEBUG_LOG_ERROR("ShadowSystemの初期化に失敗しました\n");
		return false;
	}

	if (!vfxMeshSystem.Setup(shaderSystem.GetRootSignature(RootSigID::VFX)))
	{
		DEBUG_LOG_ERROR("VFXのMeshのシステムの初期化に失敗しました\n");
		return false;
	}

	if (!vfxPlaySystem.Setup(vfxMeshSystem, cameraSystem))
	{
		DEBUG_LOG_ERROR("VFXの再生管理の初期化に失敗しました\n");
		return false;
	}
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	vfxMeshSystem.SetGPUTimingSystem(gpuTimingSystem); // 演出の層ごとの負荷を見るために描画1回ごとの時間を測る
	vfxPlaySystem.SetGPUTimingSystem(gpuTimingSystem); // 測った時間を種類ごとに集める
#endif

	// ピクセル座標からNDC座標へ変換
	const Mat4x4 orthMat{ Mat4x4::MakeOrthGraphic(static_cast<float>(_virtualWidth), static_cast<float>(_virtualHeight)) }; // 変換行列の作成
	orthConstantBufferData = GraphicsResourceManager::Instance().CreateConstantBuffer(&orthMat, sizeof(Mat4x4));

	// カメラ設定
	Camera defaultCamera{};
	defaultCamera.transform.SetPosition({ 0.0f, 1.0f, -3.0f }); // 初期位置
	defaultCamera.transform.SetRotation({ Quaternion::Identity }); // Identityは+Z方向を見る
	const float aspectRatio{ static_cast<float>(_clientWidth) / static_cast<float>(_clientHeight) };
	if (!cameraSystem.Setup(defaultCamera, aspectRatio))
	{
		DEBUG_LOG_ERROR("CameraSystemの初期化に失敗しました\n");
		return false;
	}

	// GraphicsSystemへGraphics全体で共有する依存先とサイズを登録する
	if (!graphicsSystem.Setup(&GraphicsDevice::Instance(), &GraphicsResourceManager::Instance(), &cameraSystem, _clientWidth, _clientHeight, _virtualWidth, _virtualHeight))
	{
		DEBUG_LOG_ERROR("GraphicsSystemの初期化に失敗しました\n");
		return false;
	}

	// ShaderSystemから指定した型のRootSigとPipelineを持ってくる
	if (!terrainSystem.Setup(shaderSystem.GetRootSignature(RootSigID::Terrain), shaderSystem.GetPipeline(PipelineID::TerrainWire), shaderSystem.GetPipeline(PipelineID::TerrainGBuffer)))
	{
		DEBUG_LOG_ERROR("TerrainSystemの初期化に失敗しました\n");
		return false;
	}

	userMaterialParameterRingCBV.Setup(static_cast<UINT>(MAX_MATERIAL_PARAMETER_SIZE), static_cast<UINT>(MAX_MATERIAL_PARAMETER_UPDATE_PER_FRAME));
	if (!deferredLightingFrameRingCBV.Setup(static_cast<UINT>(sizeof(DeferredLightingFrameCB)), 1)) // 1フレームに一回更新なので指定する
	{
		DEBUG_LOG_ERROR("ライティングPass用の定数バッファの作成に失敗しました\n");
		return false;
	}
	if (!renderDebugSystem.Setup(&shaderSystem, &graphicsSystem, &shadowSystem, &cameraSystem))
	{
		DEBUG_LOG_ERROR("RenderDebugSystemの初期化に失敗しました\n");
		return false;
	}

	// ゼロダミーCBの作成(未設定のMaterialパラメータを安全に0として読ませる)
	zeroMaterialParameterBuffer = GraphicsResourceManager::Instance().CreateDynamicBuffer(static_cast<UINT>(MAX_MATERIAL_PARAMETER_SIZE));
	if (!zeroMaterialParameterBuffer.resource || !zeroMaterialParameterBuffer.mappedPtr)
	{
		DEBUG_LOG_ERROR("MaterialParameter用ゼロダミーCBの作成に失敗しました\n");
		return false;
	}
	//CreateDynamicBufferした後の未定義の中身に対して明示的に0クリアを入れる
	std::memset(zeroMaterialParameterBuffer.mappedPtr, 0, MAX_MATERIAL_PARAMETER_SIZE);
	if (!postEffectSystem.Setup(&shaderSystem, &graphicsSystem, &userMaterialParameterRingCBV, zeroMaterialParameterBuffer.resource.Get(), &gpuTimingSystem))
	{
		DEBUG_LOG_ERROR("PostEffectSystemの初期化に失敗しました\n");
		return false;
	}
	if (!lightSystem.Setup())
	{
		DEBUG_LOG_ERROR("LightSystemの初期化にしっぱいしました\n");
		return false;
	}
	animSystem.Setup(); // アニメーションシステムのセットアップ
	if (!modelRenderSystem.Setup(&shaderSystem, &cameraSystem, &lightSystem, &animSystem))
	{
		DEBUG_LOG_ERROR("モデル描画のシステム初期化子に失敗しました\n");
		return false;
	}
	// スプライトバッチ処理初期化
	fgBatch.Setup(shaderSystem.GetRootSignature(RootSigID::Texture), shaderSystem.GetPipeline(PipelineID::SpriteFinalOutput), orthConstantBufferData.resource.Get());
	bgBatch.Setup(shaderSystem.GetRootSignature(RootSigID::Texture), shaderSystem.GetPipeline(PipelineID::Sprite), orthConstantBufferData.resource.Get());
	shapeBatch.Setup(shaderSystem.GetRootSignature(RootSigID::Shape), shaderSystem.GetPipeline(PipelineID::ShapeFill), shaderSystem.GetPipeline(PipelineID::ShapeWire), orthConstantBufferData.resource.Get());
	if (!primitive3DSystem.Setup(shaderSystem.GetRootSignature(RootSigID::Primitive3D), shaderSystem.GetPipeline(PipelineID::Primitive3DFill), shaderSystem.GetPipeline(PipelineID::Primitive3DMeshWire), shaderSystem.GetPipeline(PipelineID::Primitive3DDebugLine)))
	{
		DEBUG_LOG_ERROR("Primitive3DSystemの初期化に失敗しました\n");
		return false;
	}

	// 文字列構造体初期化
	defaultFont.texture = GraphicsResourceManager::Instance().LoadTextureFromMemory(InternalResource::defaultFontPng, InternalResource::defaultFontPngSize, false); // デフォルトフォント
	if (!defaultFont.texture.IsValid())
	{
		DEBUG_LOG_ERROR("内蔵デフォルトフォントの読み込みに失敗しました\n");
	}
	defaultFont.texWidth = 256; // 全体横幅
	defaultFont.texHeight = 384; // 全体縦幅
	defaultFont.cellWidth = 16; // セル幅
	defaultFont.cellHeight = 24; // セル高さ
	defaultFont.cols = 16; // 行の要素数
	defaultFont.firstCode = 0; // CP437配列なので0
	return true;
}

// フレーム開始処理
void GfxInternal::BeginFrame()
{
	GraphicsMetrics::BeginFrame(); // 統計のリセット

	// cmdを開く前の安全なタイミングでサイズ依存リソースを更新
	if (!graphicsSystem.ApplyPendingResize()) DEBUG_LOG_ERROR("予約された画面リサイズ適用に失敗しました\n");

	GraphicsDevice::Instance().BeginFrame(); // フレームの最初の処理
	if (!gpuTimingSystem.BeginFrame(GraphicsDevice::Instance().GetCommandList(), GraphicsDevice::Instance().GetCurrentFrameIndex())) DEBUG_LOG_ERROR("GPUフレーム計測の開始に失敗しました\n");

	// 同じFenceの完了値をリソース解放と転送用Pageへ渡す
	const UINT64 completedFenceValue{ GraphicsDevice::Instance().GetCompletedFenceValue() }; // GPUが完了したところまでのFence値

	if (completedFenceValue == (std::numeric_limits<UINT64>::max)())
	{
		DEBUG_LOG_ERROR("Fence完了値が無効なためリソースと転送用Pageの回収を見送ります\n");
	}
	else
	{
		// Unload済みでGPUも使用し終えたリソースを解放する
		GraphicsResourceManager::Instance().CollectDeferredReleases(completedFenceValue);
		// GPUがコピーに使い終えたPageを再利用可能にする
		GraphicsResourceManager::Instance().CollectCompletedUploads(completedFenceValue);
	}

#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	shaderReloadSystem.Update(); // 描画の登録がPSOの番地を覚える前に入れ替える
#endif

	// batch処理のカウンターリセット
	bgBatch.Reset();
	fgBatch.Reset();
	shapeBatch.Reset();
	primitive3DSystem.Reset();
	// 定数バッファのカウンターリセット
	terrainSystem.Reset();
	userMaterialParameterRingCBV.Reset();
	postEffectSystem.Reset();
	deferredLightingFrameRingCBV.Reset();
	lightSystem.BeginFrame();
	shadowSystem.BeginFrame();
	modelRenderSystem.BeginFrame();
	vfxMeshSystem.Reset();
	vfxPlaySystem.ClearDispatchRequests();

	auto cmdList{ GraphicsDevice::Instance().GetCommandList() }; // コマンドリスト
	RenderTargetData* sceneRT{ GraphicsResourceManager::Instance().Lookup(graphicsSystem.GetSceneRenderTarget()) }; // 内部ハンドルを分解した時のデータ
	isSceneRenderTargetActive = false; // BeginFrameごとに使用状態を決め直す
	if (sceneRT)
	{
		//通常経路としてシーンRTへ描画する
		currentRTV = sceneRT->rtvHandle.cpu;
		isSceneRenderTargetActive = true;
	}
	else
	{
		DEBUG_LOG_ERROR("シーンRTを取得できないので描画できません\n");
		currentRTV = GetFinalOutputRTV(); // 画面クリアとImGUIの描き先に必要なため残す
	}

	// 深度バッファをクリアする
	if (!graphicsSystem.GetSceneDepth().Clear(cmdList)) DEBUG_LOG_ERROR("深度のクリアに失敗しました\n");

	if (!BindMainRenderState())
	{
		DEBUG_LOG_ERROR("メイン描画状態の設定に失敗しました\n");
	}
}

// フレーム終了処理
void GfxInternal::EndFrame()
{
	// 描画先として使用できた場合のみ描画する
	if (isSceneRenderTargetActive)
	{
		// Spritebatch描画
		if (bgBatch.HasPendingDraw())
		{
			const bool gpuTimingStarted{ BeginGPUTimingPass(GraphicsPass::BackgroundSprite) }; // 計測開始
			{
				GPU_MARKER("backGround");
				bgBatch.Flush(userMaterialParameterRingCBV, zeroMaterialParameterBuffer.resource.Get(), GraphicsPass::BackgroundSprite);
			}

			EndGPUTimingPass(GraphicsPass::BackgroundSprite, gpuTimingStarted); // 計測終了
		}

		modelRenderSystem.BuildDrawPackets(); // Packet展開
		D3D12_GPU_VIRTUAL_ADDRESS shadowFrameAddress{};
		const D3D12_GPU_DESCRIPTOR_HANDLE shadowMapSRV{ shadowSystem.GetSRV() };
		// ShadowPass
		{
			const bool gpuTimingStarted{ BeginGPUTimingPass(GraphicsPass::Shadow) }; // 計測開始
			GPU_MARKER("Directional Shadow Pass");
			// 最初はカメラ位置をShadow描画範囲の中心にする後でカメラ前方へずらし、Texel Snappingも追加する
			DirectionalShadowSettings currentSettings{ shadowSettings };

			currentSettings.focusPosition = cameraSystem.GetCameraPosition();
			const DirectionalLight& directionalLight{ lightSystem.GetSceneLight().directional };
			if (!shadowSystem.UpdateDirectionalLightMatrices(directionalLight, currentSettings))
			{
				DEBUG_LOG_ERROR("Shadow用光源行列の更新に失敗しました\n");
			}
			else
			{
				shadowFrameAddress = shadowSystem.GetFrameGPUAddress();
				auto* cmd{ GraphicsDevice::Instance().GetCommandList() };

				if (shadowFrameAddress == 0)
				{
					DEBUG_LOG_ERROR("Shadow用GPUアドレスを取得できません\n");
				}
				else if (shadowSystem.BeginShadowPass(cmd))
				{
					// 失敗してもEndShadowPassは必ず呼びShadowMapを読み取り状態へ戻す
					if (!modelRenderSystem.FlushShadow(shadowFrameAddress)) DEBUG_LOG_ERROR("Shadow Casterの描画に失敗しました\n");
					if (!shadowSystem.EndShadowPass(cmd)) DEBUG_LOG_ERROR("ShadowPassの終了処理に失敗しました\n");
				}
			}

			// ShadowPassが変更したRTV・DSV・Viewport・Scissorを戻す
			if (!BindMainRenderState()) DEBUG_LOG_ERROR("ShadowPass後の通常描画状態の復元に失敗しました\n");
			EndGPUTimingPass(GraphicsPass::Shadow, gpuTimingStarted); // 計測終了
		}

		const bool isDeferred{ renderPath == RenderPath::Deferred };
		if (isDeferred)
		{
			// GBufferへ材質と法線と深度を書き込む
			{
				const bool gpuTimingStarted{ BeginGPUTimingPass(GraphicsPass::GBuffer) }; // 計測開始
				GPU_MARKER("GBuffer");
				if (BindGBufferRenderState())
				{
					modelRenderSystem.FlushGBuffer(shadowFrameAddress, shadowMapSRV);
					terrainSystem.FlushGBuffer(GraphicsDevice::Instance().GetCommandList());
				}
				else
				{
					DEBUG_LOG_ERROR("GBufferを描画先に設定できません\n");
				}
				EndGPUTimingPass(GraphicsPass::GBuffer, gpuTimingStarted); // 計測終了
			}

			// GBufferと深度を読んで照らす
			{
				const bool gpuTimingStarted{ BeginGPUTimingPass(GraphicsPass::DeferredLighting) }; // 計測開始
				GPU_MARKER("DeferredLighting");
				if (!ExecuteDeferredLightingPass(shadowFrameAddress, shadowMapSRV)) DEBUG_LOG_ERROR("ライティングPassに失敗しました\n");
				EndGPUTimingPass(GraphicsPass::DeferredLighting, gpuTimingStarted); // 計測終了
			}
		}

		// 不透明モデル描画 DeferredではGBuffer用のPSを持たない自作materialだけを描く
		{
			const bool gpuTimingStarted{ BeginGPUTimingPass(GraphicsPass::OpaqueModel) }; // 計測開始
			GPU_MARKER("Opaque・MaskModel");
			if (isDeferred) modelRenderSystem.FlushOpaqueCustomMaterial(shadowFrameAddress, shadowMapSRV);
			else modelRenderSystem.FlushOpaque(shadowFrameAddress, shadowMapSRV);
			EndGPUTimingPass(GraphicsPass::OpaqueModel, gpuTimingStarted); // 計測終了
		}

		// 3D基礎図形
		{
			const bool gpuTimingStarted{ BeginGPUTimingPass(GraphicsPass::Primitive3D) }; // 計測開始
			const D3D12_GPU_VIRTUAL_ADDRESS lightAddress{ lightSystem.GetFrameGPUAddress() };
			GPU_MARKER("Primitive3D");
			if (!primitive3DSystem.Flush(cameraSystem.GetViewProjectionMatrix(), lightAddress)) DEBUG_LOG_ERROR("Primitive3Dの更新に失敗しました\n");
			EndGPUTimingPass(GraphicsPass::Primitive3D, gpuTimingStarted); // 計測終了
		}

		// Terrain描画 DeferredではGBufferへ描画済み
		if (!isDeferred)
		{
			const bool gpuTimingStarted{ BeginGPUTimingPass(GraphicsPass::Terrain) }; // 計測開始
			GPU_MARKER("Terrain");
			terrainSystem.Flush(GraphicsDevice::Instance().GetCommandList());
			EndGPUTimingPass(GraphicsPass::Terrain, gpuTimingStarted); // 計測終了
		}

		// 半透明モデル描画
		{
			const bool gpuTimingStarted{ BeginGPUTimingPass(GraphicsPass::BlendModel) }; // 計測開始
			GPU_MARKER("BlendModel");
			modelRenderSystem.FlushBlend(shadowFrameAddress, shadowMapSRV);
			EndGPUTimingPass(GraphicsPass::BlendModel, gpuTimingStarted); // 計測終了
		}

#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
		if (vfxBackground.w > 0.0f) FillVFXBackground(); // 演出の時間に入らないように計測の前で塗る
#endif
		// VFXメッシュ描画(半透明モデルの後、深度は読むだけ)
		{
			const bool gpuTimingStarted{ BeginGPUTimingPass(GraphicsPass::VFXMesh) }; // 計測開始
			GPU_MARKER("VFXMesh");
			// 一部のメッシュが失敗してもフレームの残り(前面Sprite・Present)は続ける
			const std::chrono::steady_clock::time_point vfxFlushStart{ std::chrono::steady_clock::now() }; // CPU時間の計測開始
			if (!vfxMeshSystem.Flush(cameraSystem.GetViewProjectionMatrix(), cameraSystem.GetCameraPosition(), cameraSystem.GetCameraRotation())) DEBUG_LOG_ERROR("VFXメッシュの描画に失敗しました\n");
			lastVFXFlushCpuMilliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - vfxFlushStart).count();
			EndGPUTimingPass(GraphicsPass::VFXMesh, gpuTimingStarted); // 計測終了
		}
	}

	auto* cmd{ GraphicsDevice::Instance().GetCommandList() };

	// このフレームでオフスクリーンが使われていたら
	if (isSceneRenderTargetActive)
	{
		// 描画先をシーンRTから最後の描き先へ変更する
		currentRTV = GetFinalOutputRTV();
		const bool gpuTimingStarted{ BeginGPUTimingPass(GraphicsPass::PostEffect) }; // 計測開始
		const bool isPostEffectRendered{ postEffectSystem.Render(cmd, currentRTV) };
		EndGPUTimingPass(GraphicsPass::PostEffect, gpuTimingStarted); // 計測終了

		if (isPostEffectRendered)
		{
			// UIは画面用の色で作られているので、HDRの範囲を収めた後の画面へ直接描く
			// 前面2DSprite
			{
				const bool spriteTimingStarted{ BeginGPUTimingPass(GraphicsPass::ForegroundSprite) }; // 計測開始
				GPU_MARKER("foreGround");
				fgBatch.Flush(userMaterialParameterRingCBV, zeroMaterialParameterBuffer.resource.Get(), GraphicsPass::ForegroundSprite);
				EndGPUTimingPass(GraphicsPass::ForegroundSprite, spriteTimingStarted); // 計測終了
			}

			// ShapeBatch描画
			{
				const bool shapeTimingStarted{ BeginGPUTimingPass(GraphicsPass::Shape2D) }; // 計測開始
				GPU_MARKER("ShapeDraw");
				shapeBatch.Flush();
				EndGPUTimingPass(GraphicsPass::Shape2D, shapeTimingStarted); // 計測終了
			}
		}
		else
		{
			// ポストエフェクトを断念する
			DEBUG_LOG_ERROR("EndFrameでシーンRTを取得できないためポストエフェクトをスキップします\n");
		}
	}

	// 加工前の値を見るためPostEffectの後に描く 何も選んでいなければ何もしない
	if (renderDebugSystem.IsRenderNeeded(renderPath))
	{
		const bool gpuTimingStarted{ BeginGPUTimingPass(GraphicsPass::DebugPreview) }; // 計測開始
		GPU_MARKER("Render Debug");
		if (!renderDebugSystem.Render(cmd, GetFinalOutputRTV())) DEBUG_LOG_ERROR("描画の途中の画像の表示に失敗しました\n");
		EndGPUTimingPass(GraphicsPass::DebugPreview, gpuTimingStarted); // 計測終了
	}

	// 開発用の画面はポストエフェクトがかからないように最後に描く
	if (onOverlayDraw) onOverlayDraw();
	GraphicsMetrics::EndFrame(); // 統計の確定

	if (!gpuTimingSystem.EndFrame(cmd)) DEBUG_LOG_ERROR("GPUフレーム計測の終了に失敗しました\n");
	GraphicsDevice& graphicsDevice{ GraphicsDevice::Instance() };
	const UINT64 before{ graphicsDevice.GetLastSubmittedFenceValue() }; // EndFrame呼び出し前のSignal値
	const bool endFrameSucceeded{ graphicsDevice.EndFrame() };
	const UINT64 after{ graphicsDevice.GetLastSubmittedFenceValue() }; // EndFrame呼び出し後のSignal値
	// Signalが成功したフレームだけpendingReleaseへ確定済みのFence値を割り当てる
	if (after > before)
	{
		// このフレーム中にUnloadされたリソースに対してFence値を割り当てる
		GraphicsResourceManager::Instance().CommitPendingRelease(after);

		// 記録済みの転送BatchへFence値を割り当てる
		if (GraphicsResourceManager::Instance().HasRecordedUploads())
		{
			if (!GraphicsResourceManager::Instance().CommitSubmittedUploads(after))
			{
				DEBUG_LOG_ERROR("転送BatchへのFence値の関連付けに失敗しました\n");
				DEBUG_ASSERT(false);
			}
		}
	}

	if (!endFrameSucceeded) DEBUG_LOG_ERROR("GraphicsDeviceのEndFrameに失敗しました\n");

	isSceneRenderTargetActive = false;
}

// 終了処理
void GfxInternal::Finish()
{

	GraphicsDevice& graphicsDevice{ GraphicsDevice::Instance() };

#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	shaderReloadSystem.Shutdown(); // コンパイル中のスレッドを待って PSOを手放す
#endif
	ShutdownGfxOwnedResources(); // Gfxが所有するリソースの削除
	GraphicsResourceManager::Instance().Shutdown(); // 残っている全てのGraphicsResource解放
	shaderSystem.Shutdown(); // PS・RootSignature解放
	DescriptorManager::Instance().Shutdown(); // 全てのDescriptorが不要になった後に解放


#ifdef _DEBUG

	ID3D12Device* device{ graphicsDevice.GetDevice() };
	if (device != nullptr)
	{
		const HRESULT reason = device->GetDeviceRemovedReason();

	}
#endif
	gpuTimingSystem.Shutdown();
	GraphicsDevice::Instance().Shutdown(); // Deviceの解放
}

void GfxInternal::RequestResize(int _width, int _height)
{
	graphicsSystem.RequestResize(_width, _height);
}

void GfxInternal::SetOnOverlayDraw(std::function<void()> _func)
{
	onOverlayDraw = std::move(_func);
}

void GfxInternal::SetFinalOutput(D3D12_CPU_DESCRIPTOR_HANDLE _rtv)
{
	finalOutputRTV = _rtv;
}

void GfxInternal::RecordUpload()
{
	// Computeとの実行の兼ね合いで記録部分を切り離す
	// 予約してある転送命令をコマンドリストに記録
	if (!GraphicsResourceManager::Instance().RecordPendingUploads(GraphicsDevice::Instance().GetCommandList()))
	{
		DEBUG_LOG_ERROR("転送命令をコマンドリストに記録できませんでした\n");
		DEBUG_ASSERT(false); // cmdが開いたまま次へ行かないようにAssertで止める
		std::terminate(); // releaseでも止められるようにteminateする
	}
}

bool GfxInternal::WaitForGPU()
{
	GraphicsDevice& graphicsDevice{ GraphicsDevice::Instance() };

#ifdef _DEBUG
	// Wait前の状態を確認する
	// submittedよりcompletedが小さければ、終了処理に入った時点でGPUはまだ動いている
	const UINT64 submittedBefore{ graphicsDevice.GetLastSubmittedFenceValue() };

	const UINT64 completedBefore{ graphicsDevice.GetCompletedFenceValue() };
#endif

	bool result{ GraphicsDevice::Instance().WaitForGPU() }; // GPUの待機をしてから各終了処理を行う
	if (!result)
	{
		DEBUG_LOG_ERROR("Finish関数にてGPU待機処理に失敗しました\n");
		return false;
	}

#ifdef _DEBUG
	// WaitForGPU内で新しいフェンス値をSignalしているため、
	// Wait前の値を使い回さず、両方とも改めて取得する
	const UINT64 submittedAfter{ graphicsDevice.GetLastSubmittedFenceValue() };

	const UINT64 completedAfter{ graphicsDevice.GetCompletedFenceValue() };
#endif
	return true;
}

const GraphicsFrameMetrics& GfxInternal::GetLastFrameMetrics()
{
	return GraphicsMetrics::GetLastFrame();
}

const GraphicsGPUTimingFrame& GfxInternal::GetLastGPUTimingFrame()
{
	return gpuTimingSystem.GetLastFrame();
}

const std::vector<ComputeDispatchRequest>& GfxInternal::GetVFXDispatchRequests()
{
	return vfxPlaySystem.GetDispatchRequests();
}

bool GfxInternal::BeginGPUTimingPass(GraphicsPass _pass)
{
	// 無名名前空間の同名の関数を呼ぶ
	return ::BeginGPUTimingPass(_pass);
}

void GfxInternal::EndGPUTimingPass(GraphicsPass _pass, bool _isStarted)
{
	// 無名名前空間の同名の関数を呼ぶ
	::EndGPUTimingPass(_pass, _isStarted);
}

double GfxInternal::GetLastVFXFlushCpuMilliseconds()
{
	return lastVFXFlushCpuMilliseconds;
}

PostEffectParam& GfxInternal::GetPostEffectParam()
{
	return postEffectSystem.GetParam();
}

VFXPlaySystem& GfxInternal::GetVFXPlaySystem()
{
	return vfxPlaySystem;
}

#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
GraphicsGPUTimingSystem& GfxInternal::GetGPUTimingSystem()
{
	return gpuTimingSystem;
}

ShaderReloadSystem& GfxInternal::GetShaderReloadSystem()
{
	return shaderReloadSystem;
}

void GfxInternal::SetVFXBackground(const Vector4& _color)
{
	vfxBackground = _color;
}
#endif

ModelRenderParam& GfxInternal::GetModelRenderParam()
{
	return modelRenderSystem.GetParam();
}

RenderDebugSystem& GfxInternal::GetRenderDebugSystem()
{
	return renderDebugSystem;
}

bool Gfx::Detail::SetMaterialParameterRaw(MaterialHandle _handle, std::size_t _slot, const void* _data, size_t _dataSize)
{
	GraphicsResourceManager& resourceManager{ GraphicsResourceManager::Instance() };
	MaterialData* material{ resourceManager.Lookup(_handle) };
	if (!material)
	{
		DEBUG_LOG_ERROR("SetMaterialParameterに無効なMaterialHandleが渡されました\n");
		return false;
	}

	switch (material->usage)
	{
	case ShaderUsage::PostEffect:
	case ShaderUsage::Sprite:
	case ShaderUsage::Model:
	case ShaderUsage::VFX:
		// GPUへの配達に対応している
		break;
	default:
		DEBUG_LOG_ERROR("不明なShaderUsageです\n");
		return false;
	}

	return resourceManager.SetMaterialParameter(_handle, _slot, _data, _dataSize);
}

Vector2Int Gfx::GetVirtualSize()
{
	return graphicsSystem.GetVirtualSize();
}

bool Gfx::SetCamera(const Camera& _camera)
{
	if (!cameraSystem.SetCamera(_camera))
	{
		DEBUG_LOG_ERROR("3Dカメラの設定に失敗しました\n");
		return false;
	}
	return true;
}

bool Gfx::SetSceneLight(const SceneLight& _sceneLight)
{
	if (!lightSystem.SetSceneLight(_sceneLight))
	{
		DEBUG_LOG_ERROR("シーンライトの設定に失敗しました\n");
		return false;
	}

	return true;
}

bool Gfx::SetRenderPath(RenderPath _renderPath)
{
	switch (_renderPath)
	{
	case RenderPath::Forward:
		break;
	case RenderPath::Deferred:
		// 必要なPSOがそろっていなければ切り替えない
		if (!shaderSystem.GetPipeline(PipelineID::ModelGBuffer) || !shaderSystem.GetPipeline(PipelineID::ModelGBufferDoubleSided) ||
			!shaderSystem.GetPipeline(PipelineID::TerrainGBuffer) || !shaderSystem.GetPipeline(PipelineID::DeferredLighting))
		{
			DEBUG_LOG_ERROR("Deferred用のPSOが作成されていないため切り替えられません\n");
			return false;
		}
		break;
	default:
		DEBUG_LOG_ERROR("不明なRenderPathです\n");
		return false;
	}
	renderPath = _renderPath;
	return true;
}

RenderPath Gfx::GetRenderPath()
{
	return renderPath;
}

// 描画先をクリアする(色指定可能)
void Gfx::ClearScreen(float _r, float _g, float _b, float _a)
{
	float windowColor[]{ _r, _g, _b, _a };
	if (currentRTV.ptr == 0)
	{
		DEBUG_LOG_ERROR("現在の描画先が設定されていません\n");
		return;
	}
	// コマンドリストを取得しそこから現在書き込んでいるRTVにの色を任意色でクリアする
	GraphicsDevice::Instance().GetCommandList()->ClearRenderTargetView(currentRTV, windowColor, 0, nullptr);
}

// 画像読み込み
TexHandle Gfx::LoadTexture(const char* _filePath, TextureUsage _usage)
{
	bool isData{ false };
	if (_usage == TextureUsage::Color)
	{
		isData = false;
	}
	else
	{
		isData = true;
	}
	return GraphicsResourceManager::Instance().LoadTexture(_filePath, isData);
}

TextureAtlas Gfx::LoadTextureAtlas(const char* _filePath, int _columns, int _rows, int _frameCount)
{
	if (!_filePath || _filePath[0] == '\0')
	{
		DEBUG_LOG_ERROR("アトラス画像のファイルパスが空です\n");
		return {};
	}

	// 0除算を防ぐため、分割数を先に検査する
	if (_columns <= 0 || _rows <= 0)
	{
		DEBUG_LOG_ERROR("アトラス画像のcolumnsとrowsには1以上を指定してください\n");
		return {};
	}

	// オーバーフロー対策のlonglong
	const long long capacity{ static_cast<long long>(_columns) * _rows };

	// intで表現できないセル数はここで拒否する
	if (capacity > (std::numeric_limits<int>::max)())
	{
		DEBUG_LOG_ERROR("アトラス画像のセル総数がintの上限を超えています\n");
		return {};
	}

	// 0なら全セルを利用する
	const long long useFrameCount{ _frameCount == 0 ? capacity : static_cast<long long>(_frameCount) };

	if (useFrameCount <= 0 || useFrameCount > capacity)
	{
		DEBUG_LOG_ERROR("frameCountには1以上かつセル総数以下を指定してください\n");
		return {};
	}

	// 実際のGPUリソース作成は既存関数へ任せる
	const TexHandle texture{ LoadTexture(_filePath, TextureUsage::Color) };
	if (!texture.IsValid()) return {};
	return TextureAtlas{ texture, _columns, _rows, static_cast<int>(useFrameCount) };
}

// モデル読み込み
ModelHandle Gfx::LoadModel(const char* _filePath)
{
	return GraphicsResourceManager::Instance().LoadModel(_filePath);
}

ShaderHandle Gfx::LoadShader(const wchar_t* _filePath, ShaderUsage _usage, ShaderStage _stage)
{
	// nullptrや空文字をコンパイラへ渡さない
	if (!_filePath || _filePath[0] == L'\0')
	{
		DEBUG_LOG_ERROR("Shaderのファイルパスが空です\n");
		return  ShaderHandle{};
	}

	const bool isComputeUsage{ _usage == ShaderUsage::Compute };
	const bool isComputeStage{ _stage == ShaderStage::Compute };

	if (isComputeUsage != isComputeStage)
	{
		DEBUG_LOG_ERROR("ComputeのShaderUsageとShaderStageが一致していません\n");
		return ShaderHandle{};
	}

	switch (_usage)
	{
	case ShaderUsage::PostEffect:
	case ShaderUsage::Sprite:
	case ShaderUsage::Model:
	case ShaderUsage::Compute:
	case ShaderUsage::VFX:
		break;
	default:
		DEBUG_LOG_ERROR("不明なShaderUsageが指定されました\n");
		return ShaderHandle{};
	}

	const wchar_t* target{ nullptr };
	switch (_stage)
	{
		// DXCでコンパイルするためShaderModelは6_0にする
	case ShaderStage::Vertex:
		target = L"vs_6_0";
		break;
	case ShaderStage::Pixel:
		target = L"ps_6_0";
		break;
	case ShaderStage::Hull:
		target = L"hs_6_0";
		break;
	case ShaderStage::Domain:
		target = L"ds_6_0";
		break;
	case ShaderStage::Geometry:
		target = L"gs_6_0";
		break;
	case ShaderStage::Compute:
		target = L"cs_6_0";
		break;
	default:
		DEBUG_LOG_ERROR("不正なShaderカテゴリが渡されました\n");
		target = nullptr;
		break;
	}
	if (!target) return ShaderHandle{};

	const ShaderCompileResult compiled{ PipelineFactory::Compile(_filePath, L"main", target) }; // Shaderに対応するtargetでコンパイルする
	if (!compiled.blob)
	{
		DEBUG_LOG_ERROR("Shaderの読み込みに失敗しました\n{}\n", compiled.error);
		return ShaderHandle{};
	}

	// コンパイル済みBlobをShader台帳へ登録する
	const ShaderHandle handle{ GraphicsResourceManager::Instance().RegisterShader(_usage, _stage, compiled.blob) };
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	shaderReloadSystem.RegisterShader(handle, _filePath, target, compiled); // 書き換えられたら読み直す
#endif
	return handle;
}

MaterialHandle Gfx::CreateMaterial(ShaderHandle _pixelShader, const MaterialRenderDesc& _materialRenderDesc)
{
	// 内蔵VSを使うのでvertexは空を渡す
	return CreateMaterial(ShaderHandle{}, _pixelShader, _materialRenderDesc);
}

MaterialHandle Gfx::CreateMaterial(ShaderHandle _vertexShader, ShaderHandle _pixelShader, const MaterialRenderDesc& _materialRenderDesc)
{
	GraphicsResourceManager& resourceManager{ GraphicsResourceManager::Instance() };
	ShaderData* pixelData{ resourceManager.Lookup(_pixelShader) };
	if (!pixelData)
	{
		DEBUG_LOG_ERROR("PixelShaderHandleが無効です\n");
		return MaterialHandle{};
	}
	if (pixelData->stage != ShaderStage::Pixel)
	{
		DEBUG_LOG_ERROR("PixelShaderの場所にPixel以外のshaderが渡されました\n");
		return MaterialHandle{};
	}

	// 公開型と内部型で対応させる
	MaterialRenderState renderState{};
	switch (_materialRenderDesc.blendMode)
	{
	case MaterialBlendMode::Opaque:
		renderState.alphaMode = MaterialAlphaMode::Opaque;
		break;
	case MaterialBlendMode::Mask:
		renderState.alphaMode = MaterialAlphaMode::Mask;
		break;
	case MaterialBlendMode::Blend:
		renderState.alphaMode = MaterialAlphaMode::Blend;
		break;
	case MaterialBlendMode::Additive:
		renderState.alphaMode = MaterialAlphaMode::Additive;
		break;
	default:
		DEBUG_LOG_ERROR("不正なBlendModeが渡されました BlendMode : {}\n", static_cast<std::size_t>(_materialRenderDesc.blendMode));
		return MaterialHandle{};
	}
	renderState.doubleSided = _materialRenderDesc.doubleSided;

	ID3DBlob* vertexBlob{ nullptr };
	// VertexShaderが指定されている場合
	if (_vertexShader.IsValid())
	{
		ShaderData* vertexData{ resourceManager.Lookup(_vertexShader) };
		if (!vertexData)
		{
			DEBUG_LOG_ERROR("VertexShaderHandleが無効です\n");			return MaterialHandle{};
		}
		if (vertexData->stage != ShaderStage::Vertex)
		{
			DEBUG_LOG_ERROR("VertexShaderの場所にVertex以外のshaderが渡されました\n");
			return MaterialHandle{};
		}
		// 使用用途を一致させる
		if (vertexData->usage != pixelData->usage)
		{
			DEBUG_LOG_ERROR("PixelとVertexの使用用途が一致していません\n");
			return MaterialHandle{};
		}
		vertexBlob = vertexData->blob.Get();
	}

	ComPtr<ID3D12PipelineState> pipeline{ shaderSystem.CreateMaterialPipeline(pixelData->usage, vertexBlob, pixelData->blob.Get(), renderState) };
	if (!pipeline)
	{
		DEBUG_LOG_ERROR("Material用PSOの作成に失敗しました\n");
		return MaterialHandle{};
	}

	// Spriteは描く層で、PostEffectは掛ける順番で描き先の形式が変わるので、最後の描き先用のPSOも作っておく
	ComPtr<ID3D12PipelineState> finalOutputPipeline{};
	if (pixelData->usage == ShaderUsage::Sprite || pixelData->usage == ShaderUsage::PostEffect)
	{
		finalOutputPipeline = shaderSystem.CreateMaterialPipeline(pixelData->usage, vertexBlob, pixelData->blob.Get(), renderState, ColorTargetParam::FinalOutput);
		if (!finalOutputPipeline)
		{
			DEBUG_LOG_ERROR("最後の描き先用PSOの作成に失敗しました\n");
			return MaterialHandle{};
		}
	}

	const MaterialHandle handle{ resourceManager.RegisterMaterial(_pixelShader, std::move(pipeline), renderState) };
	if (!handle.IsValid()) return MaterialHandle{}; // ログは関数内で出す

	resourceManager.Lookup(handle)->finalOutputPipelineState = std::move(finalOutputPipeline);
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	// HLSLが書き換えられた時に 同じ設定でPSOを作り直す方法を渡しておく
	const ShaderUsage usage{ pixelData->usage };
	shaderReloadSystem.RegisterPipeline({ _vertexShader, _pixelShader }, resourceManager.Lookup(handle)->pipelineState, [usage, renderState](std::span<ID3DBlob* const> _shaders) { return shaderSystem.CreateMaterialPipeline(usage, _shaders[0], _shaders[1], renderState); });
	shaderReloadSystem.RegisterPipeline({ _vertexShader, _pixelShader }, resourceManager.Lookup(handle)->finalOutputPipelineState, [usage, renderState](std::span<ID3DBlob* const> _shaders) { return shaderSystem.CreateMaterialPipeline(usage, _shaders[0], _shaders[1], renderState, ColorTargetParam::FinalOutput); });
#endif
	return handle;
}

MaterialHandle Gfx::CreateMaterial(const MaterialShaderDesc& _shaderDesc, const MaterialRenderDesc& _materialRenderDesc)
{
	// GBuffer用が無ければ今まで通りForwardだけのmaterialになる
	if (!_shaderDesc.gbufferPixel.IsValid()) return CreateMaterial(_shaderDesc.vertex, _shaderDesc.pixel, _materialRenderDesc);

	GraphicsResourceManager& resourceManager{ GraphicsResourceManager::Instance() };
	const ShaderData* gbufferPixelData{ resourceManager.Lookup(_shaderDesc.gbufferPixel) };
	if (!gbufferPixelData || gbufferPixelData->stage != ShaderStage::Pixel || gbufferPixelData->usage != ShaderUsage::Model)
	{
		DEBUG_LOG_ERROR("GBuffer用のShaderにはModel用のPixelShaderを渡してください\n");
		return MaterialHandle{};
	}
	// GBufferは1ピクセルに表面を1つしか持てないので、背景と混ぜる描き方はできない
	if (_materialRenderDesc.blendMode != MaterialBlendMode::Opaque && _materialRenderDesc.blendMode != MaterialBlendMode::Mask)
	{
		DEBUG_LOG_ERROR("GBuffer用のShaderを渡せるのはOpaqueとMaskだけです BlendMode : {}\n", static_cast<std::size_t>(_materialRenderDesc.blendMode));
		return MaterialHandle{};
	}

	// VSとForward用PSの検証とPSOの作成は既存の関数に任せる
	const MaterialHandle handle{ CreateMaterial(_shaderDesc.vertex, _shaderDesc.pixel, _materialRenderDesc) };
	if (!handle.IsValid()) return MaterialHandle{}; // ログは関数内で出す

	MaterialData* material{ resourceManager.Lookup(handle) };
	const ShaderData* vertexData{ _shaderDesc.vertex.IsValid() ? resourceManager.Lookup(_shaderDesc.vertex) : nullptr };
	if (material->usage == ShaderUsage::Model)
	{
		material->gbufferPipelineState = shaderSystem.CreateMaterialPipeline(ShaderUsage::Model, vertexData ? vertexData->blob.Get() : nullptr, gbufferPixelData->blob.Get(), material->renderState, ColorTargetParam::GBuffer);
	}
	if (!material->gbufferPipelineState)
	{
		DEBUG_LOG_ERROR("GBuffer用PSOの作成に失敗しました Forward用のShaderもModel用か確認してください\n");
		resourceManager.Unload(handle);
		return MaterialHandle{};
	}
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	const MaterialRenderState renderState{ material->renderState };
	shaderReloadSystem.RegisterPipeline({ _shaderDesc.vertex, _shaderDesc.gbufferPixel }, material->gbufferPipelineState, [renderState](std::span<ID3DBlob* const> _shaders) { return shaderSystem.CreateMaterialPipeline(ShaderUsage::Model, _shaders[0], _shaders[1], renderState, ColorTargetParam::GBuffer); });
#endif
	return handle;
}

AnimInstanceHandle Gfx::CreateAnimInstance(ModelHandle _handle)
{
	return animSystem.Create(_handle);
}

int Gfx::GetBoneIndex(AnimInstanceHandle _handle, const std::string_view _boneName)
{
	if (_boneName.empty())
	{
		DEBUG_LOG_ERROR("Boneの名前が空です\n");
		return -1;
	}

	AnimInstanceData* animData{ animSystem.Lookup(_handle) };
	if (!animData)
	{
		DEBUG_LOG_ERROR("指定されたAnimHandleが不正です\n");
		return -1;
	}

	ModelData* modelData{ GraphicsResourceManager::Instance().Lookup(animData->modelHandle) };
	if (!modelData)
	{
		DEBUG_LOG_ERROR("中のModelHandleが不正です\n");
		return -1;
	}

	// 線形探索をする
	int result{ -1 };
	for (std::size_t i = 0; i < modelData->bones.size(); i++)
	{
		if (modelData->bones[i].name == _boneName)
		{
			result = static_cast<int>(i);
			break;
		}
	}
	return result;
}

Mat4x4 Gfx::GetBoneMatrix(AnimInstanceHandle _handle, int _boneIndex, const Transform& _transform)
{
	Mat4x4 boneMat{ Mat4x4::Identity };
	if (!animSystem.GetBoneMatrix(_handle, _boneIndex, boneMat))
	{
		DEBUG_LOG_ERROR("Boneの行列取得に失敗しました\n");
		return boneMat; // 単位行列の状態のまま返す
	}
	Mat4x4 result{ boneMat * _transform.GetWorldMatrix() };
	return result;
}

Vector3 Gfx::GetBonePosition(AnimInstanceHandle _handle, int _boneIndex, const Transform& _transform)
{
	Vector3 result{ GetBoneMatrix(_handle, _boneIndex, _transform).TransformPoint(Vector3::Zero) };
	return result;
}

int Gfx::GetSocketIndex(AnimInstanceHandle _handle, const std::string_view _socketName)
{
	if (_socketName.empty())
	{
		DEBUG_LOG_ERROR("Socketの名前が空です\n");
		return -1;
	}

	AnimInstanceData* animData{ animSystem.Lookup(_handle) };
	if (!animData)
	{
		DEBUG_LOG_ERROR("指定されたAnimHandleが不正です\n");
		return -1;
	}

	ModelData* modelData{ GraphicsResourceManager::Instance().Lookup(animData->modelHandle) };
	if (!modelData)
	{
		DEBUG_LOG_ERROR("中のModelHandleが不正です\n");
		return -1;
	}

	// 線形探索をする
	int result{ -1 };
	for (std::size_t i = 0; i < modelData->sockets.size(); i++)
	{
		if (modelData->sockets[i].name == _socketName)
		{
			result = static_cast<int>(i);
			break;
		}
	}
	return result;
}

Mat4x4 Gfx::GetSocketMatrix(AnimInstanceHandle _handle, int _socketIndex, const Transform& _transform)
{
	Mat4x4 socketMat{ Mat4x4::Identity };
	if (!animSystem.GetSocketMatrix(_handle, _socketIndex, socketMat))
	{
		DEBUG_LOG_ERROR("Socketの行列取得に失敗しました\n");
		return socketMat; // 単位行列の状態のまま返す
	}
	Mat4x4 result{ socketMat * _transform.GetWorldMatrix() };
	return result;
}

Vector3 Gfx::GetSocketPosition(AnimInstanceHandle _handle, int _socketIndex, const Transform& _transform)
{
	Vector3 result{ GetSocketMatrix(_handle, _socketIndex, _transform).TransformPoint(Vector3::Zero) };
	return result;
}

int Gfx::GetClipIndex(AnimInstanceHandle _handle, const std::string_view _clipName)
{
	if (_clipName.empty())
	{
		DEBUG_LOG_ERROR("アニメーションの名前が空です\n");
		return -1;
	}

	const ModelData* modelData{ FindAnimModel(_handle) };
	if (!modelData) return -1;

	// 呼ぶのは個体を作る時の1回だけの想定なので 名前の表は作らずに前から順に比べる
	for (std::size_t i = 0; i < modelData->animations.size(); i++)
	{
		if (modelData->animations[i].name == _clipName) return static_cast<int>(i);
	}

	// モデルを作り直してアニメーションの名前が変わった時に気付けるように 探した名前を出す
	DEBUG_LOG_ERROR("アニメーション{}が見つかりません\n", _clipName);
	return -1;
}

int Gfx::GetClipCount(AnimInstanceHandle _handle)
{
	const ModelData* modelData{ FindAnimModel(_handle) };
	if (!modelData) return 0;
	return static_cast<int>(modelData->animations.size());
}

std::string_view Gfx::GetClipName(AnimInstanceHandle _handle, int _clipIndex)
{
	const ModelData* modelData{ FindAnimModel(_handle) };
	if (!modelData || !IsValidClipIndex(*modelData, _clipIndex)) return {};

	// 名前はモデルが持ち続けるので写さずに見るだけの形で返す
	return modelData->animations[_clipIndex].name;
}

float Gfx::GetClipDuration(AnimInstanceHandle _handle, int _clipIndex)
{
	const ModelData* modelData{ FindAnimModel(_handle) };
	if (!modelData || !IsValidClipIndex(*modelData, _clipIndex)) return 0.0f;
	return modelData->animations[_clipIndex].duration;
}

void Gfx::DrawBox(Vector2 _leftTop, Vector2 _rightBottom, float _radRotation, Vector4 _color, bool _isWireframe)
{
	shapeBatch.RegisterBox(_leftTop, _rightBottom, _radRotation, _color, _isWireframe);
}

void Gfx::DrawCircle(Vector2 _center, float _radius, Vector4 _color, bool _isWireframe)
{
	shapeBatch.RegisterCircle(_center, _radius, _color, _isWireframe);
}

void Gfx::DrawCapsule(Vector2 _startPos, Vector2 _endPos, float _radius, Vector4 _color, bool _isWireframe)
{
	shapeBatch.RegisterCapsule(_startPos, _endPos, _radius, _color, _isWireframe);
}

void Gfx::DrawLine(Vector2 _startPos, Vector2 _endPos, Vector4 _color)
{
	shapeBatch.RegisterLine(_startPos, _endPos, _color);
}

// 文字列描画(デフォルトフォント)
void Gfx::DrawString(const char* _string, Vector2 _position, float _scale, Vector4 _color, RenderLayer _layer)
{
	DrawString(defaultFont, _string, _position, _scale, _color, _layer);
}

// 文字列描画(フォント設定用)
void Gfx::DrawString(const BitmapFont& _font, const char* _string, Vector2 _position, float _scale, Vector4 _color, RenderLayer _layer)
{
	// セルの最終的な大きさ
	Vector2 glyphSize{ _font.cellWidth * _scale, _font.cellHeight * _scale };

	Vector2 cursor{ _position }; // 文字を書く位置
	const float startX{ _position.x }; // 改行で戻る左端
	const int rows{ _font.texHeight / _font.cellHeight }; // 縦のセル数
	const int totalCells{ _font.cols * rows };

	for (const char* p{ _string }; *p != '\0'; ++p)
	{
		// 符号付だと128以上が負になるので符号なしで
		const unsigned char c{ static_cast<unsigned char>(*p) };

		// 改行処理
		if (c == '\n')
		{
			cursor.x = startX;
			cursor.y += glyphSize.y;
			continue;
		}

		const int index{ static_cast<int>(c) - _font.firstCode }; // コード->セル番号
		if (index < 0 || index >= totalCells)
		{
			// 範囲外ならスキップ
			continue;
		}

		const int col{ index % _font.cols }; // 横位置
		const int row{ index / _font.cols }; // 縦位置

		// ピクセル矩形をtexサイズにしてUVに投げる
		Vector2 uvMin{ (col * _font.cellWidth) / static_cast<float>(_font.texWidth), (row * _font.cellHeight) / static_cast<float>(_font.texHeight) };
		Vector2 uvMax{ ((col + 1) * _font.cellWidth) / static_cast<float>(_font.texWidth), ((row + 1) * _font.cellHeight) / static_cast<float>(_font.texHeight) };


		DrawSpriteSized(_font.texture, cursor, glyphSize, 0.0f, SpriteFlip::None, _color, uvMin, uvMax, _layer);

		cursor.x += glyphSize.x; // 書いた分右へ
	}
}

void Gfx::DrawSprite(TexHandle _texture, Vector2 _position, Vector2 _scale, float _radRotation, SpriteFlip _flip, Vector4 _color, Vector2 _uvMin, Vector2 _uvMax, RenderLayer _layer)
{
	// materialなしは空のマテリアルを渡して共通処理へ
	DrawSprite(_texture, _position, MaterialHandle{}, _scale, _radRotation, _flip, _color, _uvMin, _uvMax, _layer);
}

void Gfx::DrawSprite(const TextureAtlas& _atlas, int _frameIndex, Vector2 _position, Vector2 _scale, float _radRotation, SpriteFlip _flip, Vector4 _color, RenderLayer _layer)
{
	Vector2 uvMin{};
	Vector2 uvMax{};
	// UVが作れない場合はこのスプライトの描画をあきらめる
	if (!TryCalculateAtlasUV(_atlas, _frameIndex, uvMin, uvMax)) return;
	// 既存のDrawに任せる
	DrawSprite(_atlas.texture, _position, _scale, _radRotation, _flip, _color, uvMin, uvMax, _layer);
}

void Gfx::DrawSpriteSized(TexHandle _texture, Vector2 _position, Vector2 _pixelSize, float _radRotation, SpriteFlip _flip, Vector4 _color, Vector2 _uvMin, Vector2 _uvMax, RenderLayer _layer)
{
	// 通常は空のMaterialHandleを渡す
	DrawSpriteSized(_texture, _position, _pixelSize, MaterialHandle{}, _radRotation, _flip, _color, _uvMin, _uvMax, _layer);
}

void Gfx::DrawSpriteSized(const TextureAtlas& _atlas, int _frameIndex, Vector2 _position, Vector2 _pixelSize, float _radRotation, SpriteFlip _flip, Vector4 _color, RenderLayer _layer)
{
	Vector2 uvMin{};
	Vector2 uvMax{};
	// 指定されたセル番号からUV範囲を求める
	if (!TryCalculateAtlasUV(_atlas, _frameIndex, uvMin, uvMax)) return;
	// TexHandle版へ
	DrawSpriteSized(_atlas.texture, _position, _pixelSize, _radRotation, _flip, _color, uvMin, uvMax, _layer);
}

void Gfx::DrawSprite(TexHandle _texture, Vector2 _position, MaterialHandle _material, Vector2 _scale, float _radRotation, SpriteFlip _flip, Vector4 _color, Vector2 _uvMin, Vector2 _uvMax, RenderLayer _layer)
{
	// 反転はUVの入れ替えで行えるので倍数には負数を許可しない
	if (_scale.x < 0.0f || _scale.y < 0.0f)
	{
		DEBUG_LOG_ERROR("Spriteの倍率には0以上の値を指定してください\n");
		return;
	}

	TextureData* data{ GraphicsResourceManager::Instance().Lookup(_texture) };
	if (!data) return;

	// UVが画像全体の何割を使用しているか求める
	const float uvWidth{ std::abs(_uvMax.x - _uvMin.x) };
	const float uvHeight{ std::abs(_uvMax.y - _uvMin.y) };

	// 画像原寸 * UV使用範囲 * XY倍率
	const Vector2 pixelSize{ static_cast<float>(data->width) * uvWidth * _scale.x, static_cast<float>(data->height) * uvHeight * _scale.y };
	// 計算後は渡す
	DrawSpriteSized(_texture, _position, pixelSize, _material, _radRotation, _flip, _color, _uvMin, _uvMax, _layer);
}

void Gfx::DrawSprite(const TextureAtlas& _atlas, int _frameIndex, Vector2 _position, MaterialHandle _material, Vector2 _scale, float _radRotation, SpriteFlip _flip, Vector4 _color, RenderLayer _layer)
{
	Vector2 uvMin{};
	Vector2 uvMax{};

	// 指定されたセル番号からUV範囲を求める
	if (!TryCalculateAtlasUV(_atlas, _frameIndex, uvMin, uvMax)) return;
	// 既存に任せる
	DrawSprite(_atlas.texture, _position, _material, _scale, _radRotation, _flip, _color, uvMin, uvMax, _layer);
}

void Gfx::DrawSpriteSized(TexHandle _texture, Vector2 _position, Vector2 _pixelSize, MaterialHandle _material, float _radRotation, SpriteFlip _flip, Vector4 _color, Vector2 _uvMin, Vector2 _uvMax, RenderLayer _layer)
{
	const bool isForeground{ _layer == RenderLayer::ForeGround }; // 前面はToneMappingの後の画面へ描く
	ID3D12PipelineState* usePipeline{ shaderSystem.GetPipeline(isForeground ? PipelineID::SpriteFinalOutput : PipelineID::Sprite) }; // 最初は内蔵SpritePSO
	const MaterialParameterSet* useParameters{ nullptr }; // 内蔵Spriteならnull
	const MaterialResourceSet* useTextures{ nullptr }; // 追加Textureがないならnull
	// 外部materialが指定されている場合
	if (_material.IsValid())
	{
		MaterialData* material{ GraphicsResourceManager::Instance().Lookup(_material) };
		if (!material)
		{
			// このSpriteだけ内蔵PSOへフォールバックされる
		}
		else if (material->usage != ShaderUsage::Sprite)
		{
			DEBUG_LOG_ERROR("Sprite描画にSprite以外のmaterialが渡されました\n");
		}
		else if (!material->pipelineState)
		{
			DEBUG_LOG_ERROR("Sprite用MaterialにPSOがありません\n");
		}
		else
		{
			// 有効なSpriteMaterialなら外部PSOへ差し替える
			usePipeline = isForeground ? material->finalOutputPipelineState.Get() : material->pipelineState.Get();
			// RegisterSprite内で値をコピーするためフレーム中は保持しない
			useParameters = &material->parameters;
			useTextures = &material->resourceSlots;
		}
	}

	// この関数の引数が値渡しなのでここでFlip関数内で入れ替えても呼び出し元の値には影響がない
	ApplySpriteFlip(_flip, _uvMin, _uvMax);

	switch (_layer)
	{
	case RenderLayer::BackGround:
		bgBatch.RegisterSprite(_texture, usePipeline, useParameters, useTextures, _position, _pixelSize, _radRotation, _color, _uvMin, _uvMax);
		break;
	case RenderLayer::ForeGround:
		fgBatch.RegisterSprite(_texture, usePipeline, useParameters, useTextures, _position, _pixelSize, _radRotation, _color, _uvMin, _uvMax);
		break;
	default:
		break;
	}
}

void Gfx::DrawSpriteSized(const TextureAtlas& _atlas, int _frameIndex, Vector2 _position, Vector2 _pixelSize, MaterialHandle _material, float _radRotation, SpriteFlip _flip, Vector4 _color, RenderLayer _layer)
{
	Vector2 uvMin{};
	Vector2 uvMax{};

	// 指定されたセル番号からUV範囲を求める
	if (!TryCalculateAtlasUV(_atlas, _frameIndex, uvMin, uvMax)) return;
	// 既存に任せる
	DrawSpriteSized(_atlas.texture, _position, _pixelSize, _material, _radRotation, _flip, _color, uvMin, uvMax, _layer);
}

bool Gfx::UpdateSpriteAnim(const TextureAtlas& _atlas, SpriteAnimationState& _state, float _deltaTime)
{
	if (!_state.IsValid(_atlas))
	{
		DEBUG_LOG_ERROR("SpriteAnimationStateの設定が不正です\n");
		return false;
	}

	if (_deltaTime <= 0.0f || _state.isFinished) return true;

	_state.elapsedTime += _deltaTime;

	// 処理落ちで複数コマ分の時間が経過しても追いつける
	while (_state.elapsedTime >= _state.secondsPerFrame)
	{
		_state.elapsedTime -= _state.secondsPerFrame;
		_state.currentFrame++;

		// まだ範囲内なら次のコマへ
		if (_state.currentFrame <= _state.lastFrame) continue; // コマを切り替えたら飛ばす

		if (_state.isLoop)
		{
			// ループ指定なら最初に戻る
			_state.currentFrame = _state.firstFrame;
		}
		else
		{
			// 非ループなら指定範囲の最後で停止する
			_state.currentFrame = _state.lastFrame;
			_state.elapsedTime = 0.0f; // 経過時間リセット
			_state.isFinished = true; // 終了したフラグを立てる
			break; // 終了したので抜ける
		}
	}
	return true;
}

void Gfx::DrawBox3D(const Transform& _transform, Vector4 _color, Primitive3DStyle _style)
{
	// ホットパスなのでログを出さない(溢れないようにする)
	if (!primitive3DSystem.RegisterCube(_transform, _color, ConvertPrimitive3DStyle(_style))) return;
}

void Gfx::DrawBox3D(const Box& _box, Vector4 _color)
{
	// ホットパスなのでログを出さない(溢れないようにする)
	if (!primitive3DSystem.RegisterBox(_box, _color)) return;
}

void Gfx::DrawSphere3D(const Transform& _transform, Vector4 _color, Primitive3DStyle _style)
{
	// ホットパスなのでログを出さない(溢れないようにする)
	if (!primitive3DSystem.RegisterSphere(_transform, _color, ConvertPrimitive3DStyle(_style))) return;
}

void Gfx::DrawCylinder3D(const Transform& _transform, Vector4 _color, Primitive3DStyle _style)
{
	// ホットパスなのでログを出さない(溢れないようにする)
	if (!primitive3DSystem.RegisterCylinder(_transform, _color, ConvertPrimitive3DStyle(_style))) return;
}

void Gfx::DrawCapsule3D(Vector3 _start, Vector3 _end, float _radius, Vector4 _color, Primitive3DStyle _style)
{
	// ホットパスなのでログを出さない(溢れないようにする)
	if (!primitive3DSystem.RegisterCapsule(_start, _end, _radius, _color, ConvertPrimitive3DStyle(_style))) return;
}

void Gfx::DrawPlane3D(const Transform& _transform, Vector4 _color, Primitive3DStyle _style)
{
	// ホットパスなのでログを出さない(溢れないようにする)
	if (!primitive3DSystem.RegisterPlane(_transform, _color, ConvertPrimitive3DStyle(_style))) return;
}

void Gfx::DrawLine3D(Vector3 _start, Vector3 _end, Vector4 _color)
{
	// ホットパスなのでログを出さない(溢れないようにする)
	if (!primitive3DSystem.RegisterLine(_start, _end, _color)) return;
}

void Gfx::DrawQuad3D(Vector3 _center, Vector2 _size, MaterialHandle _material, BillboardMode _mode, Quaternion _rotation, Vector4 _color)
{
	// 板の右と上の向きをモードごとに決める
	Vector3 right{ Vector3::Right };
	Vector3 up{ Vector3::Up };
	if (!VFXMeshSystem::ComputeQuadAxes(_mode, _rotation, _center, cameraSystem.GetCameraRotation(), cameraSystem.GetCameraPosition(), right, up))
	{
		DEBUG_LOG_ERROR("不明なBillboardModeが渡されました\n");
		return;
	}

	const Vector3 halfRight{ right * (_size.x * 0.5f) };
	const Vector3 halfUp{ up * (_size.y * 0.5f) };

	// TRIANGLESTRIPの並び: 左上、右上、左下、右下(カメラから見て時計回り = 表)
	const std::array<VFXVertex, 4> vertices
	{
		VFXMeshSystem::MakeVertex(_center - halfRight + halfUp, 0.0f, 0.0f, _color),
		VFXMeshSystem::MakeVertex(_center + halfRight + halfUp, 1.0f, 0.0f, _color),
		VFXMeshSystem::MakeVertex(_center - halfRight - halfUp, 0.0f, 1.0f, _color),
		VFXMeshSystem::MakeVertex(_center + halfRight - halfUp, 1.0f, 1.0f, _color),
	};
	DrawVFXMesh(vertices, _material);
}

void Gfx::DrawTrail3D(std::span<const Vector3> _left, std::span<const Vector3> _right, std::span<const Vector4> _colors, MaterialHandle _material)
{
	const std::size_t pointCount{ _left.size() };
	if (pointCount < 2 || _right.size() != pointCount || _colors.size() != pointCount)
	{
		DEBUG_LOG_ERROR("DrawTrail3Dの点列の長さが不正です(左右・色は同じ長さで2点以上)\n");
		return;
	}

	// 点ごとに左右の2頂点を並べる: L0, R0, L1, R1, ... (TRIANGLESTRIPで隣り合う4頂点が四角形になる)
	std::vector<VFXVertex>& vertices{ trailVertexScratch };
	vertices.clear(); // 中身だけ捨てて確保済みの領域は使い回す
	vertices.reserve(pointCount * 2); // 初回か、前より長い帯のときだけ確保が起きる
	const float lengthStep{ 1.0f / static_cast<float>(pointCount - 1) }; // 長さ方向のUV(0→1)
	for (std::size_t i = 0; i < pointCount; i++)
	{
		const float u{ lengthStep * static_cast<float>(i) };
		vertices.push_back(VFXMeshSystem::MakeVertex(_left[i], u, 0.0f, _colors[i]));
		vertices.push_back(VFXMeshSystem::MakeVertex(_right[i], u, 1.0f, _colors[i]));
	}
	DrawVFXMesh(vertices, _material);
}

void Gfx::DrawVFXMesh(std::span<const VFXVertex> _vertices, MaterialHandle _material)
{
	// Materialの用途がVFXでなければ描かない
	const MaterialData* material{ GraphicsResourceManager::Instance().Lookup(_material) };
	if (!material)
	{
		DEBUG_LOG_ERROR("VFXメッシュに無効なMaterialHandleが渡されました\n");
		return;
	}
	if (material->usage != ShaderUsage::VFX)
	{
		DEBUG_LOG_ERROR("VFXメッシュにVFX用途以外のMaterialが渡されました\n");
		return;
	}
	// ホットパスなのでここではログを出さない(上限超過はBeginFrameでまとめて警告される)
	if (!vfxMeshSystem.Register(_vertices, _material)) return;
}

void Gfx::DrawVFXInstanced(MaterialHandle _material, UINT _instanceCount, const Vector3& _sortPosition)
{
	const MaterialData* material{ GraphicsResourceManager::Instance().Lookup(_material) };
	if (!material)
	{
		DEBUG_LOG_ERROR("VFXメッシュに無効なMaterialHandleが渡されました\n");
		return;
	}
	if (material->usage != ShaderUsage::VFX)
	{
		DEBUG_LOG_ERROR("VFXメッシュにVFX用途以外のMaterialが渡されました\n");
		return;
	}
	if (!vfxMeshSystem.RegisterInstanced(_material, _instanceCount, _sortPosition)) return;
}

void Gfx::DrawGrid3D(Vector3 _center, Quaternion _rotation, unsigned int _halfCellCount, float _cellSize, Vector4 _color)
{
	// ホットパスなのでログを出さない(溢れないようにする)
	if (!primitive3DSystem.RegisterGrid(_center, _rotation, _halfCellCount, _cellSize, _color)) return;
}

void Gfx::DrawWorldAxisGrid3D(Vector3 _center, unsigned int _halfCellCount, float _cellSize, Vector4 _xAxisColor, Vector4 _yAxisColor, Vector4 _zAxisColor)
{
	// ホットパスなのでログを出さない(溢れないようにする)
	if (!primitive3DSystem.RegisterWorldAxisGrid(_center, _halfCellCount, _cellSize, _xAxisColor, _yAxisColor, _zAxisColor)) return;
}

void Gfx::DrawAxis3D(Vector3 _origin, Quaternion _rotation, float _length, Vector4 _xColor, Vector4 _yColor, Vector4 _zColor)
{
	// ホットパスなのでログを出さない(溢れないようにする)
	if (!primitive3DSystem.RegisterAxis(_origin, _rotation, _length, _xColor, _yColor, _zColor)) return;
}

void Gfx::DrawModel(ModelHandle _model, Transform _transform)
{
	// 内部で指定版を呼び出して空ハンドルを指定することで内蔵を使う これで管理が一本化される
	DrawModel(_model, _transform, MaterialHandle{});
}

void Gfx::DrawModel(ModelHandle _model, Transform _transform, MaterialHandle _material)
{
	modelRenderSystem.Register(_model, _transform, _material);
}

void Gfx::DrawAnimatedModel(AnimInstanceHandle _handle, Transform _transform)
{// 内部で指定版を呼び出して空ハンドルを指定することで内蔵を使う これで管理が一本化される
	DrawAnimatedModel(_handle, _transform, MaterialHandle{});
}

void Gfx::DrawAnimatedModel(AnimInstanceHandle _handle, Transform _transform, MaterialHandle _material)
{
	modelRenderSystem.Register(_handle, _transform, _material);
}

bool Gfx::UpdateAnim(AnimInstanceHandle _handle, float _deltaTime)
{
	return animSystem.Update(_handle, _deltaTime);
}

bool Gfx::PlayAnim(AnimInstanceHandle _handle, int _clipIndex, bool _isLoop, float _playbackSpeed)
{
	return animSystem.Play(_handle, _clipIndex, _isLoop, _playbackSpeed);
}

bool Gfx::PlayRangeAnim(AnimInstanceHandle _handle, int _clipIndex, float _startTime, float _endTime, bool _isLoop, float _playbackSpeed)
{
	return animSystem.PlayRange(_handle, _clipIndex, _startTime, _endTime, _isLoop, _playbackSpeed);
}

bool Gfx::CrossFadeAnim(AnimInstanceHandle _handle, int _clipIndex, float _duration, bool _isLoop, float _playbackSpeed)
{
	return animSystem.CrossFade(_handle, _clipIndex, _duration, _isLoop, _playbackSpeed);
}

bool Gfx::ResumeAnim(AnimInstanceHandle _handle)
{
	return animSystem.ResumePlay(_handle);
}

bool Gfx::StopAnim(AnimInstanceHandle _handle)
{
	return animSystem.Stop(_handle);
}

bool Gfx::PauseAnim(AnimInstanceHandle _handle)
{
	return animSystem.Pause(_handle);
}

bool Gfx::IsFinishedAnim(AnimInstanceHandle _handle)
{
	return animSystem.IsFinished(_handle);
}

bool Gfx::SetAnimPlaybackSpeed(AnimInstanceHandle _handle, float _playbackSpeed)
{
	return animSystem.SetAnimPlaybackSpeed(_handle, _playbackSpeed);
}

bool Gfx::SetAnimRootMotionBone(AnimInstanceHandle _handle, int _boneIndex)
{
	return animSystem.SetRootMotionBone(_handle, _boneIndex);
}

Vector3 Gfx::ConsumeAnimRootMotion(AnimInstanceHandle _handle)
{
	Vector3 delta{ Vector3::Zero };
	if (!animSystem.ConsumeRootMotion(_handle, delta)) DEBUG_LOG_ERROR("Root Motionの移動量の取得に失敗しました\n");
	return delta;
}

bool Gfx::SetAnimRootMotionVertical(AnimInstanceHandle _handle, bool _isVertical)
{
	AnimInstanceData* data{ animSystem.Lookup(_handle) };
	if (!data)
	{
		DEBUG_LOG_ERROR("AnimInstanceHandleのlookupに失敗しました\n");
		return false;
	}

	data->isRootMotionVertical = _isVertical;
	return true;
}

bool Gfx::DestroyAnim(AnimInstanceHandle _handle)
{
	return animSystem.Destroy(_handle);
}

void Gfx::DrawTerrain(Vector3 _position, float _scale, float _tessFactor, float _heightScale, Vector4 _color, TexHandle _heightMap)
{
	terrainSystem.RegsterTerrain(_position, _scale, _tessFactor, _heightScale, _color, _heightMap, cameraSystem.GetViewProjectionMatrix());
}

void Gfx::SetBaseColor(ModelHandle _model, int _submeshIndex, Vector4 _color)
{
	ModelData* data{ GraphicsResourceManager::Instance().Lookup(_model) };
	if (!data) return;  // 無効ハンドルガード
	if (_submeshIndex < 0 || _submeshIndex >= data->subMeshes.size()) return;  // 範囲チェック
	data->subMeshes[_submeshIndex].material.baseColorFactor = _color;
}

void Gfx::SetTexture(ModelHandle _model, int _submeshIndex, TexHandle _texture)
{
	ModelData* data{ GraphicsResourceManager::Instance().Lookup(_model) };
	if (!data) return;  // 無効ハンドルガード
	if (_submeshIndex < 0 || _submeshIndex >= data->subMeshes.size()) return;  // 範囲チェック
	data->subMeshes[_submeshIndex].material.textures[MaterialTex::BaseColor] = _texture; // 外部テクスチャなのでownerTextureには追加しない
}

void Gfx::DrawPostEffect(MaterialHandle _material, PostEffectTiming _timing)
{
	postEffectSystem.Register(_material, _timing);
}

void Gfx::SetExposure(float _exposure)
{
	postEffectSystem.SetExposure(_exposure);
}

float Gfx::GetExposure()
{
	return postEffectSystem.GetExposure();
}

void Gfx::SetBloom(const BloomDesc& _desc)
{
	postEffectSystem.SetBloom(_desc);
}

BloomDesc Gfx::GetBloom()
{
	return postEffectSystem.GetBloom();
}

void Gfx::SetColorGrading(const ColorGradingDesc& _desc)
{
	postEffectSystem.SetColorGrading(_desc);
}

ColorGradingDesc Gfx::GetColorGrading()
{
	return postEffectSystem.GetColorGrading();
}

bool Gfx::SetModelAlphaMode(ModelHandle _model, int _subMeshIndex, ModelAlphaMode _alphaMode, float _alphaCutoff)
{
	ModelData* data{ GraphicsResourceManager::Instance().Lookup(_model) };
	if (!data)
	{
		DEBUG_LOG_ERROR("モデルの読み込みに失敗しました\n");
		return false;
	}
	if (_subMeshIndex < 0 || static_cast<std::size_t>(_subMeshIndex) >= data->subMeshes.size())
	{
		DEBUG_LOG_ERROR("サブメッシュ番号に不正な値が渡されました\n");
		return false;
	}
	if (_alphaCutoff < 0.0f || _alphaCutoff > 1.0f)
	{
		DEBUG_LOG_ERROR("AlphaCutoffは0.0 ~ 1.0の間で指定してください\n");
		return false;
	}

	Material& material{ data->subMeshes[static_cast<std::size_t>(_subMeshIndex)].material }; // 指定サブメッシュのマテリアルを取り出す

	// 公開型と内部型で対応させる
	switch (_alphaMode)
	{
	case ModelAlphaMode::Opaque:
		material.alphaMode = MaterialAlphaMode::Opaque;
		break;
	case ModelAlphaMode::Mask:
		material.alphaMode = MaterialAlphaMode::Mask;
		break;
	case ModelAlphaMode::Blend:
		material.alphaMode = MaterialAlphaMode::Blend;
		break;
	default:
		DEBUG_LOG_ERROR("不正なAlphaModeが渡されました AlphaMode : {}\n", static_cast<std::size_t>(_alphaMode));
		return false;
	}
	material.alphaCutoff = _alphaCutoff;
	return true;
}

VFXParticleKindHandle Gfx::RegisterVFXParticle(const VFXParticleDesc& _desc)
{
	return vfxPlaySystem.RegisterParticle(_desc);
}

VFXHandle Gfx::PlayVFX(VFXParticleKindHandle _particleKind, const Vector3& _position)
{
	return vfxPlaySystem.Play(_particleKind, _position);
}

bool Gfx::UpdateVFX(VFXHandle _handle, float _deltaTime)
{
	return vfxPlaySystem.Update(_handle, _deltaTime);
}

bool Gfx::SetVFXPosition(VFXHandle _handle, const Vector3& _position)
{
	return vfxPlaySystem.SetPosition(_handle, _position);
}

bool Gfx::IsFinishedVFX(VFXHandle _handle)
{
	return vfxPlaySystem.IsFinished(_handle);
}

bool Gfx::StopVFX(VFXHandle _handle, bool _immediate)
{
	return vfxPlaySystem.Stop(_handle, _immediate);
}

VFXMeshKindHandle Gfx::RegisterVFXMesh(const VFXMeshDesc& _desc)
{
	return vfxPlaySystem.RegisterMesh(_desc);
}

VFXHandle Gfx::PlayVFX(VFXMeshKindHandle _meshKind, const Vector3& _position, const Quaternion& _rotation)
{
	return vfxPlaySystem.Play(_meshKind, _position, _rotation);
}

bool Gfx::SetVFXTrailPoint(VFXHandle _handle, const Vector3& _left, const Vector3& _right)
{
	return vfxPlaySystem.SetTrailPoint(_handle, _left, _right);
}

void Gfx::DrawLODModel(std::span<const ModelLODLevel> _levels, ModelLODState& _state, const Transform& _transform, float _hysteresisDistance)
{
	if (!modelRenderSystem.RegisterLOD(_levels, _state, _transform, _hysteresisDistance)) return;
}

// 解放
void Gfx::Unload(TexHandle _handle)
{
	GraphicsResourceManager::Instance().Unload(_handle);
}

void Gfx::Unload(ModelHandle _handle)
{
	GraphicsResourceManager::Instance().Unload(_handle);
}

void Gfx::Unload(ShaderHandle _handle)
{
	GraphicsResourceManager::Instance().Unload(_handle);
}

void Gfx::Unload(MaterialHandle _handle)
{
	GraphicsResourceManager::Instance().Unload(_handle);
}

bool Gfx::SetMaterialTexture(MaterialHandle _material, std::size_t _slot, TexHandle _texture)
{
	return GraphicsResourceManager::Instance().SetMaterialTexture(_material, _slot, _texture);
}

bool Gfx::SetMaterialTexture(MaterialHandle _material, TexHandle _texture)
{
	return SetMaterialTexture(_material, 0, _texture);
}

bool Gfx::SetMaterialBuffer(MaterialHandle _material, std::size_t _slot, GPUBufferHandle _gpuBuffer)
{
	return GraphicsResourceManager::Instance().SetMaterialBuffer(_material, _slot, _gpuBuffer);
}

bool Gfx::SetMaterialBuffer(MaterialHandle _material, GPUBufferHandle _gpuBuffer)
{
	return SetMaterialBuffer(_material, 0, _gpuBuffer);
}
