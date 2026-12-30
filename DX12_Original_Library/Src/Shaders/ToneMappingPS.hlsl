#include "PostEffectContract.hlsli" // 共通項目

// PostEffectSystem.cppのToneMappingParameterと同じ並び
cbuffer ToneMappingParameter : register(b0, space1)
{
	float exposureScale; // 色へ掛ける露出の倍率
	float gradingEnabled; // 色調補正を掛けるなら1
	float contrast; // 明暗の差 1で変わらない
	float saturation; // 色の鮮やかさ 0で白黒 1で変わらない
	float3 shadowColor; // 影を寄せる色
	float balance; // 影の色と明るい所の色が半分ずつ混ざる明るさ
	float3 highlightColor; // 明るい所を寄せる色
	float padding;
};

static const float REFLECTION_OFFSET = 0.04f; // 色に乗っている表面の反射の分
static const float REFLECTION_FADE_END = REFLECTION_OFFSET * 2.0f; // これより暗い色は引く量を減らす
static const float COMPRESSION_START = 0.76f; // 縮め始める明るさ
static const float COMPRESSION_RANGE = 1.0f - COMPRESSION_START; // 縮めた色を収める幅
static const float DESATURATION_SPEED = 0.15f; // 明るい色が白へ寄る速さ

static const float3 LUMINANCE_WEIGHT = float3(0.2126f, 0.7152f, 0.0722f); // 目が感じる明るさへのrgbごとの重み
static const float MIDDLE_GRAY = 0.18f; // コントラストを変えても動かない明るさ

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

// 0～1へ収めた色の雰囲気を整える
float3 ApplyColorGrading(float3 _color)
{
	// 中間の明るさを動かさずに、明暗の差を変える
	_color = MIDDLE_GRAY * pow(_color * rcp(MIDDLE_GRAY), contrast);

	// 白黒の色からどれだけ離すかで、鮮やかさを変える
	const float gray = dot(_color, LUMINANCE_WEIGHT);
	_color = lerp(float3(gray, gray, gray), _color, saturation);

	// 暗いほど影の色、明るいほど明るい所の色で染める
	const float highlightRatio = smoothstep(0.0f, balance * 2.0f, gray);
	float3 tint = lerp(shadowColor, highlightColor, highlightRatio);

	// 染めても明るさが変わらないように、染める色の明るさで割る
	tint *= rcp(max(dot(tint, LUMINANCE_WEIGHT), 0.0001f));
	return _color * tint;
}

float4 main(PostEffectVertexOutput _input) : SV_TARGET
{
	const float4 sceneColor = sceneTexture.Sample(sceneSampler, _input.uv);
	float3 color = ApplyToneMapping(sceneColor.rgb * exposureScale); // 露出の倍率を掛ける
	if (gradingEnabled > 0.0f) color = saturate(ApplyColorGrading(color));
	return float4(color, sceneColor.a);
}
