#include "Terrain.hlsli"

// HeightMapで変位させた位置と、周りの高さから求めた法線を出力する
Texture2D heightMap : register(t0); // RootParam[2]
SamplerState heightSampler : register(s0); // Terrain用StaticSampler

// DSからPSへ渡すデータ
struct DSOutput
{
	float4 position : SV_POSITION;
	float4 color : COLOR0;
	float3 worldNormal : NORMAL0;
};

// 指定したuvの高さを取る(DSではミップを自動で選べないので0を指定する)
float SampleHeight(float2 _uv)
{
	return heightMap.SampleLevel(heightSampler, _uv, 0).r * heightScale;
}

[domain("tri")]
DSOutput main(TerrainPatchConstant _patchConstant, float3 _barycentric : SV_DomainLocation, const OutputPatch<TerrainControlPoint, 3> _patch)
{
	DSOutput output;
	
	// 位置はTerrainDSと同じ求め方
	float3 localPosition = _patch[0].position * _barycentric.x + _patch[1].position * _barycentric.y + _patch[2].position * _barycentric.z;
	const float2 uv = _patch[0].uv * _barycentric.x + _patch[1].uv * _barycentric.y + _patch[2].uv * _barycentric.z;
	localPosition.y += SampleHeight(uv);
	output.position = mul(float4(localPosition, 1.0f), mvp);
	
	// HeightMapの1テクセル分のuv
	uint width = 0;
	uint height = 0;
	heightMap.GetDimensions(width, height);
	const float2 texel = 1.0f / float2(width, height);
	
	// 両隣の高さの差を、両隣の距離で割って傾きにする
	const float heightDiffX = SampleHeight(uv + float2(texel.x, 0.0f)) - SampleHeight(uv - float2(texel.x, 0.0f));
	const float heightDiffZ = SampleHeight(uv + float2(0.0f, texel.y)) - SampleHeight(uv - float2(0.0f, texel.y));
	const float2 neighborDistance = 2.0f * texel * horizontalScale;
	const float slopeX = heightDiffX * rcp(neighborDistance.x);
	const float slopeZ = heightDiffZ * rcp(neighborDistance.y);
	
	// 上り坂と逆の向きへ倒す
	output.worldNormal = normalize(float3(-slopeX, 1.0f, -slopeZ));
	output.color = color;
	return output;
}
