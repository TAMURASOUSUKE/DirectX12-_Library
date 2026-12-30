#pragma once
#include <initializer_list>
#include <span>
#include <vector>
#include "CurveType.h"

// 時間を渡すと値が返るカーブ キーの管理と値の計算だけを受け持つ
// 保存と画面と演出のことは知らない キーは時間の順に並び 同じ時間のキーは1つしか持たない
class Curve
{
public:
	Curve() = default;
	~Curve() = default;

	// キーを並べて作る 使えない値が混ざっていたら空のカーブになる
	Curve(std::initializer_list<CurveKey> _keys);

	// 時間を渡して値を受け取る キーが1つも無い時は_defaultValueを返す
	float Evaluate(float _time, float _defaultValue = 0.0f) const;

	// キーを時間の順の場所へ足して番号を返す 同じ時間のキーがある時と有限でない時は足さずに-1
	int AddKey(const CurveKey& _key);
	// キーを書き換えて新しい番号を返す 他のキーと同じ時間になる時は時間だけ元のまま 失敗は-1
	int SetKey(int _index, const CurveKey& _key);
	// キーを1つ消す
	bool RemoveKey(int _index);
	// キーを全部入れ替える 有限でない値か同じ時間があれば何も変えずにfalse
	bool SetKeys(std::span<const CurveKey> _keys);
	// キーを全部消す
	void Clear();

	// キーの数
	int GetKeyCount() const { return static_cast<int>(keys.size()); }
	// 番号が今あるキーを指しているか
	bool IsValidIndex(int _index) const { return _index >= 0 && _index < GetKeyCount(); }
	// 番号のキー 番号はIsValidIndexで確かめてから渡す
	const CurveKey& GetKey(int _index) const { return keys[_index]; }
	// 時間の順に並んだ全部のキー
	std::span<const CurveKey> GetKeys() const { return keys; }

	// キーが全部同じか
	bool operator==(const Curve& _other) const { return keys == _other.keys; }

private:
	std::vector<CurveKey> keys{}; // 時間の順に並べたキー 計算の時に確保が起きないように1本の並びで持つ
};
