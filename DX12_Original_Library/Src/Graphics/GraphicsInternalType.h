#pragma once
#include <d3d12.h>
#include <wrl/client.h>
#include <vector>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include "GraphicsType.h"
#include "../Math/TSMath.h"
#include "../Core/Handle/TexHandle.h"
#include "../Core/Handle/ModelHandle.h"
#include "../Core/Handle/MaterialHandle.h"
#include "GraphicsInternalConstant.h"
using Microsoft::WRL::ComPtr;

// 描画関連で汎用的に使う型を定義する

	// ライブラリ内蔵Shaderを識別するID
enum class BuiltinShaderID : size_t
{
	ShapeVS,
	ShapePS,

	Primitive3DVS,
	Primitive3DUnlitPS,
	Primitive3DLitPS,

	ModelVS,
	ModelPS,
	ModelShadowVS,

	TextureVS,
	TexturePS,

	TerrainVS,
	TerrainHS,
	TerrainDS,
	TerrainPS,

	PostEffectVS,
	PostEffectPS,

	VFXVS,

	ModelGBufferPS,
	TerrainGBufferDS,
	TerrainGBufferPS,
	DeferredLightingPS,
	RenderDebugPS,
	ToneMappingPS,
	BloomPrefilterPS,
	BloomDownsamplePS,
	BloomUpsamplePS,

	Count,

	// Shaderを使用しない場合用
	None = Count
};

// heapの種類
enum class HeapKind
{
	CBV_SRV_UAV, // GPU可視
	RTV, // 描画先
	DSV, // 深度
};

// 規定のパイプラインステートを選ぶためのID
enum class PipelineID
{
	Sprite, // 画像
	Model, // 3Dモデル	
	ModelShadow, // 光源視点でモデルの深度だけを描画
	ModelDoubleSided, // モデルの両面描画 
	ModelBlend, // ブレンド状態のモデル描画
	ModelBlendDoubleSided, // ブレンド状態のモデルの両面描画
	ShapeFill, //  2D基本図形塗りつぶし
	ShapeWire, // 2D基本図形ワイヤー
	Primitive3DFill, // 3D基礎図形塗りつぶし
	Primitive3DMeshWire, // 3D基礎図形メッシュをワイヤー表示
	Primitive3DDebugLine, // あたり判定可視化用のLineList
	TerrainWire, // テッセレーションデモ
	PostEffect, // シーンRTを画面へ描画するPSO
	ModelGBuffer, // モデルをGBufferへ描画
	ModelGBufferDoubleSided, // モデルをGBufferへ両面描画
	TerrainGBuffer, // TerrainをGBufferへ描画
	DeferredLighting, // GBufferと深度から画面全体を照らす
	RenderDebug, // 描画の途中の画像を見やすい色に変える
	ToneMapping, // HDRのシーンRTを画面に出せる0～1の範囲へ収める
	ToneMappingSceneColor, // ToneMappingの後にもPostEffectがある時に途中の画像へ書く
	SpriteFinalOutput, // ToneMappingの後の画面へ描画する前面の画像
	BloomPrefilter, // シーンを半分に縮めながら明るい分だけを取り出す
	BloomDownsample, // 半分に縮める
	BloomUpsample, // 広げながら1つ大きい画像へ足す
	Count,
};

// 規定のルートシグネチャを選ぶためのID
enum class RootSigID
{
	Texture, // 画像用
	Model, // 3Dモデル
	Shape, // 2D基本形状
	Primitive3D, // インスタンシング対応3D基礎図形
	Terrain, // テッセレーションデモ
	PostEffect, // シーンRTのSRVのPSから読むためのルートシグネチャ
	Compute, // Compute計算を行う
	VFX, // VFX用
	DeferredLighting, // GBufferと深度を読むライティング用
	Count,
};

// Compute用RootParameter番号
enum class ComputeRootParameter : UINT
{
	ConstantBuffer, // b0
	InputBuffer, // 入力スロットの先頭ここからSRV数分を使用
	OutputBuffer = static_cast<UINT>(InputBuffer) + static_cast<UINT>(MAX_COMPUTE_SRV_COUNT), // 入力スロットの直後から出力スロットを配置する
	Count = static_cast<UINT>(OutputBuffer) + static_cast<UINT>(MAX_COMPUTE_UAV_COUNT),
};

