#ifndef TS_NORMAL_MAPPING_HLSLI
#define TS_NORMAL_MAPPING_HLSLI

// 法線マップに書かれた向きを面の向きに合わせてワールドの法線へ直す関数を提供する
// _worldTangent : xyzは接線 wは従法線(B)の向きの符号
// _normalMapColor : 法線マップから読んだ色
float3 CalculateNormalMapNormal(float3 _worldNormal, float4 _worldTangent, float3 _normalMapColor, float _normalStrength)
{
	const float3 N = normalize(_worldNormal); // 頂点の間の補完で縮んだ長さを1へ戻す
	
	// 色の0-1を向きの-1~1へもどす
	float3 tangentNormal = _normalMapColor * 2.0f - 1.0f;
	tangentNormal.xy *= _normalStrength; // 横の傾きだけを強さで変える

	// 向きを直すための三本の軸をそろえる
	const float3 straightTangent = _worldTangent.xyz - N * dot(N, _worldTangent.xyz); // グラムシュミットの直行化を使ってNと垂直にする
	const float tangentLengthSquared = dot(straightTangent, straightTangent); // 同じベクトルの内積で長さの二乗を出す
	
	// NormalMapを使わないモデルと接線がない頂点は頂点の法線のまま返す
	if (_normalStrength <= 0.0f || tangentLengthSquared <= 1.0e-6f * dot(_worldTangent.xyz, _worldTangent.xyz))
	{
		return N;
	}
	
	const float3 T = straightTangent * rsqrt(tangentLengthSquared);
	const float3 B = cross(N, T) * _worldTangent.w; // 画像が左右反転して貼られた所はwが-1になり、逆を向く
	return normalize(tangentNormal.x * T + tangentNormal.y * B + tangentNormal.z * N); // それぞれの軸を割り振り足して長さを1にする
}

#endif
