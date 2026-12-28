#ifndef TS_DEPTH_RECONSTRUCTION_HLSLI
#define TS_DEPTH_RECONSTRUCTION_HLSLI

// 深度から位置を復元する関数を提供する
float3 ReconstructWorldPosition(float2 _uv, float _depth, float4x4 _inverseViewProjection)
{
	// uv座標を-1~1のndc座標に変換する y座標は方向が逆なので考慮する
	float ndcX = (_uv.x * 2.0f) - 1.0f;
	float ndcY = (_uv.y * -2.0f) + 1.0f;
	float4 ndcPosition = float4(ndcX, ndcY, _depth, 1.0f);
	float4 worldPosition = mul(ndcPosition, _inverseViewProjection); // 逆行列を掛けて位置へ戻す まだwの影響がある
	return float3(worldPosition.xyz) * rcp(worldPosition.w); // 軽量化のために逆数にしてからかける
}

#endif