// ブレンドモードの設定
enum class BlendMode
{
	Opaque, // 不透明
	Alpha,  // 透明度計算含み
	Additive, // 加算合成
	Count,
};

// セマンティクス設定を選択するためのもの
enum class InputLayout
{
	None, // なし(ポストエフェクト等に対応させるため)
	Texture, // 画像(position + uv)
	Sprite, // 画像(position + uv + color)
	Model, // 3Dモデル
	Shape, // 2D形状
	Primitive3D, // 3D基礎図形
	VFX, // VFX用
	Count,
};

// GraphicsPipelineが色を書き込むRenderTargetの設定
enum class ColorTargetParam
{
	SceneColor, // 通常の画面色へ出力する
	None,       // ShadowPassなど、色を出力せず深度だけ書き込む
	GBuffer, // Deferred用のGBuffer(BaseColor+Metallic、法線+Roughness)の2枚と、発光を書く画面の色へ出力する
	FinalOutput, // 最終的な出力先
	Count,
};

// 深度を表す
enum class DepthParam
{
	None, // 深度計算なし
	ReadWrite, // 読み込み書き込みができる
	ReadOnly, // 読み込みだけ
	ShadowWrite, // D32_FLOATのShadowMapへ書き込む
	Count,
};

// DescriptorTabel内の1レンジ
struct DescriptorRangeDesc
{
	D3D12_DESCRIPTOR_RANGE_TYPE type{ D3D12_DESCRIPTOR_RANGE_TYPE_SRV }; // リソースの種類
	UINT numDescriptors{ 1 }; // 個数
	UINT baseShaderRegister{ 0 }; // 開始レジスタ番号
	UINT registerSpace{ 0 }; // レジスタの空間区切り
	UINT offset{ D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND }; // オフセット
};

// ルートパラーメータ1つ
struct RootParamDesc
{
	D3D12_ROOT_PARAMETER_TYPE type{ D3D12_ROOT_PARAMETER_TYPE_CBV }; // 種類 : デフォルトはCBV
	D3D12_SHADER_VISIBILITY visibility{ D3D12_SHADER_VISIBILITY_ALL }; // アクセスできる範囲
	// CBV/SRV/UAV,Constant用
	UINT shaderRegister{ 0 };
	UINT registerSpace{ 0 };
	UINT num32BitValues{ 0 };

	// DescriptorTableの場合のみ使用
	std::vector<DescriptorRangeDesc> ranges{};
};

// RootSignature全体の設定
struct RootSignatureDesc
{
	RootSigID rootSignatureID{RootSigID::Count}; // IDを無効値として設定する

	std::vector<RootParamDesc> parameters{}; // パラメータ
	std::vector<D3D12_STATIC_SAMPLER_DESC> staticSamplers{}; // サンプラー

	D3D12_ROOT_SIGNATURE_FLAGS flags{ D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT };
};

// GraphicsのPSO生成時に使う設定構造体
struct GraphicsPipelineDesc
{
	RootSigID rootSignatureID{ RootSigID::Count }; // ルートシグネチャの鍵
	PipelineID pipelineID{PipelineID::Count}; // パイプラインステートの鍵
	// 内蔵Shaderを指定する
	BuiltinShaderID  vs{ BuiltinShaderID::None }; // 頂点シェーダー
	BuiltinShaderID ps{ BuiltinShaderID::None }; // ピクセルシェーダー
	BuiltinShaderID hs{ BuiltinShaderID::None }; // ハルシェーダー
	BuiltinShaderID ds{ BuiltinShaderID::None }; // ドメインシェーダー
	BuiltinShaderID gs{ BuiltinShaderID::None }; // ジオメトリシェーダー
	InputLayout layout{ InputLayout::None }; // 入力レイアウト
	BlendMode blend{ BlendMode::Opaque }; // ブレンドモード
	DepthParam depth{ DepthParam::None }; // 深度設定
	ColorTargetParam colorTarget{ ColorTargetParam::SceneColor }; // PSOが色用RenderTargetを持つかを指定する
	D3D12_CULL_MODE cullMode{ D3D12_CULL_MODE_NONE }; // カリング
	D3D12_PRIMITIVE_TOPOLOGY_TYPE topology{ D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE }; // 形状
	D3D12_FILL_MODE fillMode{ D3D12_FILL_MODE_SOLID }; // fillモード
	bool frontCounterClockwise{ false };  // どちらを表にするかtrue = 反時計回り
	INT depthBias{ D3D12_DEFAULT_DEPTH_BIAS }; // ShadowMapなど深度を書き込む位置を定数分奥へずらす
	float depthBiasClamp{ D3D12_DEFAULT_DEPTH_BIAS_CLAMP }; // DepthBiasへ設定できる最大値 0は制限なし
	float slopeScaledDepthBias{ D3D12_DEFAULT_SLOPE_SCALED_DEPTH_BIAS }; // ポリゴンの傾きに応じて深度を追加でずらす
};

