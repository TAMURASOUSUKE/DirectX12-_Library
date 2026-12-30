#include "BloomContract.hlsli" // 共通項目

// しきい値を超えた明るさの分だけを取り出す
float3 ExtractBrightColor(float3 _color)
{
	const float brightness = max(_color.r, max(_color.g, _color.b)); // 一番値が大きいものを明るさとする
	const float over = brightness - threshold; // 明るさが閾値を超えた値
	
	// overのみだと閾値を超えると急に光が増えるのでその前後で緩やかに増える曲線にする
	const float knee = threshold * softness; // 曲線の幅
	const float x = clamp(brightness - (threshold - knee), 0.0f, 2.0f * knee); // 曲線に入ってから進んだ量
	const float soft = x * x * rcp(max(4.0f * knee, 0.0001f)); // 曲線の終わりが2 * kneeなので4 * kneeで割るとkneeが取り出される
	const float amount = max(soft, over); // 取り出す量
	return _color * amount * rcp(max(brightness, 0.0001f));
}

float4 main(PostEffectVertexOutput _input) : SV_TARGET
{
	return float4(ExtractBrightColor(SampleDownsample(_input.uv)), 1.0f);
}
