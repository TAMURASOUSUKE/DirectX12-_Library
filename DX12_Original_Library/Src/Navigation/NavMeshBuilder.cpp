#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <thread>
#include "../Debug/DebugLogs.h"
#include "../External/recastnavigation/Detour/Include/DetourCommon.h"
#include "../External/recastnavigation/Detour/Include/DetourNavMeshBuilder.h"
#include "../External/recastnavigation/Recast/Include/Recast.h"
#include "NavigationInternalConstant.h"
#include "NavMeshBuilder.h"

namespace
{
	constexpr float CELL_PER_RADIUS{ 2.0f }; // 体の半径をいくつのマスに分けるか
	constexpr float MAX_CELL_PER_RADIUS{ 8.0f }; // マスを細かくする時の上限
	constexpr float SLOPE_CELL_COUNT{ 2.0f }; // 崖の縁かを調べる時に見る両隣のマスの間の数
	constexpr float HEIGHT_PER_CELL{ 0.25f }; // マスの幅に対する高さの刻み
	constexpr int MAX_HEIGHT_CELL_COUNT{ 8000 }; // 縦に並べる刻みの上限(Recastの13ビットの8191より少し小さくする)
	constexpr int BORDER_EXTRA_CELL_COUNT{ 3 }; // 隣のタイルと形を合わせるために半径の外側へ足すマス
	constexpr int MIN_REGION_LENGTH{ 8 }; // 残す領域の1辺のマス
	constexpr int MERGE_REGION_LENGTH{ 20 }; // 隣とまとめる領域の1辺のマス
	constexpr float MAX_EDGE_LENGTH{ 12.0f }; // 多角形の縁の長さの上限
	constexpr float MAX_EDGE_ERROR{ 1.3f }; // 縁をまっすぐに直す時に許すずれ(マス)
	constexpr float DETAIL_SAMPLE_LENGTH{ 6.0f }; // 高さを拾い直す間隔(マス)
}

namespace
{
	// 1タイルを作る途中で使うRecastの確保した物 抜ける時に必ず返す
	struct TileWork
	{
		TileWork() = default;
		~TileWork()
		{
			rcFreeHeightField(heightfield);
			rcFreeCompactHeightfield(compact);
			rcFreeContourSet(contours);
			rcFreePolyMesh(polyMesh);
			rcFreePolyMeshDetail(detailMesh);
		}
		TileWork(const TileWork& _other) = delete;
		TileWork& operator=(const TileWork& _other) = delete;

		rcHeightfield* heightfield{ rcAllocHeightfield() }; // 地形をマスに直した物
		rcCompactHeightfield* compact{ rcAllocCompactHeightfield() }; // 立てる空きだけを残した物
		rcContourSet* contours{ rcAllocContourSet() }; // 領域の輪郭
		rcPolyMesh* polyMesh{ rcAllocPolyMesh() }; // 多角形
		rcPolyMeshDetail* detailMesh{ rcAllocPolyMeshDetail() }; // 多角形の中の細かい高さ
	};

	// 全部のタイルで同じ値を使う設定
	struct BuildContext
	{
		std::vector<float> vertices{}; // x y zの順に詰めた頂点(Vector3は16バイトなのでそのまま渡せない)
		std::vector<std::vector<int>> tileIndices{}; // タイルごとの三角形の番号
		rcConfig config{}; // Recastの設定
		NavAgentDesc agent{}; // 体の種類
		float tileLength{ 0.0f }; // タイルの1辺の長さ
		float borderLength{ 0.0f }; // タイルの外側に足す幅
		int tileCountX{ 0 }; // X方向のタイルの数
		int tileCountZ{ 0 }; // Z方向のタイルの数
	};

