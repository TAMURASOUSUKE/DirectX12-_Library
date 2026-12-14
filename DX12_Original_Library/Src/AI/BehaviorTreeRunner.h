#pragma once
#include <vector>
#include "BehaviorTreeInternalType.h"

// 木を1回分すすめる
namespace BehaviorTreeRunner
{
	// 個体の木を一回分すすめる
	void Update(const BehaviorTreeData& _tree, BehaviorAgentData& _agent, const BlackboardData& _blackboard, const BlackboardData* _sharedBlackboard, 
		const std::vector<BehaviorAction>& _actions, const BehaviorActionContext& _context);
}
