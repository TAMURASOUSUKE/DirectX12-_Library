#ifndef TS_SHADOW_SAMPLING_HLSLI
#define TS_SHADOW_SAMPLING_HLSLI

// 影の判定に必要な行列とテクスチャと関数を提供する

// ShadowPass全体で共通する光源ViewProjection
cbuffer ShadowFrameCB : register(b5)
{
	float4x4 lightViewProjection;
}

Texture2D<float> shadowMap : register(t2); // 影用のテクスチャ
SamplerComparisonState shadowSampler : register(s1); // 影用のサンプラー

// 影を判定する関数
float CalculateShadowVisibility(float4 _shadowPosition)
{
	// クリップ座標をNDCへ変換
	const float3 shadowNDC = _shadowPosition.xyz / _shadowPosition.w;
	// NDCのＸ・Yは-1~1、TextureのUVは0-1 Texture座標はYが反転しているので考慮する
	const float2 shadowUV = { shadowNDC.x * 0.5f + 0.5f, -shadowNDC.y * 0.5f + 0.5f };
	
	// ShadowMapの描画範囲外は影にしない
	if (shadowUV.x < 0.0f || shadowUV.x > 1.0f || shadowUV.y < 0.0f || shadowUV.y > 1.0f || shadowNDC.z < 0.0f || shadowNDC.z > 1.0f)
	{
		return 1.0f;
	}
	
	uint shadowWidth = 0;
	uint shadowHeight = 0;
	shadowMap.GetDimensions(shadowWidth, shadowHeight);
	// ShadowMap上の1ピクセル分のUVサイズ
	const float2 texelSize = 1.0f / float2(shadowWidth, shadowHeight);
	 // 同じ面が自分自身を影と誤判定するのを軽減する
	const float shadowBias = 0.0005f;
	const float comparisonDepth = shadowNDC.z - shadowBias;
	float visibility = 0.0f;
	
	// PCFを使って周囲の深度の比較結果を平均して影の境界をぼかす
	[unroll] // 繰り返し処理を展開する
	for (int y = -1; y <= 1; y++)
	{
		[unroll]
		for (int x = -1; x <= 1; x++)
		{
			const float2 offset = float2(x, y) * texelSize;
			visibility += shadowMap.SampleCmpLevelZero(shadowSampler, shadowUV + offset, comparisonDepth);
		}
	}
	return visibility / 9.0f;
}

#endif