	// 入力の値が使えるかを調べる
	bool Validate(const NavGeometry& _geometry, const NavAgentDesc& _agent, std::string& _outError)
	{
		if (_geometry.vertices.empty() || _geometry.indices.empty() || _geometry.indices.size() % 3 != 0)
		{
			_outError = "地形の三角形が無効です";
			return false;
		}
		for (const std::uint32_t index : _geometry.indices)
		{
			if (index >= _geometry.vertices.size())
			{
				_outError = "地形の三角形の番号が範囲外です";
				return false;
			}
		}
		for (const Vector3& vertex : _geometry.vertices)
		{
			if (!Vector3::IsFinite(vertex))
			{
				_outError = "地形の頂点に無効な値があります";
				return false;
			}
		}
		if (!(_agent.radius > 0.0f) || !(_agent.height > 0.0f) || !(_agent.stepHeight >= 0.0f) || !(_agent.slopeLimit > 0.0f) || !(_agent.slopeLimit < 90.0f * Math::DEG_TO_RAD))
		{
			_outError = "体の種類の値が無効です";
			return false;
		}
		return true;
	}

	// 体の種類と地形の広さからマスの大きさを決める
	void SetupConfig(const NavAgentDesc& _agent, BuildContext& _context)
	{
		rcConfig& config{ _context.config };
		rcCalcBounds(_context.vertices.data(), static_cast<int>(_context.vertices.size() / 3), config.bmin, config.bmax);

		// Recastは両隣のマスの高さの差が登れる段より大きいと崖の縁として外す 坂では両隣の差が tan(坂) * マスの幅 * 2 になるので これが段に収まるまでマスを細かくする
		const float slopeHeightRate{ std::tan(_agent.slopeLimit) * SLOPE_CELL_COUNT };
		const float minCellSize{ _agent.radius / MAX_CELL_PER_RADIUS };
		const float maxCellSize{ _agent.radius / CELL_PER_RADIUS };
		const float roughCellSize{ std::clamp(_agent.stepHeight / slopeHeightRate, minCellSize, maxCellSize) };
		// 縦の刻みは13ビットに収まる数にする
		const float cellHeight{ std::max(roughCellSize * HEIGHT_PER_CELL, (config.bmax[1] - config.bmin[1]) / MAX_HEIGHT_CELL_COUNT) };
		// 登れない段を登らせないように切り捨てて 切り捨てた後の高さでマスの幅を決め直す
		int climbCellCount{ static_cast<int>(std::floor(_agent.stepHeight / cellHeight)) };
		const float cellSize{ std::clamp(climbCellCount * cellHeight / slopeHeightRate, minCellSize, maxCellSize) };
		const int slopeClimbCellCount{ static_cast<int>(std::ceil(cellSize * slopeHeightRate / cellHeight)) };
		if (climbCellCount < slopeClimbCellCount)
		{
			// 段が小さすぎて細かさの上限に当たった時は坂を優先する
			climbCellCount = slopeClimbCellCount;
			DEBUG_LOG_WARNING("登れる段が体の半径に対して小さいため歩ける面では{}の段まで登れる扱いになります\n", climbCellCount * cellHeight);
		}

		config.cs = cellSize;
		config.ch = cellHeight;
		config.walkableSlopeAngle = _agent.slopeLimit * Math::RAD_TO_DEG;
		config.walkableHeight = static_cast<int>(std::ceil(_agent.height / cellHeight)); // 通れない所を通さないように切り上げる
		config.walkableClimb = climbCellCount;
		config.walkableRadius = static_cast<int>(std::ceil(_agent.radius / cellSize));
		config.maxEdgeLen = static_cast<int>(MAX_EDGE_LENGTH / cellSize);
		config.maxSimplificationError = MAX_EDGE_ERROR;
		config.minRegionArea = MIN_REGION_LENGTH * MIN_REGION_LENGTH;
		config.mergeRegionArea = MERGE_REGION_LENGTH * MERGE_REGION_LENGTH;
		config.maxVertsPerPoly = DT_VERTS_PER_POLYGON;
		config.tileSize = NAV_TILE_CELL_COUNT;
		config.borderSize = config.walkableRadius + BORDER_EXTRA_CELL_COUNT;
		config.width = config.tileSize + config.borderSize * 2;
		config.height = config.width;
		config.detailSampleDist = cellSize * DETAIL_SAMPLE_LENGTH;
		config.detailSampleMaxError = cellHeight;

		_context.agent = _agent;
		_context.tileLength = config.tileSize * cellSize;
		_context.borderLength = config.borderSize * cellSize;
		_context.tileCountX = std::max(1, static_cast<int>(std::ceil((config.bmax[0] - config.bmin[0]) / _context.tileLength)));
		_context.tileCountZ = std::max(1, static_cast<int>(std::ceil((config.bmax[2] - config.bmin[2]) / _context.tileLength)));
	}

