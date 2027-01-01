#pragma pack_matrix(row_major) // 全ての行列を行優先としてあつかう
#include "GBuffer.hlsli"
#include "NormalMapping.hlsli"
#include "ModelContract.hlsli"

// モデルの色とmetallicとroughnessと法線を読んでRTへ描く
GBufferOutput main(PS_INPUT _input)
{
	// sRGBテクスチャはSRVで線形色へ変換された状態で取得される
	const float4 baseColor = baseTex.Sample(smp, _input.uv) * baseColorFactor;
	
	// Mask判定
	static const uint materialAlphaModeMask = 1;
	if (alphaMode == materialAlphaModeMask)
	{
		clip(baseColor.a - alphaCutoff); // 指定値で引き算を行い0未満になれば破棄する
	}
	
	const float4 metallicRoughnessSample = metallicRoughnessTex.Sample(smp, _input.uv);
	 
	// glTFではG = Rougness, B = Metallicが格納されている
	const float materialRoughness = roughness * metallicRoughnessSample.g;
	const float materialMetallic = metallic * metallicRoughnessSample.b;
	
	// ライトの計算に使うワールドの法線
	const float3 normalMapColor = normalTex.Sample(smp, _input.uv).rgb;
	const float3 surfaceNormal = CalculateNormalMapNormal(_input.worldNormal, _input.worldTangent, normalMapColor, normalStrength);
	return PackGBuffer(baseColor.rgb, materialMetallic, surfaceNormal, materialRoughness, SHADING_MODEL_DEFAULT);
}