// 書き込みを行うためのCPUハンドルと読み取るためのGPUハンドルとそのインデックスをまとめたハンドル
struct DescriptorHandle
{
	D3D12_CPU_DESCRIPTOR_HANDLE cpu{}; // CPUハンドル
	D3D12_GPU_DESCRIPTOR_HANDLE gpu{}; // GPUハンドル
	UINT index{ INVALID_INDEX }; // インデックス(デフォルトは無効値)

	// 無効値か確かめる関数
	bool IsValid() const { return index != INVALID_INDEX; }
};

// テクスチャの情報をまとめた構造体
struct TextureData
{
	ComPtr<ID3D12Resource> resource; // テクスチャリソース
	DescriptorHandle srvHandle; // ShaderResourceViewハンドル
	DescriptorHandle uavHandle; // Computeから出力する際に使う
	int width{ 0 }; // 画像の横幅
	int height{ 0 }; // 画像の縦幅
	D3D12_RESOURCE_STATES currentState{ D3D12_RESOURCE_STATE_COMMON }; // 記録した使用状態
};

// 頂点バッファ一つ分の情報をまとめた構造体
struct VertexBuffer
{
	ComPtr<ID3D12Resource> resource; // リソースオブジェクト
	D3D12_VERTEX_BUFFER_VIEW vertexView{}; // 頂点バッファビュー
	UINT sizeInBytes{ 0 }; // バッファ全体のサイズ
	void* mappedPtr{ nullptr }; // CPUハンドルを入れるマップしたポインタ
};

// インデックスバッファとしての情報をまとめた構造体
struct IndexBuffer
{
	ComPtr<ID3D12Resource> resource; // リソースオブジェクト
	D3D12_INDEX_BUFFER_VIEW indexView{}; // インデックスバッファビュー
	UINT indexCount{ 0 }; // インデックスの数
};

// 定数バッファを作成したら返ってくる構造体
struct ConstantBufferData
{
	ComPtr<ID3D12Resource> resource; // リソースオブジェクト
	void* mappedPtr{nullptr}; // マップしたポインタ(CPUハンドルを入れる)
	DescriptorHandle cbvHandle; // シェーダーにバインドするためのハンドル
};

// RootCBV等に使える汎用的なDescriptorを通さない構造体
struct DynamicBuffer
{
	ComPtr<ID3D12Resource> resource; // リソースオブジェクト
	void* mappedPtr{ nullptr }; // マップしたポインタ(CPUハンドル)
};

// 頂点定義
struct TexVertex
{
	float position[3]; // 座標
	float uv[2]; // uv座標 
};

// 頂点定義
struct SpriteVertex
{
	float position[3]; // 画面座標
	float uv[2];       // テクスチャUV
	float color[4];    // Tintカラーと透明度
};

// 頂点定義
struct ShapeVertex
{
	float position[3];
	float color[4];
};

// 管理するスロット(実体と世代で管理するResourceManagerにfreelistがあるので占有しているかのフラグはなし)
struct TextureSlot
{
	TextureData data; // 実体
	uint32_t generation{ 0 }; // 世代
};

// 頂点内のデータを定義する構造体(Vectorを付けるとalignasによりoffsetがずれるため使わない)
struct ModelVertex
{
	float position[3]; // 位置
	float normal[3]; // 法線
	std::int8_t tangent[4]; // 接線(xyz)と従法線の向きの符号(w) -1~1を-127~127へ詰めた値 接線が無い頂点は全部0
	float uv[2]; // uv
	float weight[4]; // ボーンの重み
	uint32_t bones[4]; // ボーン
};
// PipelineFactory.cppのMODEL_LAYOUTと同じ大きさか確かめる
static_assert(sizeof(ModelVertex) == 68, "ModelVertexの大きさが入力レイアウトとずれています");

// 3D基礎図形の単位メッシュを構成する頂点
struct Primitive3DVertex
{
	float position[3]; // 単位メッシュのローカル座標
	float normal[3]; // 法線
};

