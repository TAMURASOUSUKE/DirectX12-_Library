#include "GBuffer.hlsli"

// DSから受け取るデータ
struct PSInput
{
	float4 position : SV_Position;
	float4 color : COLOR0;
	float3 worldNormal : NORMAL0;
};

// 地形の色と法線をGBufferへ描く
GBufferOutput main(PSInput _input)
{
	const float terrainMetallic = 0.0f; // 地面は金属ではない
	const float terrainRoughness = 1.0f; // 一番粗くして光沢を抑える
	return PackGBuffer(_input.color.rgb, terrainMetallic, normalize(_input.worldNormal), terrainRoughness, SHADING_MODEL_DEFAULT);
}
