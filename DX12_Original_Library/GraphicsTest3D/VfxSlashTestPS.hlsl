#pragma pack_matrix(row_major)
#include "../Src/Shaders/VFXContract.hlsli"

// 横斬撃 板の上に三日月の形の光を計算で描く
// 板の幅と高さを変えると楕円の弧になる

// slot0 種類ごとの見た目
cbuffer VfxSlashLook : register(b0, space1)
{
	float outerRadius; // 弧の外側の半径（板の端が1）
	float thickness; // 一番太い所の太さ（outerRadiusより小さくする）
	float sweepRatio; // 1周のうち斬る割合（0.5で半周）
	float swingTime; // 振り終わる時の進み具合（0より大きく1以下）
	float edgeWidth; // 外側の白い縁の太さ（弧の太さに対する割合）
	float softness; // 輪郭のぼかし幅（小さいほどはっきりする 0より大きくする）
	float lineCount; // 弧に沿った細い線の数
	float lookPadding;
};

// slot3 ライブラリが再生中に毎フレーム書く時間
cbuffer VFXTimeCB : register(b3, space1)
{
	float progress; // 進み具合 0で開始 1で終了
	float elapsed; // 再生開始からの秒数
	float duration; // 再生する秒数
	float timePadding;
};

static const float PI = 3.14159265f;
static const float HEAD_BIAS = 1.4f; // 1で真ん中が一番太い 大きいほど先端の近くが太い
static const float MIN_WIDTH = 0.004f; // これより細い所は描かない
static const float INNER_BRIGHTNESS = 0.06f; // 内側の暗さ
static const float LINE_BRIGHTNESS = 0.35f; // 一番暗い線の明るさ

// 番号ごとに決まる乱数（0から1）
float Random(float _number)
{
	return frac(sin(_number * 127.1f) * 43758.5453f);
}

float4 main(VFXVertexOutput _input) : SV_Target
{
	// 場所を 中心からの距離と 弧に沿った位置へ直す
	const float2 position = _input.uv * 2.0f - 1.0f;
	const float radius = length(position);
	const float along = (atan2(position.y, position.x) * rcp(2.0f * PI) + 0.5f) * rcp(sweepRatio); // 振り始め0 振り終わり1

	// 先端が先に進み 尾が後から追い付く
	const float head = smoothstep(0.0f, swingTime, progress);
	const float tail = smoothstep(swingTime * 0.5f, 1.0f, progress);
	const float body = saturate((along - tail) * rcp(max(head - tail, 0.0001f))); // 尾0 先端1

	// 両端が細く 先端の近くが太い三日月にする
	const float width = thickness * sin(pow(body, HEAD_BIAS) * PI);
	const float across = (radius - (outerRadius - width)) * rcp(max(width, 0.0001f)); // 内側0 外側1
	const float inside = smoothstep(0.0f, softness, across) * (1.0f - smoothstep(1.0f - softness, 1.0f, across));
	const float shape = inside * step(MIN_WIDTH, width);

	// 内側は暗く 胴は層の色 外の縁は白くする
	const float3 color = _input.color.rgb;
	const float lines = lerp(LINE_BRIGHTNESS, 1.0f, Random(floor(across * lineCount)));
	const float3 bodyColor = color * lerp(INNER_BRIGHTNESS, 1.0f, saturate(across)) * lines;
	const float3 edgeColor = max(color.r, max(color.g, color.b)); // 層の明るさに合わせた白
	const float edge = smoothstep(1.0f - edgeWidth - softness, 1.0f - edgeWidth, across);

	return float4(lerp(bodyColor, edgeColor, edge), shape * _input.color.a);
}
