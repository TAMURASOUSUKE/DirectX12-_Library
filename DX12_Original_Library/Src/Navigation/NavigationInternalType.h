#pragma once
#include <cstdint>
#include <memory>
#include <vector>
#include "../External/recastnavigation/Detour/Include/DetourNavMesh.h"
#include "../External/recastnavigation/Detour/Include/DetourNavMeshQuery.h"
#include "NavigationType.h"

// 経路探索の内部だけで使う型を定義(ユーザーに公開しない)

// Detourが確保した歩ける面を返す
struct NavMeshDeleter
{
	void operator()(dtNavMesh* _mesh) const { dtFreeNavMesh(_mesh); }
};

// Detourが確保した検索の作業場所を返す
struct NavMeshQueryDeleter
{
	void operator()(dtNavMeshQuery* _query) const { dtFreeNavMeshQuery(_query); }
};

// 作った歩ける面の元データ このまま保存できる
struct NavMeshBuildData
{
	std::vector<std::vector<std::uint8_t>> tiles{}; // タイルごとのDetourのデータ
	dtNavMeshParams params{}; // タイルの大きさと並べ始める位置
	NavAgentDesc agent{}; // この面を作った体の種類
};

// 歩ける面一つ分のデータ
struct NavMeshData
{
	NavMeshBuildData source{}; // meshが中を指しているので一緒に持つ
	std::unique_ptr<dtNavMesh, NavMeshDeleter> mesh{}; // 歩ける面
	std::unique_ptr<dtNavMeshQuery, NavMeshQueryDeleter> query{}; // その場で終える検索の作業場所
};

struct NavMeshSlot
{
	NavMeshData data{}; // 歩ける面のデータ
	uint32_t generation{ 0 }; // 古いハンドルを見分ける世代
};

// 保存したデータの先頭
struct NavMeshFileHeader
{
	dtNavMeshParams params{}; // タイルの大きさと並べ始める位置
	NavAgentDesc agent{}; // この面を作った体の種類
	std::uint32_t magic{ 0 }; // 歩ける面のデータである印
	std::uint32_t version{ 0 }; // 保存の形の番号
	std::uint32_t tileCount{ 0 }; // 続くタイルの数
};
