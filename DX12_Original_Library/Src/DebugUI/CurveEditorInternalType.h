#pragma once

// カーブの編集の内部だけで使う型を定義する

// 画面に映す範囲 floatの端どうしの差も入るようにdoubleで持つ
struct CurveRange
{
	double min{ 0.0 }; // 始まり
	double max{ 1.0 }; // 終わり

	// 範囲の広さ
	double GetLength() const { return max - min; }
};

// カーブの窓の中でマウスがつかめる物
enum class CurveDragKind
{
	None, // 何もつかんでいない
	View, // 映す範囲
	Key, // キー
	InTangent, // 入ってくる側の取っ手
	OutTangent, // 出ていく側の取っ手
};

// マウスの下にある物
struct CurveHit
{
	CurveDragKind kind{ CurveDragKind::None }; // 物の種類
	int keyIndex{ -1 }; // キーの番号 無い時は-1
};
