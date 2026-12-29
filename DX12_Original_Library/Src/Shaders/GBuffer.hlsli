#ifndef TS_GBUFFER_HLSLI
#define TS_GBUFFER_HLSLI

// GBufferを成り立たせるのに必要な関数群や構造体を提供する

// 規定の照らし方(PBR)
static const uint SHADING_MODEL_DEFAULT = 0;

// GBufferが出力するPSが2枚へ同時に出すための戻り値
struct GBufferOutput
{
	float4 baseColorMetallic : SV_Target0; // 一枚目 : 色とmetallic
	float4 normalRoughness : SV_Target1; // 二枚目 : 法線とラフネス
	float4 emissive : SV_Target2; // 画面の色へ直接書く発光色
};

// 下半分の折り返し オクタヘドラルのエンコードとデコード関数で同じ式を使うので抜き出す
float2 OctahedralWrap(float2 _value)
{
	float signX = _value.x >= 0.0f ? 1.0f : -1.0f;
	float signY = _value.y >= 0.0f ? 1.0f : -1.0f;
	return float2((1.0f - abs(_value.y)) * signX, (1.0f - abs(_value.x)) * signY);
}

// 法線の3つの数を2つにして10bitのRとGにまとめる
float2 EncodeOctahedral(float3 _normal)
{
	float denominator = abs(_normal.x) + abs(_normal.y) + abs(_normal.z);
 	_normal *= rcp(denominator); // 各成分の絶対値の合計で割って合計を1にする
	
	float2 encoded = _normal.xy;
	if (_normal.z < 0.0f)
	{
		encoded = OctahedralWrap(encoded); // 下向きの時は戻すときにzがマイナスの符号で出るような値に調整する
	}
	return encoded * 0.5f + 0.5f; // -1~1を0~1へ
}

// ライティングの際に法線に戻す関数
float3 DecodeOctahedral(float2 _encoded)
{
	float2 value = _encoded * 2.0f - 1.0f; // 0~1を-1~1へ
	float3 normal = float3(value, 1.0f - abs(value.x) - abs(value.y)); // 合計が1なので、残りがz
	if (normal.z < 0.0f)
	{
		normal.xy = OctahedralWrap(normal.xy); // 再度変換を掛けて元の値に戻す
	}
	return normalize(normal); // 長さを1へ
}

// 要素を出力構造体につめて返す関数
GBufferOutput PackGBuffer(float3 _baseColor, float _metallic, float3 _normal, float _roughness, uint _shaderModelID, float3 _emissive = 0.0f)
{
	GBufferOutput output;
	output.baseColorMetallic = float4(_baseColor, _metallic);
	output.normalRoughness = float4(EncodeOctahedral(_normal), _roughness, _shaderModelID * rcp(3.0f)); // 2bitなので0~3を0~1へ
	output.emissive = float4(_emissive, 1.0f); // 光らない物は0で背景を消し、後のライティングで足す
	return output;
}

#endif
