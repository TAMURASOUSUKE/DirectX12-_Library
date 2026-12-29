#include "PostEffectContract.hlsli"
#include "GBuffer.hlsli"

// どの値を見るかC++側のRenderDebugViewと同じ順番にする
static const uint VIEW_BASE_COLOR = 0;
static const uint VIEW_METALLIC = 1;
static const uint VIEW_NORMAL = 2;
static const uint VIEW_ROUGHNESS = 3;
static const uint VIEW_SHADING_MODEL_ID = 4;
static const uint VIEW_DEPTH = 5;
static const uint VIEW_SHADOW_MAP = 6;

cbuffer RenderDebugCB : register(b0, space1)
{
	uint viewMode; // 見る値の番号
	float nearClip; // カメラに映る一番近い距離
	float farClip; // カメラに映る一番遠い距離
	float depthDisplayDistance; // 深度を白で表示する距離
}

// Reversed-Zの深度をカメラからの距離へ戻す
float CalculateViewDistance(float _depth)
{
	return nearClip * farClip / (_depth * (farClip - nearClip) + nearClip);
}

// 値をそのままの明るさで見せるため、RTVが行うsRGB変換を先に打ち消す
float3 CancelSRGB(float3 _value)
{
	const float3 low = _value / 12.92f;
	const float3 high = pow((_value + 0.055f) / 1.055f, 2.4f);
	return lerp(high, low, step(_value, 0.04045f)); // 0.04045以下はlow、それより上はhigh
}

// GBufferや深度の値を目で読める色へ変える
float4 main(PostEffectVertexOutput _input) : SV_Target
{
	uint width = 0;
	uint height = 0;
	sceneTexture.GetDimensions(width, height);
	const int3 pixel = int3(_input.uv * float2(width, height), 0);
	const float4 source = sceneTexture.Load(pixel); // 補間するとIDや法線が混ざるのでそのまま読む
	
	float3 value = 0.0f;
	switch (viewMode)
	{
		case VIEW_BASE_COLOR:
			return float4(source.rgb, 1.0f); // 色は普段の描画と同じ変換でよい
		case VIEW_METALLIC:
			value = source.aaa;
			break;
		case VIEW_NORMAL:
			value = DecodeOctahedral(source.rg) * 0.5f + 0.5f; // -1~1を0~1へ
			break;
		case VIEW_ROUGHNESS:
			value = source.bbb;
			break;
		case VIEW_SHADING_MODEL_ID:
		{
				const float3 idColors[4] = { float3(0.5f, 0.5f, 0.5f), float3(1.0f, 0.3f, 0.3f), float3(0.3f, 1.0f, 0.3f), float3(0.3f, 0.3f, 1.0f) };
				value = idColors[(uint) round(source.a * 3.0f)]; // 0~1を0~3へ戻す
				break;
		}
		case VIEW_DEPTH:
			value = saturate(CalculateViewDistance(source.r) / depthDisplayDistance);
			break;
		case VIEW_SHADOW_MAP:
			value = source.rrr; // 平行投影なので距離に比例していて、そのまま読める
			break;
	}
	return float4(CancelSRGB(value), 1.0f);
}

