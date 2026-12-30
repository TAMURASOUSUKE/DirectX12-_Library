#include <algorithm>
#include <cmath>
#include "../../Debug/DebugLogs.h"
#include "Curve.h"

namespace
{
	// 4つの数が全部有限か
	bool IsFiniteKey(const CurveKey& _key)
	{
		return std::isfinite(_key.time) && std::isfinite(_key.value) && std::isfinite(_key.inTangent) && std::isfinite(_key.outTangent);
	}
}

Curve::Curve(std::initializer_list<CurveKey> _keys)
{
	SetKeys(std::span<const CurveKey>{ _keys.begin(), _keys.size() });
}

float Curve::Evaluate(float _time, float _defaultValue) const
{
	if (std::isnan(_time)) return _defaultValue; // nanが入ってきたらそのままの値を返す。
	if (keys.empty()) return _defaultValue;
	if (keys.size() == 1) return keys[0].value; // 一つしかないならその値を返す
	if (keys[0].time >= _time) return keys[0].value; // 最初の時間より前なら最初の時間の値
	if (keys.back().time <= _time) return keys.back().value; // 最後の時間より後なら最後の時間の値
	const auto nextKeyItr{ std::upper_bound(keys.begin(), keys.end(), _time, [](float _searchTime, const CurveKey& _key) { return _searchTime < _key.time; }) }; // 今の時間の次を返す
	const auto prevKeyItr{ nextKeyItr - 1 }; // 一つ前のitr
	const CurveKey& nextKey{ *nextKeyItr };
	const CurveKey& prevKey{ *prevKeyItr };

	const float keyDuration{ nextKey.time - prevKey.time }; // 間の長さ
	const float r{ (_time - prevKey.time) / keyDuration }; // 2つの間の長さにおいて今自分がいる位置の割合
	const float durationOutTangent{ prevKey.outTangent * keyDuration }; // 出ていく傾きに長さを与える
	const float durationInTangent{ nextKey.inTangent * keyDuration }; // 入るときの傾きに長さを与える

	// 先に累乗を出す
	const float r2{ r * r };
	const float r3{ r2 * r };

	// エルミート補間の基底関数（4つの重み）
	const float h00{ 2.0f * r3 - 3.0f * r2 + 1.0f }; // v0 の係数
	const float h10{ r3 - 2.0f * r2 + r };           // m0 の係数
	const float h01{ -2.0f * r3 + 3.0f * r2 };       // v1 の係数
	const float h11{ r3 - r2 };
	
	return h00 * prevKey.value	+ h10 * durationOutTangent + h01 * nextKey.value + h11 * durationInTangent;
}

int Curve::AddKey(const CurveKey& _key)
{
	if (!IsFiniteKey(_key))
	{
		DEBUG_LOG_WARNING("無限大か非数が入ったキーはカーブに足せません\n");
		return -1;
	}

	// 入れる場所は_keyより前の時間のキーを数えた番号になる
	int index{ 0 };
	while (index < GetKeyCount() && keys[index].time < _key.time)
	{
		index++;
	}
	if (index < GetKeyCount() && keys[index].time == _key.time)
	{
		DEBUG_LOG_WARNING("時間 {} のキーはもうカーブにあります\n", _key.time);
		return -1;
	}
	keys.insert(keys.begin() + index, _key);
	return index;
}

int Curve::SetKey(int _index, const CurveKey& _key)
{
	if (!IsValidIndex(_index) || !IsFiniteKey(_key)) return -1;

	// 引いて動かしている途中で他のキーに重なっても どちらのキーも消えないように時間だけ元へ戻す
	CurveKey key{ _key };
	const bool isTaken{ std::any_of(keys.begin(), keys.end(), [&key](const CurveKey& _other) { return _other.time == key.time; }) };
	if (isTaken) key.time = keys[_index].time;

	// 抜いてから入れ直すと時間の順が保たれる 数は増えないので確保は起きない
	keys.erase(keys.begin() + _index);
	return AddKey(key);
}

bool Curve::RemoveKey(int _index)
{
	if (!IsValidIndex(_index)) return false;
	keys.erase(keys.begin() + _index);
	return true;
}

bool Curve::SetKeys(std::span<const CurveKey> _keys)
{
	if (!std::all_of(_keys.begin(), _keys.end(), IsFiniteKey))
	{
		DEBUG_LOG_WARNING("カーブのキーに無限大か非数があります\n");
		return false;
	}

	// 別の場所で並べ替えて 全部使えると分かってから入れる
	std::vector<CurveKey> sorted(_keys.begin(), _keys.end());
	std::sort(sorted.begin(), sorted.end(), [](const CurveKey& _left, const CurveKey& _right) { return _left.time < _right.time; });
	for (std::size_t i{ 1 }; i < sorted.size(); i++)
	{
		if (sorted[i - 1].time != sorted[i].time) continue;
		DEBUG_LOG_WARNING("カーブに時間 {} のキーが2つあります\n", sorted[i].time);
		return false;
	}
	keys = std::move(sorted);
	return true;
}

void Curve::Clear()
{
	keys.clear();
}
