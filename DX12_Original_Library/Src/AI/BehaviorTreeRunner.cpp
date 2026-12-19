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
		// 実行中の行動から親をたどってRootまでの道を作る 下から上の順に入る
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


	// ここから下は開発用の画面で見せる結果の記録 Releaseでは何もしない
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	// ノードの結果を記録する
	void Record(BehaviorAgentData& _agent, int _node, BehaviorNodeResult _result)
	{
		_agent.traces[_node] = { _result, _agent.updateCount };
	}

	// ノードから親をたどって_endの手前まで同じ結果を記録する
	void RecordPath(const BehaviorTreeData& _tree, BehaviorAgentData& _agent, int _node, int _end, BehaviorNodeResult _result)
	{
		for (int node{ _node }; node != _end; node = _tree.nodes[node].parent)
		{
			Record(_agent, node, _result);
		}
	}
#else
	void Record(BehaviorAgentData&, int, BehaviorNodeResult) {}
	void RecordPath(const BehaviorTreeData&, BehaviorAgentData&, int, int, BehaviorNodeResult) {}
#endif

	// 終わったノードの成功か失敗を記録する
	void RecordFinish(BehaviorAgentData& _agent, int _node, BehaviorStatus _status)
	{
		Record(_agent, _node, _status == BehaviorStatus::Success ? BehaviorNodeResult::Success : BehaviorNodeResult::Failure);
	}
}

void BehaviorTreeRunner::Update(const BehaviorTreeData& _tree, BehaviorAgentData& _agent, const BlackboardData& _blackboard, const BlackboardData* _sharedBlackboard,
	const std::vector<BehaviorAction>& _actions, const BehaviorActionContext& _context)
{
	if (_tree.nodes.empty()) return;

#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	_agent.traces.resize(_tree.nodes.size());
	_agent.updateCount++; // 今回の更新で通ったノードを見分ける番号
#endif
	
	int node{ 0 }; // 今扱っているノード(実行中の行動が無ければRootから)
	bool isEntering{ true }; // trueならnodeヘこれから入る falseならnodeが終わってstatusを親へ伝える
	BehaviorStatus status{ BehaviorStatus::Failure }; // 終わったノードの結果

	const int runningNode{ _agent.runningNode };
	// 実行中の行動があってどちらかのBBが書き換えられた時だけ見張りの条件を調べる
	const bool isOwnChanged{ _blackboard.changeCount != _agent.seenCount };
	const bool isSharedChanged{ _sharedBlackboard && _sharedBlackboard->changeCount != _agent.sharedSeenCount };

	bool isAborted{ false };
	if (runningNode >= 0 && (isOwnChanged || isSharedChanged)) isAborted = FindAbort(_tree, _agent, _blackboard, _sharedBlackboard, node, isEntering);

	// ここまでの書き換えを見た事にする この後に呼ぶ行動が書いた分は次の更新で調べるので行動を呼ぶ前に覚える
	_agent.seenCount = _blackboard.changeCount;
	if (_sharedBlackboard) _agent.sharedSeenCount = _sharedBlackboard->changeCount;

	if (runningNode >= 0)
	{
		_agent.runningNode = -1;
		if (isAborted)
		{
			// 行動から見張りの条件が付いた所までを中断にする その上の親はこの後で結果が決まる
			RecordPath(_tree, _agent, runningNode, _tree.nodes[node].parent, BehaviorNodeResult::Aborted);
			// 中断された行動へ後片付けの合図を送る
			CallAction(_tree.nodes[runningNode], _actions, _context, true);
		}
		else
		{
			// 中断が無ければ木を上から調べ直さず実行中の行動だけを呼ぶ
			status = CallAction(_tree.nodes[runningNode], _actions, _context, false);
			if (status == BehaviorStatus::Running)
			{
				RecordPath(_tree, _agent, runningNode, -1, BehaviorNodeResult::Running);
				_agent.runningNode = runningNode;
				return;
			}
			RecordFinish(_agent, runningNode, status);
			// 行動が終わったのでその結果を親へ伝える所から続ける
			node = runningNode;
			isEntering = false;
		}
	}

	// 再帰を使わずにノードの番号と入り方の2つだけで木をたどる
	while (true)
	{
		const BehaviorNode& current{ _tree.nodes[node] };
		if (isEntering)
		{
			// 条件がついていて成り立たないなら中へ入らず失敗として伝える
			if (current.condition.isEnabled && !EvaluateCondition(current.condition, _agent, _blackboard, _sharedBlackboard))
			{
				Record(_agent, node, BehaviorNodeResult::Blocked);
				status = BehaviorStatus::Failure;
				isEntering = false;
				continue;
			}
			if (current.kind == BehaviorNodeKind::Action)
			{
				status = CallAction(current, _actions, _context, false);
				// まだ続くなら位置を覚えて今回の更新を終える
				if (status == BehaviorStatus::Running)
				{
					RecordPath(_tree, _agent, node, -1, BehaviorNodeResult::Running);
					_agent.runningNode = node;
					return;
				}
				RecordFinish(_agent, node, status);
				isEntering = false;
				continue;
			}
			// 子の無いSelectorは試す物が無いので失敗 子の無いSequenceは失敗した子が無いので成功
			if (current.firstChild < 0)
			{
				status = current.kind == BehaviorNodeKind::Selector ? BehaviorStatus::Failure : BehaviorStatus::Success;
				RecordFinish(_agent, node, status);
				isEntering = false;
				continue;
			}
			node = current.firstChild; // 最初の子へ入る
			continue;
		}

		// ここからはnodeが終わった後の処理 根が終わったら今回の更新は終わり
		if (current.parent < 0) return;

		// Selectorは子が成功したら終わり Sequenceは子が失敗したら終わり
		const bool isSelector{ _tree.nodes[current.parent].kind == BehaviorNodeKind::Selector };
		const bool isParentFinished{ isSelector ? status == BehaviorStatus::Success : status == BehaviorStatus::Failure };
		// 親が終わるか次の兄弟がいないなら親へ上がる
		if (isParentFinished || current.nextSibling < 0)
		{
			RecordFinish(_agent, current.parent, status);
			node = current.parent;
			continue;
		}
		node = current.nextSibling; // 次の兄弟へ入る
		isEntering = true;
	}
}
