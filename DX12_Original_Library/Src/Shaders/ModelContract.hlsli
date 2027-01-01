#ifndef TS_MODEL_CONTRACT_HLSLI
#define TS_MODEL_CONTRACT_HLSLI
#include "ShadowSampling.hlsli"

// モデル描画の際に使用される構造体等をまとめたヘッダ

// フレームで共通して使う
cbuffer SceneFrameCB : register(b0)
{
	float4x4 viewProjection;
	float4 cameraPosition;
}

// material用定数バッファ
cbuffer MaterialCB : register(b1)
{
	float4 baseColorFactor; // 基本色
	float metallic; // 金属色
	float roughness; // 粗さ
	float normalStrength; // 法線マップの強さ 0は法線マップを使わない(法線マップか接線が無いモデル)
	float pad1; // パディング
	float3 emissiveColorFactor; // 自己発光色
	float pad2; // パディング
	uint alphaMode; // αモード
	float alphaCutoff; // ピクセル切り捨ての基準
	float pad3;
	float pad4;
};

// モデル個体ごと
cbuffer ModelObjectCB : register(b4)
{
	float4x4 world;
	float4x4 worldInverseTranspose;
}

cbuffer BoneCB : register(b2)
{
	float4x4 boneMatrices[256]; // スキニング行列
}

// register(b0)～register(b3)は、
// registerSpace1としてSetMaterialParameterのSlot0～3に予約されています。
// 外部Modelシェーダー側で必要なcbufferを宣言してください。

Texture2D baseTex : register(t0);
Texture2D metallicRoughnessTex : register(t1);
Texture2D normalTex : register(t3); // 法線マップ(t2はshadowMap) 無いモデルは平らな法線が入る
SamplerState smp : register(s0);

// ユーザーが作成またはロードしたテクスチャは、
// SetMaterialTextureのSlot0~3のSpace1として予約されています
// 外部Shader側で必要なテクスチャを定義してください


struct PS_INPUT
{
	float4 position : SV_Position;
	float2 uv : TEXCOORD;
	float3 worldNormal : NORMAL0;
	float3 worldPosition : POSITION0;
	float4 shadowPosition : TEXCOORD1;
	float4 worldTangent : TANGENT; // 接線(xyz)と従法線の向きの符号(w)
};

struct VS_INPUT
{
	float3 position : POSITION; // 位置
	float3 normal : NORMAL; // 法線
	float4 tangent : TANGENT; // 接線(xyz)と従法線の向きの符号(w) 接線が無い頂点は全部0
	float2 uv : TEXCOORD; // テクスチャ
	float4 weight : WEIGHTS; // 重み
	uint4 bone : BONES; // ボーン
};
#endif
