#pragma once

// カーブの型を定義する

// カーブが通る点1つ 傾きは時間1あたりに値が変わる量
struct CurveKey
{
	float time{ 0.0f }; // 時間
	float value{ 0.0f }; // 値
	float inTangent{ 0.0f }; // 入ってくる側の傾き 前のキーとの間で使う
	float outTangent{ 0.0f }; // 出ていく側の傾き 次のキーとの間で使う

	// 4つの数が全部同じか 誤差は許さない
	bool operator==(const CurveKey& _other) const { return time == _other.time && value == _other.value && inTangent == _other.inTangent && outTangent == _other.outTangent; }
};

// よく使うカーブの形
enum class CurvePresetKind
{
	Linear, // 直線
	Smooth, // 両端がゆっくり
	FastStart, // 始めが速く終わりがゆっくり
	FastEnd, // 始めがゆっくりで終わりが速い
};

// 前後のキーから決める傾きの種類
enum class CurveTangentKind
{
	Smooth, // 前のキーと次のキーを結んだ傾き
	Flat, // 傾き0
	Linear, // 隣のキーへ真っすぐ向かう傾き
};

// 傾きを決める側
enum class CurveTangentSide
{
	Both, // 両方
	In, // 入ってくる側だけ
	Out, // 出ていく側だけ
};
