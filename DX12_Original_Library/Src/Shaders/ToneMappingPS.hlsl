#include "PostEffectContract.hlsli" // 共通項目

// PostEffectSystem.cppのToneMappingParameterと同じ並び
cbuffer ToneMappingParameter : register(b0, space1)
{
	float exposureScale; // 色へ掛ける露出の倍率
	float3 padding;
};

static const float REFLECTION_OFFSET = 0.04f; // 色に乗っている表面の反射の分
static const float REFLECTION_FADE_END = REFLECTION_OFFSET * 2.0f; // これより暗い色は引く量を減らす
static const float COMPRESSION_START = 0.76f; // 縮め始める明るさ
static const float COMPRESSION_RANGE = 1.0f - COMPRESSION_START; // 縮めた色を収める幅
static const float DESATURATION_SPEED = 0.15f; // 明るい色が白へ寄る速さ

// HDRの色を画面に出せる0～1の範囲へ収める
float3 ApplyToneMapping(float3 _color)
{
	_color = max(_color, 0.0f); // 負を0にする
	const float minimum = min(_color.r, min(_color.g, _color.b)); // rgbの中での最小を出す
	float reflection = REFLECTION_OFFSET; // 引く反射の分
	if (minimum < REFLECTION_FADE_END)
	{
		reflection = minimum - minimum * minimum * rcp(4.0f * REFLECTION_OFFSET);
	}
	_color -= reflection; // 反射の分を引く
	
	const float peak = max(_color.r, max(_color.g, _color.b)); // 反射を引いた後の最大
	if (peak < COMPRESSION_START)
	{
		// 収まっている普通の明るさはそのまま返す
		return _color;
	}
	
	// 明るい部分は縮める
	const float compressedPeak = 1.0f - COMPRESSION_RANGE * COMPRESSION_RANGE * rcp(peak + COMPRESSION_RANGE - COMPRESSION_START); // 縮めた後の最大
	_color *= compressedPeak * rcp(peak);
	
	// 非常に明るい色は白へ寄せる
	const float whiteRatio = 1.0f - rcp(DESATURATION_SPEED * (peak - compressedPeak) + 1.0f); // 混ぜる割合
	const float3 white = float3(compressedPeak, compressedPeak, compressedPeak); // 寄せる先の白
	_color = lerp(_color, white, whiteRatio);
	return _color;
}

float4 main(PostEffectVertexOutput _input) : SV_TARGET
{
	const float4 sceneColor = sceneTexture.Sample(sceneSampler, _input.uv);
	return float4(ApplyToneMapping(sceneColor.rgb * exposureScale), sceneColor.a); // 露出の倍率を掛ける
}
