#pragma once
#include <cstdint>
#include <unordered_map>
#include <vector>
#include "NavAirInternalType.h"

// 探している途中の箱
struct NavAirSearchNode
{
	Vector3 position{ Vector3::Zero }; // この箱を通る点
	NavAirCell cell{}; // 箱
	float cost{ 0.0f }; // 始点からの長さ
	int parent{ -1 }; // 1つ前の箱の番号
	bool isClosed{ false }; // 調べ終えたか
};

// 次に調べる候補
struct NavAirOpenNode
{
	float score{ 0.0f }; // 始点からの長さに目的地までの見積もりを足した値
	int index{ 0 }; // 探している途中の箱の番号
};

// 空の経路を1本探す 途中で止めて次のフレームに続きを進められる
class NavAirSearch
{
public:
	NavAirSearch() = default;
	~NavAirSearch() = default;

	NavAirSearch(const NavAirSearch& _other) = delete;
	NavAirSearch& operator=(const NavAirSearch& _other) = delete;

	// 始点と目的地を空きへ寄せて探し始める
	bool Begin(const NavAirData& _air, const Vector3& _start, const Vector3& _goal);

	// 指定した数の箱だけ調べる 調べ終えたらtrueを返す
	bool Step(const NavAirData& _air, int _count);

	// 見つけた箱の並びを まっすぐ飛べる所をつないだ経路へ直す
	void Finish(const NavAirData& _air, NavPath& _outPath);

	// これまでに調べた箱の数を返す
	int GetClosedCount() const { return closedCount; }

private:
	// 調べる候補へ箱を足す 既にある箱なら短くなる時だけ直す
	void Open(const NavAirCell& _cell, const Vector3& _position, int _parent, float _cost);

private:
	std::vector<NavAirSearchNode> searchNodes{}; // 探している途中の箱
	std::vector<NavAirOpenNode> openNodes{}; // 次に調べる候補(scoreが小さい物が先頭に来る並び)
	std::vector<NavAirCell> neighbors{}; // 隣の箱の作業用の並び
	std::vector<Vector3> roughPoints{}; // まっすぐに直す前の点
	std::unordered_map<std::uint64_t, int> nodeIndices{}; // 箱からsearchNodesの番号を引く表
	Vector3 start{ Vector3::Zero }; // 空きへ寄せた始点
	Vector3 goal{ Vector3::Zero }; // 空きへ寄せた目的地
	std::uint64_t goalKey{ 0 }; // 目的地の箱を表す数
	float nearestDistance{ 0.0f }; // 目的地に一番近い箱からの距離の2乗
	int nearest{ 0 }; // 着けなかった時に返す 目的地に一番近い箱
	int closedCount{ 0 }; // 調べ終えた箱の数
	bool isStraight{ false }; // まっすぐ飛べるので検索を省いたか
	bool isReached{ false }; // 目的地の箱に着いたか
};