	// 三角形を重なるタイルへ配る
	void DistributeTriangles(const NavGeometry& _geometry, BuildContext& _context)
	{
		_context.tileIndices.resize(static_cast<std::size_t>(_context.tileCountX) * _context.tileCountZ);
		for (std::size_t i{ 0 }; i < _geometry.indices.size(); i += 3)
		{
			const Vector3& a{ _geometry.vertices[_geometry.indices[i]] };
			const Vector3& b{ _geometry.vertices[_geometry.indices[i + 1]] };
			const Vector3& c{ _geometry.vertices[_geometry.indices[i + 2]] };
			// タイルは外側の幅の分だけ広く見るので三角形もその分広げて重なりを求める
			const float minX{ std::min({ a.x, b.x, c.x }) - _context.borderLength - _context.config.bmin[0] };
			const float maxX{ std::max({ a.x, b.x, c.x }) + _context.borderLength - _context.config.bmin[0] };
			const float minZ{ std::min({ a.z, b.z, c.z }) - _context.borderLength - _context.config.bmin[2] };
			const float maxZ{ std::max({ a.z, b.z, c.z }) + _context.borderLength - _context.config.bmin[2] };
			const int firstX{ std::max(0, static_cast<int>(std::floor(minX / _context.tileLength))) };
			const int lastX{ std::min(_context.tileCountX - 1, static_cast<int>(std::floor(maxX / _context.tileLength))) };
			const int firstZ{ std::max(0, static_cast<int>(std::floor(minZ / _context.tileLength))) };
			const int lastZ{ std::min(_context.tileCountZ - 1, static_cast<int>(std::floor(maxZ / _context.tileLength))) };
			for (int z{ firstZ }; z <= lastZ; z++)
			{
				for (int x{ firstX }; x <= lastX; x++)
				{
					std::vector<int>& indices{ _context.tileIndices[static_cast<std::size_t>(z) * _context.tileCountX + x] };
					indices.push_back(static_cast<int>(_geometry.indices[i]));
					indices.push_back(static_cast<int>(_geometry.indices[i + 1]));
					indices.push_back(static_cast<int>(_geometry.indices[i + 2]));
				}
			}
		}
	}

