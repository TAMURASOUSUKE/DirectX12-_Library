#pragma pack_matrix(row_major) // 全ての行列を行優先として扱う
#include "Lighting.hlsli"
#include "PBRLighting.hlsli"
#include "ShadowSampling.hlsli"
#include "GBuffer.hlsli"
#include"DepthReconstruction.hlsli"

// ライティングPassで画面全体が共有するデータ
cbuffer DeferredFrameCB : register(b0)
{
	float4x4 inverseViewProjection; // 深度からワールド座標へ戻す逆行列
	float4 cameraPosition; // カメラ位置wは未使用
}

Texture2D baseColorMetallicTex : register(t0); // GBuffer1枚目
Texture2D normalRoughnessTex : register(t1); // GBuffer2枚目
Texture2D<float> depthTex : register(t3); // 深度(t2はshadowmap)

// GBuferと深度から画面のピクセルごとに1回だけ照らす
float4 main(float4 _position : SV_Position, float2 _uv : TEXCOORD0) : SV_Target
{
	const int3 pixel = int3(_position.xy, 0); // 同じ位置のピクセルをそのまま読む
	const float depth = depthTex.Load(pixel);
	if (depth == 0.0f)
	{
		discard; // Reversed-Zでは0が一番奥何も描かれていないので背景を残す
	}
	
	// GBufferから材質と法線を取り出す
	const float4 baseColorMetallic = baseColorMetallicTex.Load(pixel);
	const float4 normalRoughness = normalRoughnessTex.Load(pixel);
	const float3 baseColor = baseColorMetallic.rgb;
	const float materialMetallic = baseColorMetallic.a;
	const float3 worldNormal = DecodeOctahedral(normalRoughness.rg);
	const float materialRoughness = normalRoughness.b;
	
	// 深度からワールド座標を復元する
	const float3 worldPosition = ReconstructWorldPosition(_uv, depth, inverseViewProjection);
	
	// ここから先はModelPSと同様
	const PBRGeometry geometry = MakePBRGeometry(worldNormal, worldPosition, cameraPosition.xyz, directionalDirectionAndIntensity.xyz);
	const float3 directLight = CalculateCookTorranceDirectLight(geometry, baseColor, materialMetallic, materialRoughness, directionalColor.rgb, directionalDirectionAndIntensity.w);
	
	// どのくらい影がかかっているか
	const float4 shadowPosition = mul(float4(worldPosition, 1.0f), lightViewProjection);
	const float shadowVisibility = CalculateShadowVisibility(shadowPosition);
	
	const float3 ambientLight = baseColor * ambientColorAndIntensity.rgb * ambientColorAndIntensity.w;
	return float4(directLight * shadowVisibility + ambientLight, 1.0f);
}

