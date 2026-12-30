#pragma once
#include "../Math/Curve/Curve.h"
#include "../Math/TSMath.h"
#include "CurveEditorInternalType.h"

// カーブの時間と値を画面の位置へ直すクラス ImGuiのことは知らない
class CurveView
{
public:
	CurveView() = default;
	~CurveView() = default;

	// 描く場所の左上と大きさを決める
	void SetArea(const Vector2& _position, const Vector2& _size);
	// キーと線が全部入る範囲を映す
	void Fit(const Curve& _curve);
	// 画面の上で動かした分だけ映す範囲をずらす
	void Pan(const Vector2& _delta);
	// 画面の点を動かさずに映す範囲の広さを倍率で変える
	void Zoom(const Vector2& _center, float _timeScale, float _valueScale);

	// 時間と値を画面の位置に直す
	Vector2 ToScreen(double _time, double _value) const;
	// 画面の横の位置を時間に直す
	float ToTime(float _screenX) const;
	// 画面の縦の位置を値に直す
	float ToValue(float _screenY) const;
	// キーの傾きの取っ手を置く画面の位置を返す _sideはInTangentかOutTangent
	Vector2 ToHandle(const CurveKey& _key, CurveDragKind _side) const;
	// 画面の上の差を傾きに直す 横の差は0以外を渡す
	float ToTangent(const Vector2& _delta) const;

	// 映している時間の範囲
	const CurveRange& GetTimeRange() const { return timeRange; }
	// 映している値の範囲
	const CurveRange& GetValueRange() const { return valueRange; }
	// 描く場所の左上
	const Vector2& GetPosition() const { return position; }
	// 描く場所の大きさ
	const Vector2& GetSize() const { return size; }

private:
	CurveRange timeRange{}; // 映している時間の範囲
	CurveRange valueRange{}; // 映している値の範囲
	Vector2 position{ 0.0f, 0.0f }; // 描く場所の左上
	Vector2 size{ 1.0f, 1.0f }; // 描く場所の大きさ
};
