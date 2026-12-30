#include "BloomContract.hlsli" // 共通項目

// 大きい画像へ広げる時の色を、周りの画素を混ぜて求める
float3 SampleUpsample(float2 _uv)
{
	float3 center = SampleOffset(_uv, float2(0.0f, 0.0f)); // 中心
	float3 edge = SampleOffset(_uv, float2(1.0f, 0.0f)); // 右辺
	edge += SampleOffset(_uv, float2(-1.0f, 0.0f)); // 左辺
	edge += SampleOffset(_uv, float2(0.0f, -1.0f)); // 上辺
	edge += SampleOffset(_uv, float2(0.0f, 1.0f)); // 下辺
	float3 corner = SampleOffset(_uv, float2(1.0f, 1.0f)); // 右下
	corner += SampleOffset(_uv, float2(-1.0f, 1.0f)); // 外側の左下
	corner += SampleOffset(_uv, float2(1.0f, -1.0f)); // 外側の右上
	corner += SampleOffset(_uv, float2(-1.0f, -1.0f)); // 外側の左上
	// それぞれの重みを掛け足して返す
	return center * WEIGHT_CENTER + edge * WEIGHT_NEAR + corner * WEIGHT_MIDDLE;
}

float4 main(PostEffectVertexOutput _input) : SV_TARGET
{
	// 加算の設定がrgbへaを掛けて足すので、強さをaへ入れる
	return float4(SampleUpsample(_input.uv), strength);
}
