// テクスチャを表示するための基本的なシェーダー
#pragma pack_matrix(row_major) // 全ての行列を行優先としてあつかう
#include "ModelContract.hlsli"


struct VS_OUTPUT
{
	float4 position : SV_Position;
	float2 uv : TEXCOORD;
	float3 worldNormal : NORMAL0;
	float3 worldPosition : POSITION0;
	float4 shadowPosition : TEXCOORD1;
	float4 worldTangent : TANGENT;
};

VS_OUTPUT main(VS_INPUT _input)
{
	VS_OUTPUT output;
	
	float4 pos = float4(_input.position, 1.0f);
	// 頂点が影響を受ける4本のボーン行列を作成して位置と乗算
	const float4 skinnedPos =
		mul(pos, boneMatrices[_input.bone.x]) * _input.weight.x +
		mul(pos, boneMatrices[_input.bone.y]) * _input.weight.y +
		mul(pos, boneMatrices[_input.bone.z]) * _input.weight.z +
		mul(pos, boneMatrices[_input.bone.w]) * _input.weight.w;
	
	// スキニング後のローカル座標をワールド空間へ移す
	const float4 worldPosition = mul(skinnedPos, world);
	
	// 法線は位置ではなく方向のためw = 0
	const float4 localNormal = float4(_input.normal, 0.0f);
	// 法線も同じ4本のボーンに追従させる
	const float3 skinnedNormal = 
		mul(localNormal, boneMatrices[_input.bone.x]).xyz * _input.weight.x +
		mul(localNormal, boneMatrices[_input.bone.y]).xyz * _input.weight.y +
		mul(localNormal, boneMatrices[_input.bone.z]).xyz * _input.weight.z +
		mul(localNormal, boneMatrices[_input.bone.w]).xyz * _input.weight.w;
	
	// 画面座標へ変換
	output.position = mul(worldPosition, viewProjection);
	// PBRで使用するためにワールド座標を残す
	output.worldPosition = worldPosition.xyz;
	// 同じ頂点を光源から見た座標へ変換
	output.shadowPosition = mul(worldPosition, lightViewProjection);
	// モデルの回転と非均一スケールを法線へ反映
	output.worldNormal = normalize(mul(float4(skinnedNormal, 0.0f), worldInverseTranspose).xyz);
	// 接線をワールド空間へ移す
	// 接線も位置ではなく方向のためw = 0
	const float4 localTangent = float4(_input.tangent.xyz, 0.0f);
	// 接線も同じ4本のボーンに追従させる
	const float3 skinnedTangent =
		mul(localTangent, boneMatrices[_input.bone.x]).xyz * _input.weight.x +
		mul(localTangent, boneMatrices[_input.bone.y]).xyz * _input.weight.y +
		mul(localTangent, boneMatrices[_input.bone.z]).xyz * _input.weight.z +
		mul(localTangent, boneMatrices[_input.bone.w]).xyz * _input.weight.w;
	// 接線は面に沿う方向のため、位置と同じworldで移す wは従法線の向きの符号なのでそのまま渡す
	output.worldTangent = float4(mul(float4(skinnedTangent, 0.0f), world).xyz, _input.tangent.w);
	output.uv = _input.uv;
	return output;
}