	// 1タイル分の歩ける面を作る 歩ける所が無いタイルは空のまま成功を返す
	bool BuildTile(const BuildContext& _context, int _tileX, int _tileZ, std::vector<std::uint8_t>& _outTile)
	{
		const std::vector<int>& indices{ _context.tileIndices[static_cast<std::size_t>(_tileZ) * _context.tileCountX + _tileX] };
		if (indices.empty()) return true;

		rcContext log{ false }; // Recastの記録は使わない
		rcConfig config{ _context.config };
		config.bmin[0] = _context.config.bmin[0] + _tileX * _context.tileLength - _context.borderLength;
		config.bmin[2] = _context.config.bmin[2] + _tileZ * _context.tileLength - _context.borderLength;
		config.bmax[0] = _context.config.bmin[0] + (_tileX + 1) * _context.tileLength + _context.borderLength;
		config.bmax[2] = _context.config.bmin[2] + (_tileZ + 1) * _context.tileLength + _context.borderLength;

		const int vertexCount{ static_cast<int>(_context.vertices.size() / 3) };
		const int triangleCount{ static_cast<int>(indices.size() / 3) };
		TileWork work{};
		if (!work.heightfield || !work.compact || !work.contours || !work.polyMesh || !work.detailMesh) return false;

		// 三角形をマスに直して急な坂の三角形には歩けない印を付ける
		std::vector<unsigned char> areas(triangleCount, RC_NULL_AREA);
		rcMarkWalkableTriangles(&log, config.walkableSlopeAngle, _context.vertices.data(), vertexCount, indices.data(), triangleCount, areas.data());
		if (!rcCreateHeightfield(&log, *work.heightfield, config.width, config.height, config.bmin, config.bmax, config.cs, config.ch)) return false;
		if (!rcRasterizeTriangles(&log, _context.vertices.data(), vertexCount, indices.data(), areas.data(), triangleCount, *work.heightfield, config.walkableClimb)) return false;

		// 低い段は歩ける所へ戻し 崖の縁と天井の低い所を外す
		rcFilterLowHangingWalkableObstacles(&log, config.walkableClimb, *work.heightfield);
		rcFilterLedgeSpans(&log, config.walkableHeight, config.walkableClimb, *work.heightfield);
		rcFilterWalkableLowHeightSpans(&log, config.walkableHeight, *work.heightfield);

		// 壁から体の半径だけ内側へ削る 経路は点として探すのでここで体の太さを済ませる
		if (!rcBuildCompactHeightfield(&log, config.walkableHeight, config.walkableClimb, *work.heightfield, *work.compact)) return false;
		if (!rcErodeWalkableArea(&log, config.walkableRadius, *work.compact)) return false;

		// つながった所を領域に分けて 輪郭から凸の多角形にする
		if (!rcBuildDistanceField(&log, *work.compact)) return false;
		if (!rcBuildRegions(&log, *work.compact, config.borderSize, config.minRegionArea, config.mergeRegionArea)) return false;
		if (!rcBuildContours(&log, *work.compact, config.maxSimplificationError, config.maxEdgeLen, *work.contours)) return false;
		if (work.contours->nconts == 0) return true;
		if (!rcBuildPolyMesh(&log, *work.contours, config.maxVertsPerPoly, *work.polyMesh)) return false;
		if (work.polyMesh->npolys == 0) return true;
		if (!rcBuildPolyMeshDetail(&log, *work.polyMesh, *work.compact, config.detailSampleDist, config.detailSampleMaxError, *work.detailMesh)) return false;

		// 検索の時に通してよい印を付ける
		for (int i{ 0 }; i < work.polyMesh->npolys; i++)
		{
			work.polyMesh->flags[i] = work.polyMesh->areas[i] == RC_NULL_AREA ? 0 : NAV_WALKABLE_FLAG;
			work.polyMesh->areas[i] = 0; // 場所ごとの通りやすさは今は全部同じ
		}

		dtNavMeshCreateParams params{};
		params.verts = work.polyMesh->verts;
		params.vertCount = work.polyMesh->nverts;
		params.polys = work.polyMesh->polys;
		params.polyFlags = work.polyMesh->flags;
		params.polyAreas = work.polyMesh->areas;
		params.polyCount = work.polyMesh->npolys;
		params.nvp = work.polyMesh->nvp;
		params.detailMeshes = work.detailMesh->meshes;
		params.detailVerts = work.detailMesh->verts;
		params.detailVertsCount = work.detailMesh->nverts;
		params.detailTris = work.detailMesh->tris;
		params.detailTriCount = work.detailMesh->ntris;
		params.tileX = _tileX;
		params.tileY = _tileZ; // Detourは平面の2つ目の軸をYと呼ぶ
		rcVcopy(params.bmin, work.polyMesh->bmin);
		rcVcopy(params.bmax, work.polyMesh->bmax);
		params.walkableHeight = _context.agent.height;
		params.walkableRadius = _context.agent.radius;
		params.walkableClimb = config.walkableClimb * config.ch;
		params.cs = config.cs;
		params.ch = config.ch;
		params.buildBvTree = true; // 近い多角形を探す時に全部を見なくて済むようにする

		unsigned char* data{ nullptr };
		int size{ 0 };
		if (!dtCreateNavMeshData(&params, &data, &size)) return false;
		_outTile.assign(data, data + size);
		dtFree(data); // 写し終えたのでDetourの確保した分を返す
		return true;
	}
}

