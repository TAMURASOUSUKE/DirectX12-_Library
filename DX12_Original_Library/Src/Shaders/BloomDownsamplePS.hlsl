#include "BloomContract.hlsli" // 共通項目

float4 main(PostEffectVertexOutput _input) : SV_TARGET
{
	return float4(SampleDownsample(_input.uv), 1.0f);
}