// 3D基礎図形の個体ごとに異なるデータ
struct Primitive3DInstanceData
{
	Mat4x4 world{ Mat4x4::Identity }; // 単位メッシュを配置するWorld行列
	Mat4x4 worldInverseTranspose{ Mat4x4::Identity }; // 非均一スケールでも法線を正しく変換するための逆転置行列
	Vector4 color{ 1.0f, 1.0f, 1.0f, 1.0f }; // 個体ごとの色
};

// 1フレーム中の全基礎図形で共有するデータ
struct Primitive3DFrameData
{
	Mat4x4 viewProjection{ Mat4x4::Identity };
};
// C++とHLSLのメモリ配置が食い違った場合、コンパイル時に発見する
static_assert(sizeof(Primitive3DVertex) == 24);
static_assert(sizeof(Primitive3DInstanceData) == 144);
static_assert(sizeof(Primitive3DFrameData) == 64);

namespace MaterialTex 
{
	// intの暗黙変換を行うため通常のenum
	enum
	{
		BaseColor,
		Normal,
		MetallicRoughness,
		Emissive,
		Count,
	};
}

// materialの定数バッファ
struct MaterialCB
{
	// パディング = 16byteに調整するための変数
	Vector4 baseColorFactor{ 1.0f, 1.0f, 1.0f, 1.0f }; // 拡散色(デフォルトは白)
	float metallic{ 1.0f }; //　金属度
	float roughness{ 1.0f }; // 粗さ
	float normalStrength{ 0.0f }; // 法線マップの強さ 0は法線マップを使わない
	float pad1{ 0.0f };
	Vector3 emissiveFactor{ 0.0f, 0.0f, 0.0f }; // 自己発光色 Vector3はalignas(16)で16byteになるので後ろの4byteがシェーダーのpad2に当たる
	std::uint32_t alphaMode{ 0 }; // αモード設定
	float alphaCutoff{ 0.5f }; // Maskにおいてどの値から切り捨てるか
	float pad3{ 0.0f };
	float pad4{ 0.0f };
};

// materialCB検査
static_assert(sizeof(MaterialCB) % 16 == 0, "MaterialCBは16byte境界に合わせる必要があります");
// シェーダーのModelContract.hlsliのMaterialCBと同じ位置に並んでいるか 大きさだけでは並びのずれを止められないので欄ごとに確かめる
static_assert(offsetof(MaterialCB, metallic) == 16, "MaterialCBのmetallicの位置がシェーダーとずれています");
static_assert(offsetof(MaterialCB, normalStrength) == 24, "MaterialCBのnormalStrengthの位置がシェーダーとずれています");
static_assert(offsetof(MaterialCB, emissiveFactor) == 32, "MaterialCBのemissiveFactorの位置がシェーダーとずれています");
static_assert(offsetof(MaterialCB, alphaMode) == 48, "MaterialCBのalphaModeの位置がシェーダーとずれています");
static_assert(offsetof(MaterialCB, alphaCutoff) == 52, "MaterialCBのalphaCutoffの位置がシェーダーとずれています");
static_assert(sizeof(MaterialCB) == 64, "MaterialCBの大きさがシェーダーとずれています");

// cgltfのデータを読み込み時にこのライブラリのMaterialAlphaモードへ変える
enum class MaterialAlphaMode : std::uint32_t
{
	Opaque = 0,
	Mask = 1,
	Blend = 2,
	Additive = 3,
};
// Modeが半透明かのヘルパー
inline bool IsTranslucent(MaterialAlphaMode _alphaMode)
{
	if (_alphaMode == MaterialAlphaMode::Blend || _alphaMode == MaterialAlphaMode::Additive) return true;
	return  false;
}

// material内部のテクスチャ情報等を持つ
struct PBRMaterialData
{
	TexHandle textures[MaterialTex::Count]{}; // テクスチャ群
	Vector4 baseColorFactor{ 1.0f, 1.0f, 1.0f, 1.0f }; // 拡散色(デフォルトは白)
	float metallic{ 1.0f }; //　金属度
	float roughness{ 1.0f }; // 粗さ
	Vector3 emissiveFactor{ 0.0f, 0.0f, 0.0f }; // 自己発光色
};