bool NavMeshBuilder::Build(const NavGeometry& _geometry, const NavAgentDesc& _agent, NavMeshBuildData& _outData, std::string& _outError)
{
	if (!Validate(_geometry, _agent, _outError)) return false;

	BuildContext context{};
	context.vertices.reserve(_geometry.vertices.size() * 3);
	for (const Vector3& vertex : _geometry.vertices)
	{
		context.vertices.insert(context.vertices.end(), { vertex.x, vertex.y, vertex.z });
	}
	SetupConfig(_agent, context);
	DistributeTriangles(_geometry, context);

	// タイルは互いに関係なく作れるので 空いたスレッドが次の番号を取って進める
	const int tileCount{ context.tileCountX * context.tileCountZ };
	std::vector<std::vector<std::uint8_t>> tiles(tileCount);
	std::atomic<int> nextTile{ 0 };
	std::atomic<bool> isFailed{ false };
	std::vector<std::thread> threads{};
	const unsigned int threadCount{ std::max(1u, std::thread::hardware_concurrency()) };
	for (unsigned int i{ 0 }; i < threadCount; i++)
	{
		threads.emplace_back([&]()
			{
				// fetch_addは今の番号を受け取るのと1つ進めるのを同時に行うので同じタイルを2つのスレッドが取らない
				for (int tile{ nextTile.fetch_add(1) }; tile < tileCount && !isFailed; tile = nextTile.fetch_add(1))
				{
					if (!BuildTile(context, tile % context.tileCountX, tile / context.tileCountX, tiles[tile])) isFailed = true;
				}
			});
	}
	for (std::thread& thread : threads)
	{
		thread.join();
	}
	if (isFailed)
	{
		_outError = "タイルの作成に失敗しました";
		return false;
	}

	// 中身のあるタイルだけを残して 多角形の一番多いタイルの数を調べる
	NavMeshBuildData result{};
	int maxPolygonCount{ 0 };
	for (std::vector<std::uint8_t>& tile : tiles)
	{
		if (tile.empty()) continue;
		const dtMeshHeader* header{ reinterpret_cast<const dtMeshHeader*>(tile.data()) };
		maxPolygonCount = std::max(maxPolygonCount, header->polyCount);
		result.tiles.push_back(std::move(tile));
	}
	if (result.tiles.empty())
	{
		_outError = "歩ける所がありません";
		return false;
	}

	rcVcopy(result.params.orig, context.config.bmin);
	result.params.tileWidth = context.tileLength;
	result.params.tileHeight = context.tileLength;
	result.params.maxTiles = tileCount;
	result.params.maxPolys = static_cast<int>(dtNextPow2(static_cast<unsigned int>(maxPolygonCount)));
	result.agent = _agent;
	// Detourは多角形の番号を タイルの番号と中の番号をつないだ数で表すので合計のビット数に上限がある
	const unsigned int tileBits{ dtIlog2(dtNextPow2(static_cast<unsigned int>(tileCount))) };
	const unsigned int polygonBits{ dtIlog2(static_cast<unsigned int>(result.params.maxPolys)) };
	if (tileBits + polygonBits > NAV_ID_BITS)
	{
		_outError = "地形が広すぎるか体の半径が小さすぎます";
		return false;
	}
	_outData = std::move(result);
	return true;
}
