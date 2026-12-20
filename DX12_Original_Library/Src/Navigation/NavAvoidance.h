#pragma once
#include <vector>
#include "NavMoverInternalType.h"

// ほかの体とぶつからない速度を選ぶ
namespace NavAvoidance
{
	// 候補の速度に点数を付けて よい順に並べる
	void RankVelocities(const NavAvoidanceDesc& _desc, const std::vector<NavNeighbor>& _neighbors, std::vector<NavVelocityCandidate>& _outCandidates);
}