// このmaterialの描画状態を持つ
struct MaterialRenderState
{
	bool doubleSided{ false }; // 両面描画か
	MaterialAlphaMode alphaMode{ MaterialAlphaMode::Opaque }; // Alphaモード
	float alphaCutoff{ 0.5f }; // AlphaModeのMaskにおいてα値がどこ未満なら捨てるかの値
};

// material本体
struct Material
{
	TexHandle textures[MaterialTex::Count]; // テクスチャ群
	Vector4 baseColorFactor{ 1.0f, 1.0f, 1.0f, 1.0f }; // 拡散色(デフォルトは白)
	float metallic{ 1.0f }; //　金属度
	float roughness{ 1.0f }; // 粗さ
	float normalScale{ 1.0f }; // glTFのmaterialに書かれた法線マップの強さ 接線が無いサブメッシュは0
	Vector3 emissiveFactor{ 0.0f, 0.0f, 0.0f }; // 自己発光色
	bool doubleSided{ false }; // 両面描画を行うか
	MaterialAlphaMode alphaMode{ MaterialAlphaMode::Opaque }; // Alphaモード
	float alphaCutoff{ 0.5f }; // AlphaModeのMaskにおいてα値がどこ未満なら捨てるかの値
};

// サブメッシュ単位の構造体
struct SubMesh
{
	VertexBuffer vertexBuffer; // 頂点バッファ
	IndexBuffer indexBuffer; // インデックスバッファ(この中にIndexCountがあるためそれを使う)
	Material material; // glTFから読み込んだモデル本体のmaterial
	MaterialHandle materialOverride{}; // ユーザーが上書きしたmaterial
};

// ボーン一つ分のデータを持つ
struct Bone
{
	int parentIndex{ -1 }; // 親ボーンのIndex(Rootは-1)
	Mat4x4 inverseBindMatrix; // IBM行列(gltfから読む。頂点をバインドポーズのボーン原点から見た位置へ戻す)
	Mat4x4 localPose; // ボーンのローカル姿勢行列(親から見た相対、アニメーションで更新される)

	// バインドポーズのTRS(animationされないボーンの初期値に使う)
	Vector3 bindTranslation{ Vector3::Zero };
	Quaternion bindRotation{ Quaternion::Identity };
	Vector3 bindScale{ Vector3::Zero };
	std::string name{}; // Bone名
};

// アニメーションのパスを明示的に出せるようにする名前空間
namespace AnimPath {
	enum
	{
		Translation ,
		Rotation,
		Scale
	};
}

// アニメーションの１本分のチャンネル
struct AnimChannel
{
	int boneIndex{ -1 }; // どのボーンか
	int path{ 0 }; // どの扱い方をするか
	std::vector<float> times; // 時刻配列(キーフレームの時刻)
	std::vector<Vector4> values; // 値配列(T/Sはxyz + あまり, Rはxyzw)
};

// アニメーション本体のデータ
struct Animation
{
	std::string name; // アニメーションの名前
	float duration{ 0.0f }; // アニメーションの長さ(時刻の最大値)
	std::vector<AnimChannel> channels; // アニメーションのチャンネル配列
};

// Boneの子になっているBoneではないNode
struct ModelSocket
{
	std::string name{}; // 名前
	int boneIndex{ -1 }; // boneの番号
	Mat4x4 localToBone{ Mat4x4::Identity }; // このnodeの空間からboneの空間への変換
};

// モデルそのものを構成する構造体
struct ModelData
{
	std::vector<SubMesh> subMeshes; // 構成するサブメッシュ
	std::vector<Bone> bones; // 構成するボーン
	std::vector<Animation> animations; // 構成するアニメーション
	Mat4x4 skeletonRoot{ Mat4x4::Identity }; // Armature変換用(ルートの親)
	std::vector<TexHandle> ownedTextures; // モデル読み込み時にこのモデル用としてResourceManagerが用意したTexture群
	std::vector<ModelSocket> sockets; // Boneに付いているnode
};

// 行列にする前のBone1本分のローカル姿勢
struct  AnimBoneLocalPose
{
	Vector3 translation{ Vector3::Zero };
	Quaternion rotation{ Quaternion::Identity };
	Vector3 scale{ Vector3::One };
};

// アニメーションブレンド中に必要な遷移元の再生状態
struct AnimationBlendState
{
	int sourceAnim{ -1 }; // 遷移元のクリップ番号
	float sourceTime{ 0.0f }; // 遷移元のクリップの現在時刻

