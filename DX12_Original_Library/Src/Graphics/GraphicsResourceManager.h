#pragma once
#include <windows.h>
#include <d3d12.h>
#include <wrl/client.h>
#include <filesystem>
#include <vector>
#include <stack>
#include <deque>
#include "../Core/Handle/GPUBufferHandle.h"
#include "../Core/Handle/TexHandle.h"
#include "../Core/Handle/ModelHandle.h"
#include "../Core/Handle/ShaderHandle.h"
#include "../Core/Handle/MaterialHandle.h"
#include "../Core/Handle/RTHandle.h"
#include "../Core/Handle/ComputePipelineHandle.h"
#include "UploadSystem.h"
#include "GraphicsInternalType.h"
using Microsoft::WRL::ComPtr;
#pragma comment(lib, "d3d12.lib")

// 外部にDirectXTexが漏れるのを防ぐための前方宣言
namespace DirectX { class ScratchImage; struct TexMetadata; }
// 同様にcg_ltfが出ないようにするため
struct cgltf_texture_view;


// ShaderSystemやファサードがグラフィックリソース管理を意識せず使えるようにするクラス
class GraphicsResourceManager
{
public:
	// シングルトン化
	static GraphicsResourceManager& Instance()
	{
		static GraphicsResourceManager instance;
		return instance;
	}

	// 初期化処理
	bool Setup(ID3D12Device* _device);

	// 終了処理
	void Shutdown();

	// EndFrame時にFence値を構造体へ
	void CommitPendingRelease(UINT64 _submittedFenceValue);

	// GPUが完了した時に溜まっている解放待ちを解放する処理
	void CollectDeferredReleases(UINT64 _completedFenceValue);

	// 予約済みの転送命令を開いているCommandListへ記録する
	bool RecordPendingUploads(ID3D12GraphicsCommandList* _commandList);

	// 転送命令の送信後Signalに成功したFence値を関連付ける
	bool CommitSubmittedUploads(UINT64 _submittedFenceValue);

	// GPU完了済みへの転送用Pageを再利用可能にする
	void CollectCompletedUploads(UINT64 _completedFenceValue);

	// 記録済みでまだFenceと関連付けていない転送があるかチェック
	bool HasRecordedUploads() const;

	// 頂点バッファの作成(Map->UnMapの固定)
	VertexBuffer CreateVertexBuffer(const void* _data, UINT _dataSize, UINT _strideSize);

	// 頂点バッファの作成(Mapしっぱなしで動的に確保を行う)
	VertexBuffer CreateDynamicVertexBuffer(const void* _data, UINT _dataSize, UINT _strideSize);

	// バッファを作るのはなく、確保とMapのみする関数
	DynamicBuffer CreateDynamicBuffer(UINT _dataSize);

	// インデックスバッファの作成
	IndexBuffer CreateIndexBuffer(const void* _data, UINT _dataSize, UINT _indexCount);

	// 定数バッファの作成
	ConstantBufferData CreateConstantBuffer(const void* _data, UINT _dataSize);

	// ファイル名を引数に画像をロードする関数
	TexHandle LoadTexture(const char* _filePath, bool _isData);

	// バイト列をもとに画像を持ってくる
	TexHandle LoadTextureFromMemory(const void* _data, size_t _size, bool _isData);

	// ファイル名を引数にモデルをロードする関数
	ModelHandle LoadModel(const char* _filePath);

	// 指定サイズのオフスクリーン描画先を作成する
	RTHandle CreateRenderTarget(UINT _width, UINT _height, DXGI_FORMAT _format);

	// StructuredBufferを作成して台帳へ記録する(初期データ無しならnullptrと0にする)
	GPUBufferHandle CreateGPUBuffer(const GPUBufferDesc& _desc, const void* _initialData = nullptr, std::size_t _initialDataSize = 0);

	// 内部でGPUから読み書き可能なTextureを作成して台帳に記録する
	TexHandle CreateUAVTexture(const TextureDesc& _desc);

	// 同期ReadbackによってComputeの計算結果を返す GPUが終わるまでCPUが止まる、同じフレームのDispatchの結果は読めないことに注意
	bool ReadBackBuffer(GPUBufferHandle _handle, void* _dst, std::size_t _size);

	// コンパイル済みのShaderをShader台帳へ登録する
	ShaderHandle RegisterShader(ShaderUsage _usage, ShaderStage _stage ,ComPtr<ID3DBlob> _shaderBlob);

	// 作成済みPSOをMaterial台帳へ登録する(RegisterMaterialは外部Shaderから生成したPSOを登録するカスタム関数として登録)
	MaterialHandle RegisterMaterial(ShaderHandle _shader, ComPtr<ID3D12PipelineState> _pipelineState, const MaterialRenderState& _renderState);

	// 既存Materialを複製する VFXの再生枠ごとに別の粒子Bufferを紐づけるため使う
	MaterialHandle CloneMaterial(MaterialHandle _source);

	// Materialへユーザーパラメータのバイト列を保存する
	bool SetMaterialParameter(MaterialHandle _material, std::size_t _slot, const void* _data, std::size_t _dataSize);

	// Materialへユーザーが持ってきたTextureを保存する
	bool SetMaterialTexture(MaterialHandle _material, std::size_t _slot, TexHandle _texture);

