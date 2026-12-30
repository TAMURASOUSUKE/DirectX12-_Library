#ifndef TS_BLOOM_CONTRACT_HLSLI
#define TS_BLOOM_CONTRACT_HLSLI

#include "PostEffectContract.hlsli" // 共通項目

// BloomSystem.cppのBloomParameterと同じ並び
cbuffer BloomParameter : register(b0, space1)
{
	float2 texelSize; // 読む画像の1画素分のuvの幅
	float threshold; // にじませ始める明るさ
	float softness; // しきい値の境目をなめらかにする割合
	float strength; // 加算する時の強さ
	float3 padding;
};

// 周りの画素を混ぜる時の1点分の重み 遠いほど半分になる
static const float WEIGHT_CENTER = 0.25f; // 広げる時の中心
static const float WEIGHT_NEAR = 0.125f; // 縮める時の中心と内側 広げる時の辺
static const float WEIGHT_MIDDLE = 0.0625f; // 縮める時の辺 広げる時の角
static const float WEIGHT_FAR = 0.03125f; // 縮める時の角

// ずれと画素幅を含めた状態で読み込んだ先の色を返す関数
float3 SampleOffset(float2 _uv, float2 _offset)
{
	const float2 readPoint = _uv + _offset * texelSize; // 読む場所
	return sceneTexture.Sample(sceneSampler, readPoint).rgb;
}

// 半分の大きさへ縮める時の色を、周りの画素を混ぜて求める
float3 SampleDownsample(float2 _uv)
{
	float3 near = SampleOffset(_uv, float2(0.0f, 0.0f)); // 中心
	near += SampleOffset(_uv, float2(1.0f, 1.0f)); // 内側の右下
	near += SampleOffset(_uv, float2(-1.0f, 1.0f)); // 内側の左下
	near += SampleOffset(_uv, float2(1.0f, -1.0f)); // 内側の右上
	near += SampleOffset(_uv, float2(-1.0f, -1.0f)); // 内側の左上
	float3 middle = SampleOffset(_uv, float2(2.0f, 0.0f)); // 外側の右辺
	middle += SampleOffset(_uv, float2(-2.0f, 0.0f)); // 外側の左辺
	middle += SampleOffset(_uv, float2(0.0f, -2.0f)); // 外側の上辺
	middle += SampleOffset(_uv, float2(0.0f, 2.0f)); // 外側の下辺
	float3 far = SampleOffset(_uv, float2(2.0f, 2.0f)); // 外側の右下
	far += SampleOffset(_uv, float2(-2.0f, 2.0f)); // 外側の左下
	far += SampleOffset(_uv, float2(2.0f, -2.0f)); // 外側の右上
	far += SampleOffset(_uv, float2(-2.0f, -2.0f)); // 外側の左上
	// それぞれの重みを掛け足して返す
	return near * WEIGHT_NEAR + middle * WEIGHT_MIDDLE + far * WEIGHT_FAR;
}

#endif