	// PlayRangeで指定された遷移元の再生区間
	float sourceStartTime{ 0.0f }; 
	float sourceEndTime{ 0.0f };

	// 遷移元もブレンド中に再生を続けるための速度
	float sourcePlaybackSpeed{ 1.0f };

	// ブレンド開始から経過した時間
	float elapsedTime{ 0.0f };

	// ブレンドが完了するまでの時間
	float duration{ 0.0f };

	// 遷移元のループ設定
	bool sourceIsLoop{ true };
	// 現在クロスフェード中か
	bool isActive{ false };

	// 遷移元がクリップではなく割り込んだ瞬間の姿勢か
	bool isFromSnapshot{ false };
};

// 個体ごとのアニメーションの状態
struct AnimInstanceData
{
	ModelHandle modelHandle; // どのモデルかを判別するハンドル
	std::vector<Mat4x4> globalPoses; // この個体の現在のボーン姿勢
	std::vector<Mat4x4> skinningMatrices; // スキニング行列
	int currentAnim{ 0 }; // 現在のアニメーション
	float currentTime{ 0.0f }; // 再生時刻
	float playbackStartTime{ 0.0f }; // 再生開始時刻
	float playbackEndTime{ 0.0f }; // 再生終了時刻
	float playbackSpeed{ 1.0f }; // 再生速度(負数にすると逆再生)
	bool isPaused{ false }; // 再生停止か
	bool isLoop{ true };       // 最後まで行ったら先頭へ戻すか
	bool isPlaying{ false };   // 現在時間を進めるか
	bool isFinished{ false };  // 非ループ再生が最後まで到達したか
	AnimationBlendState blend{}; // 現在行っているアニメーションブレンドの状態
	std::vector<AnimBoneLocalPose> blendSnapshot{}; // クロスフェード中に割り込まれた瞬間の混ざった姿勢
	int rootMotionBone{ -1 }; // Root Motionを取り出すBone(-1なら取り出さない)
	Vector3 rootMotionDelta{ Vector3::Zero }; // まだ受け取られていない水平の移動量(モデル空間)
	bool isRootMotionVertical{ false }; // RootMotionでY軸位置を取り出すか
}; 

struct AnimInstanceSlot
{
	AnimInstanceData data{}; // 個体ごとの再生状態
	uint32_t generation{ 0 }; // 古いハンドルを見分ける世代
};

// 管理するスロット
struct ModelSlot
{
	ModelData data; // 実体
	uint32_t generation{ 0 }; // 世代
};

// TerrainのCB
struct TerrainCB
{
	Mat4x4 mvp{ Mat4x4::Identity }; // mvp行列
	Vector4 color{ 1.0f, 1.0f, 1.0f, 1.0f }; // 色
	float heightScale{ 1.0f }; // 高さ具合
	float tessFactor{ 4.0f }; // 分割係数
	float horizontalScale{ 1.0f }; // XZ方向の大きさ(HeightMapの傾きから法線を求めるために使う)
	float padding{};
};

// VFX描画に必要なCB
struct VFXFrameCB
{
	Mat4x4 viewProjection{ Mat4x4::Identity }; // vp行列
	float cameraUp[4]{ 0.0f, 0.0f, 0.0f, 0.0f }; // カメラ上方向
	float cameraRight[4]{ 0.0f, 0.0f, 0.0f, 0.0f }; // カメラ右方向
};

// オフスクリーン描画先1個分
struct RenderTargetData
{
	ComPtr<ID3D12Resource> resource{}; // 画像を保持するgpuリソース
	DescriptorHandle rtvHandle{}; // RenderTargetとして書き込むview
	DescriptorHandle srvHandle{}; // Shaderから読み込むview
	UINT width{ 0 }; // 横幅
	UINT height{ 0 }; // 縦幅
};

// RenderTarget管理スロット
struct RenderTargetSlot
{
	RenderTargetData data{}; // 実データ
	uint32_t generation{ 0 }; // 世代
};

// Shader一つ分の実データ
struct ShaderData
{
	ShaderUsage usage{ ShaderUsage::PostEffect }; // 一旦ポストエフェクト
	ShaderStage stage{ ShaderStage::Pixel };
	ComPtr<ID3DBlob> blob{};
};

// Shaderを管理するスロット
struct ShaderSlot
{
	ShaderData data{};
	uint32_t generation{ 0 }; // 世代
};