	// Materialへユーザーが持ってきたBufferを保存する
	bool SetMaterialBuffer(MaterialHandle _material, std::size_t _slot, GPUBufferHandle _gpuBuffer);

	// 作成済みPSOとRootSignatureをComputePipeline台帳へ登録する
	ComputePipelineHandle RegisterComputePipeline(ComputePipelineData _data);

	// Handleをindex部分と世代部分に分ける
	TextureData* Lookup(TexHandle _handle);
	ModelData* Lookup(ModelHandle _handle);
	RenderTargetData* Lookup(RTHandle _handle);
	ShaderData* Lookup(ShaderHandle _handle);
	MaterialData* Lookup(MaterialHandle _handle);
	ComputePipelineData* Lookup(ComputePipelineHandle _handle);
	GPUBufferData* Lookup(GPUBufferHandle _handle);


	// リソースを解放する
	void Unload(TexHandle _handle);
	void Unload(ModelHandle _handle);
	void Unload(RTHandle _handle);
	void Unload(ShaderHandle _handle);
	void Unload(MaterialHandle _handle);
	void Unload(ComputePipelineHandle _handle);
	void Unload(GPUBufferHandle _handle);

#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	// 同じPSOを使っている全部のMaterialとComputePipelineのPSOを入れ替える 古い方はGPUが使い終わってから解放する 使っている物が無ければfalse
	bool ReplacePipelineState(const ComPtr<ID3D12PipelineState>& _old, const ComPtr<ID3D12PipelineState>& _new);
	// 台帳にあるコンパイル済みのShaderを入れ替える もう破棄されていれば何もしない
	void ReplaceShaderBlob(const ComPtr<ID3DBlob>& _old, const ComPtr<ID3DBlob>& _new);
#endif

	// Texture若しくはBufferを分解して空だったらnullSRV,Lookupに失敗したらTextureならErrorTextureを返すbufferなら空
	D3D12_GPU_DESCRIPTOR_HANDLE ResolveMaterialResourceSRV(MaterialResourceSlot _resourceSlot);
	// デフォルト用の白テクスチャを取得する
	TexHandle GetDefaultTexture() const { return defaultTexture; }
	// エラー用のピンクテクスチャを取得する
	TexHandle GetErrorTexture() const { return errorTexture; }
	// 法線マップが無い時に使う平らな法線のテクスチャを取得する
	TexHandle GetFlatNormalTexture() const { return flatNormalTexture; }
private:
	// コンストラクタ
	GraphicsResourceManager() = default;

	// コピー禁止
	GraphicsResourceManager(const GraphicsResourceManager& _other) = delete;
	GraphicsResourceManager& operator =(const GraphicsResourceManager& _other) = delete;

	// GPUテクスチャ作成からレジストリ登録まで行うヘルパー
	TexHandle CreateTextureFromScratch(const DirectX::ScratchImage& _scratch, const DirectX::TexMetadata& _meta);

	// テクスチャの種類を受け取りuri/bufferviewを探索してロードするヘルパー
	TexHandle LoadTextureFromGltf(const cgltf_texture_view& _texView, const  std::filesystem::path& _modelDir, bool _isData);
	
	// 内部で使うメタテクスチャを作成するヘルパー(Initializeで作成用)
	TexHandle CreateMetaTexture(Vector3 _color);

private:
	ID3D12Device* device{ nullptr }; // Initializeでデバイスを受け取って保持する
	UploadSystem uploadSystem{}; // リソースの初期転送と転送用メモリを管理

	TexHandle defaultTexture; // デフォルトの白テクスチャ
	TexHandle errorTexture; // エラー用のピンクテクスチャ
	TexHandle flatNormalTexture; // 法線マップが無い時に使う平らな法線のテクスチャ
	DescriptorHandle nullTexSRV{}; // ユーザー定義TextureのSRVが未入力だった場合に使われるSRV
	DescriptorHandle nullBufferSRV{}; // ユーザー定義BufferのSRVが未入力だった場合に使われるSRV

	std::vector<TextureSlot> texSlots; // テクスチャリソースのスロット
	std::vector <ModelSlot> modelSlots; // モデルリソースのスロット
	std::vector<RenderTargetSlot> rtSlots; // RenderTargetのスロット
	std::vector<ShaderSlot> shaderSlots; // シェーダーのスロット
	std::vector<MaterialSlot> materialSlots; // materialのスロット
	std::vector<ComputePipelineSlot> computePipelineSlots; // ComputePipelineの管理スロット
	std::vector<GPUBufferSlot> gpuBufferSlots; // GPUBufferのスロット

	std::stack<int> texFreeList; // テクスチャリソースのフリーリスト
	std::stack<int> modelFreeList; // モデルリソースのフリーリスト
	std::stack<int> renderTargetFreeList; // RenderTargetのフリーリスト
	std::stack<int> shaderFreeList; // Shaderのフリーリスト
	std::stack<int> materialFreeList; // materialのフリーリスト
	std::stack<int> computePipelineFreeList; // ComputePSOのフリーリスト
	std::stack<int> gpuBufferFreeList; // GPUBufferのフリーリスト

	DeferredReleaseBatch pendingRelease{}; // まだEndFrameしていないのでFence値が決まっていない荷物
	std::deque<DeferredReleaseBatch> deferredReleases{}; // EndFrame済みでGPU完了を待っている荷物
};
