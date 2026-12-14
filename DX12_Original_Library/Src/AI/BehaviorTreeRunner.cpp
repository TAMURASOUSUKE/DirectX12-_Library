#include <array>
#include "AIInternalConstant.h"
#include "BehaviorTreeRunner.h"

namespace
{
	// 条件が見ているBBとその中のキー番号を取り出す 
	const BlackboardData& SelectBlackboard(const BehaviorCondition& _condition, const BehaviorAgentData& _agent, const BlackboardData& _blackboard, 
		const BlackboardData* _sharedBlackboard, int& _outKey)
	{
		if (_condition.scope == BehaviorScopeKind::Own)
		{
			_outKey = _condition.key;
			return _blackboard;
		}
		// 群れ用の条件をもつ木の個体は作成の時に群れ用のBBが必ずついている
		_outKey = _agent.sharedKeys[_condition.key];
		return *_sharedBlackboard;
	}

	// 条件が今成り立っているか
	bool EvaluateCondition(const BehaviorCondition& _condition, const BehaviorAgentData& _agent, const BlackboardData& _blackboard, 
		const BlackboardData* _sharedBlackboard)
	{
		int key{ -1 };
		const BlackboardData& blackboard{ SelectBlackboard(_condition, _agent, _blackboard, _sharedBlackboard, key) };
		const BlackboardValue& current{ blackboard.values[key] };

		// 真偽は==と!=だけ
		if (current.index() == BLACKBOARD_BOOL_INDEX)
		{
			const bool isEqual{ std::get<bool>(current) == std::get<bool>(_condition.value) };
			return _condition.compare == BehaviorCompareKind::Equal ? isEqual : !isEqual;
		}

		const float left{ std::get<float>(current) }; // Blackboardの今の値
		const float right{ std::get<float>(_condition.value) }; // JSONに書かれた比べる相手
		switch (_condition.compare)
		{
		case BehaviorCompareKind::Equal: return left == right;
		case BehaviorCompareKind::NotEqual: return left != right;
		case BehaviorCompareKind::Less: return left < right;
		case BehaviorCompareKind::LessEqual: return left <= right;
		case BehaviorCompareKind::Greater: return left > right;
		case BehaviorCompareKind::GreaterEqual: return left >= right;
		}
		return false;
	}

	// 条件が見ているキーが前の更新の後に書き換えられたか
	bool IsConditionKeyChanged(const BehaviorCondition& _condition, const BehaviorAgentData& _agent, const BlackboardData& _blackboard, 
		const BlackboardData* _sharedBlackboard)
	{
		int key{ -1 }; 
		const BlackboardData& blackboard{ SelectBlackboard(_condition, _agent, _blackboard, _sharedBlackboard, key) };
		// 前の更新の時の書き換えの回数より後に変わったキーだけが対象
		const std::uint64_t seenCount{_condition.scope == BehaviorScopeKind::Own ? _agent.seenCount : _agent.sharedSeenCount };
		return blackboard.changedAt[key] > seenCount; // 前回より大きければ書き換えている
	}

	// 書き換えられたキーを見張っている条件を調べて中断するかを決める 中断するなら次に扱うノードと入り方を返す
	bool FindAbort(const BehaviorTreeData& _tree, const BehaviorAgentData& _agent, const BlackboardData& _blackboard, const BlackboardData* _sharedBlackboard, 
		int& _outNode, bool& _outIsEntering)
	{
		// 実行中の行動かた親をたどってRootまでの道を作る 下から上の順に入る
		std::array<int, MAX_BEHAVIOR_DEPTH> path{};
		int pathCount{ 0 };
		// 今実行中のノードから親までたどる条件
		for (int node{ _agent.runningNode }; node >= 0 && pathCount < MAX_BEHAVIOR_DEPTH; node = _tree.nodes[node].parent)
		{
			path[pathCount] = node;
			pathCount++;
		}

		// Rootに近い方から調べる(外側の条件ほど優先されるので先に見つけた物を採用する)
		for (int i{ pathCount - 1 }; i >= 0; i--)
		{
			const int node{ path[i] };
			const int parent{ _tree.nodes[node].parent };

			// 親がSelectorなら自分より前の兄弟の条件が真に変わったかを調べる
			if (parent >= 0 && _tree.nodes[parent].kind == BehaviorNodeKind::Selector)
			{
				// 親から自分の前までの条件を回す
				for (int sibling{ _tree.nodes[parent].firstChild }; sibling != node; sibling = _tree.nodes[sibling].nextSibling)
				{
					const BehaviorCondition& condition{ _tree.nodes[sibling].condition };
					if (!condition.isEnabled) continue;
					if (condition.abort != BehaviorAbortKind::LowerPriority && condition.abort != BehaviorAbortKind::Both) continue;
					// 見張っているKeyが書き換えられていなければ結果は前と同じなので変わらない
					if (!IsConditionKeyChanged(condition, _agent, _blackboard, _sharedBlackboard)) continue;
					if (!EvaluateCondition(condition, _agent, _blackboard, _sharedBlackboard)) continue;
					// 優先度の高い兄弟へ切り替える
					_outNode = sibling;
					_outIsEntering = true;
					return true;
				}
			}

			// 道の上のノード自身の条件が偽に変わったかを調べる
			const BehaviorCondition& condition{ _tree.nodes[node].condition };
			if (!condition.isEnabled) continue;
			if (condition.abort != BehaviorAbortKind::Self && condition.abort != BehaviorAbortKind::Both) continue;
			if (!IsConditionKeyChanged(condition, _agent, _blackboard, _sharedBlackboard)) continue;
			if (EvaluateCondition(condition, _agent, _blackboard, _sharedBlackboard)) continue;
			// このノードを失敗として終わらせて親へ伝える
			_outNode = node;
			_outIsEntering = false;
			return true;
		}
		return false;
	}

	// 行動の関数を呼ぶ
	BehaviorStatus CallAction(const BehaviorNode& _node, const std::vector<BehaviorAction>& _actions, const BehaviorActionContext& _context, bool _isAborted)
	{
		// 渡された情報を写して中断の合図だけを書き換える
		BehaviorActionContext context{ _context };
		context.isAborted = _isAborted;
		return _actions[_node.action].function(context);
	}
}

void BehaviorTreeRunner::Update(const BehaviorTreeData& _tree, BehaviorAgentData& _agent, const BlackboardData& _blackboard, const BlackboardData* _sharedBlackboard,
	const std::vector<BehaviorAction>& _actions, const BehaviorActionContext& _context)
{

}