// Materialユーザーパラメータの1Slot分
struct MaterialParameterBlock
{
	std::array<std::byte, MAX_MATERIAL_PARAMETER_SIZE> parameterData{}; // SetMaterialParameterで設定されたCPU側のパラメータ保管庫GPUへ送るまではここで保持
	size_t parameterSize{ 0 }; // ユーザーが渡した実際のデータサイズ
	bool hasParameter{ false }; // 一度でもパラメータが設定されたか
};

// TextureとGPUBufferを持つVFXParticleで扱うslot
struct MaterialResourceSlot
{
	TexHandle texture{};
	GPUBufferHandle gpuBuffer{};

	bool operator==(const MaterialResourceSlot& _other) const
	{
		return texture == _other.texture && gpuBuffer == _other.gpuBuffer;
	}

	bool operator!=(const MaterialResourceSlot& _other) const
	{
		return !(*this  == _other);
	}
};

using MaterialParameterSet = std::array<MaterialParameterBlock, MATERIAL_PARAMETER_SLOT_COUNT>;
using MaterialResourceSet = std::array<MaterialResourceSlot, MATERIAL_RESOURCE_PARAMETER_SLOT_COUNT>;

// PSOの状態が内蔵か外部Shaderから作られたものかを設定する
enum class MaterialPipelineSource
{
	Builtin,
	Custom,
};

// material一つ分の実データ
struct MaterialData
{
	ShaderUsage usage{ ShaderUsage::PostEffect }; // Shaderがどの描画カテゴリだったか
	ComPtr<ID3D12PipelineState> pipelineState{}; // Shaderと用途ごとのPSO設定から生成したもの(内蔵PSOならShaderSystemでIDから生成するが外部はそのIDに登録できないのでmaterialが直接持つ)
	ComPtr<ID3D12PipelineState> gbufferPipelineState{}; // DeferredでGBufferへ書くPSO 空ならライティングの後にpipelineStateで描く
	ComPtr<ID3D12PipelineState> finalOutputPipelineState{}; // 最後の描き先へ描くPSO 前面SpriteとPostEffectで使う 他は空
	MaterialPipelineSource pipelineSource{ MaterialPipelineSource::Builtin }; // PSOの状態
	MaterialParameterSet parameters{}; // slot0-3のユーザーパラメータ
	MaterialResourceSet resourceSlots{}; // ユーザーが定義するリソースのスロット
	PBRMaterialData pbr{}; // 表面をどう表現するか
	MaterialRenderState renderState{}; // どう描画するか
};

// Computeの実行要求
struct ComputeDispatchRequest
{
	ComputeDispatchDesc desc{};
	std::array<std::byte, MAX_COMPUTE_PARAMETER_SIZE> parameter{};
	std::size_t parameterSize{ 0 };
};

// VFXの粒子の種類一つ分のデータ(再生中に変わらない設定と この種類が持つ再生枠の番号)
struct VFXParticleKindData
{
	VFXParticleDesc desc{}; // 登録時に受け取った設定
	std::vector<int> slotIndices{}; // この種類が持つ再生枠の番号 Playはこの中から空きを線形に探す
};

// VFXのメッシュの種類一つ分
struct VFXMeshKindData
{
	VFXMeshDesc desc{}; // 登録時に受け取った設定
	std::vector<int> slotIndices{}; // この種類が持つ再生枠の番号
};

// 帯の点一つ分
struct VFXTrailPoint
{
	Vector3 left{ Vector3::Zero }; // 左の位置
	Vector3 right{ Vector3::Zero }; // 右の位置
	float age{ 0.0f }; // 渡されてからの秒数
};

// VFXの再生枠一つ分の状態
struct VFXPlayData
{
	int particleKindIndex{ -1 }; // どの種類の枠か
	bool isPlaying{ false }; // 再生中か
	float elapsed{ 0.0f }; // 再生開始からの経過時間
	Vector3 position{}; // 発生位置
	Vector3 previousPosition{}; // 前回更新時の発生位置(発生速度 = 差分 / dt)
	GPUBufferHandle particleBuffer{}; // この枠の粒子Buffer
	GPUBufferHandle counterBuffer{}; // この枠の空き取り合いカウンタ
	MaterialHandle material{}; // 定義のMaterialの複製 slot0にこの枠の粒子Bufferを結んである
	int meshKindIndex{ -1 }; // メッシュの枠ならどの種類か 粒子の枠は-1
	Quaternion rotation{}; // 板の向き 粒子では噴き出す向きに掛ける
	Vector3 scale{ 1.0f, 1.0f, 1.0f }; // 種類の大きさに掛ける倍率
	Vector4 color{ 1.0f, 1.0f, 1.0f, 1.0f }; // 種類の色に掛ける色
	int trailCapacity{ 0 }; // 帯の点の区間の長さ 帯でない枠は0
	int trailStart{ 0 }; // 帯の点の区間の開始位置
	int trailHead{ 0 }; // 帯の区間の一番古い点
	int trailCount{ 0 }; // 今持っている点の数
};

