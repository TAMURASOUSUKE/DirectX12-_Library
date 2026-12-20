#pragma once
#include <cstdint>
#include <vector>
#include "NavigationType.h"

// 飛べる空間の内部だけで使う型を定義(ユーザーに公開しない)

// 八分木の節が指す物
enum class NavAirNodeKind : std::uint32_t
{
	Free, // 全部が空いている
	Solid, // 全部が埋まっている
	Branch, // 8つの子に分かれている(葉の1つ上より上の段)
	Leaf, // 4x4x4のマスを64ビットで持つ
};

// 八分木の節(子は8つ続けて並べるので先頭の番号だけを持つ)
struct NavAirNode
{
	std::uint32_t index{ 0 }; // Branchなら子の先頭の番号 Leafなら葉の番号
	NavAirNodeKind kind{ NavAirNodeKind::Free }; // 指す物
};

// 大きさの違う空きの箱を1つ指す 座標はその段の箱の大きさで数えた番号
struct NavAirCell
{
	int level{ 0 }; // 段(0が一番細かいマスで1つ上がるごとに1辺が2倍)
	int x{ 0 }; // Xの番号
	int y{ 0 }; // Yの番号
	int z{ 0 }; // Zの番号
};

// 飛べる空間一つ分のデータ
struct NavAirData
{
	std::vector<NavAirNode> nodes{}; // 八分木の節(0番が根)
	std::vector<std::uint64_t> leaves{}; // 葉のマス(埋まっているマスのビットが1)
	NavAirDesc desc{}; // この空間を作った設定
	int rootLevel{ 0 }; // 根の段
};

struct NavAirSlot
{
	NavAirData data{}; // 飛べる空間のデータ
	uint32_t generation{ 0 }; // 古いハンドルを見分ける世代
};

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

// 保存したデータの先頭
struct NavAirFileHeader
{
	NavAirDesc desc{}; // この空間を作った設定
	std::uint32_t magic{ 0 }; // 飛べる空間のデータである印
	std::uint32_t version{ 0 }; // 保存の形の番号
	std::uint32_t nodeCount{ 0 }; // 節の数
	std::uint32_t leafCount{ 0 }; // 葉の数
	std::int32_t rootLevel{ 0 }; // 根の段
};