// VFXの再生枠を管理するスロット
struct VFXPlaySlot
{
	VFXPlayData data{}; // 再生枠の状態
	uint32_t generation{ 0 }; // 古いハンドルを見分ける世代
};

// materialを管理するスロット
struct MaterialSlot
{
	MaterialData data{};
	uint32_t generation{ 0 }; // 世代
};

// ComputePipeline一つ分のデータ
struct ComputePipelineData
{
	ComPtr<ID3D12PipelineState> pipelineState{}; // ComputeShaderを実行するPSO
	ComPtr<ID3D12RootSignature> rootSignature{}; // Pipelineが使用するResourceの接続契約
};

// ComputePipelineを管理するSlot
struct ComputePipelineSlot
{
	ComputePipelineData data{}; // 実データ
	uint32_t generation{ 0 }; // 世代
};

// GPUBuffer一つ分のデータ
struct GPUBufferData
{
	ComPtr<ID3D12Resource> resource{}; // バッファ本体
	DescriptorHandle srvHandle{}; // 読み取り用View
	DescriptorHandle uavHandle{}; // 読み書き用View
	GPUBufferDesc desc{}; // 要素数、要素サイズ、書き込み許可
	UINT64 sizeInBytes{ 0 }; // バッファ全体のサイズ
	D3D12_RESOURCE_STATES currentState{ D3D12_RESOURCE_STATE_COMMON }; // 記録した状態遷移の追跡用
};

// GPUBufferを管理するSlot
struct GPUBufferSlot
{
	GPUBufferData data{}; // 実データ
	uint32_t generation{ 0 }; // 世代
};

// 登録から実行までComputeSystemが保持する要求
struct ComputeDispatchCommand
{
	ComputeDispatchDesc desc{}; // 設定

	std::array<std::byte, MAX_COMPUTE_PARAMETER_SIZE> parameterData{};
	std::size_t parameterSize{ 0 };
};

// Compute一回で使用するResourceの情報
struct ComputeBarrierResource
{
	ID3D12Resource* resource{ nullptr }; // リソース
	D3D12_RESOURCE_STATES* currentState{ nullptr }; // 元の状態変数の場所をコピーする
	D3D12_RESOURCE_STATES requiredState{ D3D12_RESOURCE_STATE_COMMON }; // 今回必要な状態
	bool requireUAVOrdering{ false }; // UAV状態を継続する場合も先行アクセスとの順序を守るか
};

// Compute1回分のバリアを動的確保せずにまとめる
struct ComputeBarrierBatch
{
	std::array<ComputeBarrierResource, MAX_COMPUTE_SRV_COUNT + MAX_COMPUTE_UAV_COUNT> resources{};
	std::array<D3D12_RESOURCE_BARRIER, MAX_COMPUTE_SRV_COUNT + MAX_COMPUTE_UAV_COUNT> barriers{}; // DirectX側に渡すために連続させる
	std::size_t resourceCount{ 0 }; // 登録済みのresoruceの個数
};

// 1回のGPU送信に対応する解放待ちのリソース
struct DeferredReleaseBatch
{
	UINT64 fenceValue{ 0 }; // GPUがこの値まで完了したら解放可能
	std::vector<TextureData> textures{}; // SRVとTextureResourceを保持する
	std::vector<ModelData> models{}; // VB・IB・Material等を保持する
	std::vector<RenderTargetData> renderTargets{}; // RenderTargetのリソースとRTV/SRVを保持する
	std::vector<ComPtr<ID3D12PipelineState>> pipelineStates{}; // GPUが使用中かもしれないmaterialのPSO
	std::vector<ComputePipelineData> computePipelines{}; // コンピュート計算に使う際のPSO
	std::vector<GPUBufferData> gpuBuffers{}; // GPU使用完了までResourceとDescriptorを保持する
};
