#include <string>
#include <utility>
#include "../Core/Handle/HandlePacking.h"
#include "../Debug/DebugLogs.h"
#include "AIInternalConstant.h"
#include "BehaviorTreeLoader.h"
#include "BlackboardLoader.h"
#include "BehaviorTreeRunner.h"
#include "BlackboardSystem.h"
#include "BehaviorTreeSystem.h"

void BehaviorTreeSystem::Setup(BlackboardSystem* _blackboardSystem)
{
	Shutdown(); 
	blackboardSystem = _blackboardSystem;
	treeSlots.reserve(MAX_BEHAVIOR_TREE_COUNT);
	agentSlots.reserve(MAX_BEHAVIOR_AGENT_COUNT);
	actions.reserve(MAX_BEHAVIOR_ACTION_COUNT);
}

void BehaviorTreeSystem::Shutdown()
{
	while (!treeFreeList.empty())
	{
		treeFreeList.pop();
	}
	while (!agentFreeList.empty())
	{
		agentFreeList.pop();
	}
	treeSlots.clear();
	agentSlots.clear();
	actions.clear();
	blackboardSystem = nullptr;
}

bool BehaviorTreeSystem::RegisterAction(const char* _name, BehaviorActionFunction _function)
{
	if (!_name || _name[0] == '\0' || !_function)
	{
		DEBUG_LOG_ERROR("行動の登録に渡された名前か関数が無効です\n");
		return false;
	}
	if (actions.size() >= MAX_BEHAVIOR_ACTION_COUNT)
	{
		DEBUG_LOG_ERROR("行動の登録上限に達しました\n");
		return false;
	}
	// 同じ名前を2回登録するとJSONからどちらを指すか決まらないので断る
	for (const BehaviorAction& action : actions)
	{
		if (action.name == _name)
		{
			DEBUG_LOG_ERROR("同じ名前の行動が既に登録されています Name : {}\n", _name);
			return false;
		}
	}
	actions.push_back({ _name, std::move(_function) });
	return true;
}

BehaviorTreeHandle BehaviorTreeSystem::CreateTree(const JSONDocument& _document)
{
	// 新しく確保できるかもしくは再利用できるか
	const bool canRegister{ !treeFreeList.empty() || treeSlots.size() < MAX_BEHAVIOR_TREE_COUNT };
	DEBUG_ASSERT(canRegister && "木の登録上限に達しました\n"); // 致命的なエラーなのでデバッグ時に止める
	if (!canRegister) return BehaviorTreeHandle{};

	// 読むのは部品に任せる
	std::string error{};
	// 個体の自分用のBBの並び
	BlackboardLayoutData layout{};
	const int blackboardIndex{_document.values.empty() ? -1 : _document.FindMember(0, "blackboard") };
	if (blackboardIndex >= 0 && !BlackboardLoader::Load(_document, blackboardIndex, layout, error))
	{
		DEBUG_LOG_ERROR("木のblackboardの読み込みに失敗しました Reason : {}\n", error);
		return BehaviorTreeHandle{};
	}

	BehaviorTreeData tree{};
	if (!BehaviorTreeLoader::Load(_document, layout, actions, tree, error))
	{
		DEBUG_LOG_ERROR("木の読み込みに失敗しました Reason : {}\n", error);
		return BehaviorTreeHandle{};
	}

	// 並びはBBの側に登録して木は番号を持つ
	tree.layout = blackboardSystem->RegisterLayout(layout);

	int index{ 0 };
	if (!treeFreeList.empty())
	{
		index = treeFreeList.top(); // 破棄された席を再利用する
		treeFreeList.pop();
		treeSlots[index].data = tree;
	}
	else
	{
		index = static_cast<int>(treeSlots.size()); // 空きがないなら新しく作る
		treeSlots.push_back({ tree, 0 }); // 新しく確保したので世代は0
	}
	return BehaviorTreeHandle{ PassKey{}, Pack(index, static_cast<int>(treeSlots[index].generation)) };
}

bool BehaviorTreeSystem::DestroyTree(BehaviorTreeHandle _handle)
{
	BehaviorTreeData* data{ Lookup(_handle) };
	if (!data)
	{
		DEBUG_LOG_ERROR("Lookupに失敗しました\n");
		return false;
	}

	if (data->agentCount > 0)
	{
		DEBUG_LOG_ERROR("この木を使っている個体がまだいるので消せませんでした\n");
		return false;
	}

	blackboardSystem->ReleaseLayout(data->layout);
	const int index{ UnpackIndex(_handle.GetRaw(PassKey{})) };
	treeSlots[index].data = BehaviorTreeData{};
	treeSlots[index].generation++; // 世代を上げて破棄前のハンドルを使えなくする
	treeFreeList.push(index);
	return true;
}

BehaviorAgentHandle BehaviorTreeSystem::CreateAgent(BehaviorTreeHandle _tree, std::uint64_t _userData, BlackboardHandle _sharedBlackboard)
{
	BehaviorTreeData* tree{ Lookup(_tree) };
	if (!tree)
	{
		DEBUG_LOG_ERROR("個体の作成に無効なBehaviorTreeHandleが渡されました\n");
		return BehaviorAgentHandle{};
	}

	const bool canRegister{ !agentFreeList.empty() || agentSlots.size() < MAX_BEHAVIOR_AGENT_COUNT };
	DEBUG_ASSERT(canRegister && "個体の登録上限に達しました\n"); // 致命的なエラーなのでデバッグ時に止める
	if (!canRegister) return BehaviorAgentHandle{};

	BehaviorAgentData agent{};
	agent.tree = _tree;
	agent.userData = _userData;

	// 群れ用のBBを先に確かめる 木が求めるキーが足りないなら何も作らず失敗する
	if (!ResolveSharedKeys(*tree, _sharedBlackboard, agent.sharedKeys)) return BehaviorAgentHandle{};
	agent.sharedBlackboard = _sharedBlackboard;

	// 自分用のBlackboardを木の並びから作る
	agent.blackboard = blackboardSystem->Create(tree->layout);
	if (!agent.blackboard.IsValid())
	{
		DEBUG_LOG_ERROR("個体の自分用のBlackboardの作成に失敗しました\n");
		return BehaviorAgentHandle{};
	}

	// 個体が使っている間は2つのBlackboardを外から破棄させない
	blackboardSystem->AddUse(agent.blackboard);
	if (agent.sharedBlackboard.IsValid()) blackboardSystem->AddUse(agent.sharedBlackboard);
	tree->agentCount++;

	int index{ 0 };
	if (!agentFreeList.empty())
	{
		index = agentFreeList.top(); // 破棄された席を再利用する
		agentFreeList.pop();
		agentSlots[index].data = agent;
	}
	else
	{
		index = static_cast<int>(agentSlots.size()); // 空きがないなら新しく作る
		agentSlots.push_back({ agent, 0 }); // 新しく確保したので世代は0
	}
	return BehaviorAgentHandle{ PassKey{}, Pack(index, static_cast<int>(agentSlots[index].generation)) };
}

bool BehaviorTreeSystem::DestroyAgent(BehaviorAgentHandle _handle)
{
	BehaviorAgentData* data{ Lookup(_handle) };
	if (!data)
	{
		DEBUG_LOG_ERROR("Lookupに失敗しました\n");
		return false;
	}
	if (data->isUpdating)
	{
		DEBUG_LOG_ERROR("更新の途中の個体の破棄は断ります\n");
		return false;
	}

	// 自分用のBBは個体と一緒に破棄し群れ用は使い終えた事だけを伝える
	blackboardSystem->RemoveUse(data->blackboard);
	blackboardSystem->Destroy(data->blackboard);
	if (data->sharedBlackboard.IsValid()) blackboardSystem->RemoveUse(data->sharedBlackboard);
	// 木の側の使っている個体の数を戻す
	BehaviorTreeData* tree{ Lookup(data->tree) };
	if (tree) tree->agentCount--;

	const int index{ UnpackIndex(_handle.GetRaw(PassKey{})) };
	agentSlots[index].data = BehaviorAgentData{};
	agentSlots[index].generation++; // 世代を上げて破棄前のハンドルを使えなくする
	agentFreeList.push(index);
	return true;
}

BlackboardHandle BehaviorTreeSystem::GetBlackboard(BehaviorAgentHandle _handle)
{
	BehaviorAgentData* data{ Lookup(_handle) };
	if (!data)
	{
		DEBUG_LOG_ERROR("無効なハンドル\n");
		return BlackboardHandle{};
	}
	return data->blackboard;
}

bool BehaviorTreeSystem::UpdateAgent(BehaviorAgentHandle _handle, float _deltaTime)
{
	BehaviorAgentData* agent{ Lookup(_handle) };
	if (!agent) return false;
	// 行動の関数の中から同じ個体の更新を呼ぶと実行中の位置が壊れるので断る
	if (agent->isUpdating)
	{
		DEBUG_LOG_ERROR("更新の途中の個体をもう一度更新しようとしました\n");
		return false;
	}
	const BehaviorTreeData* tree{ Lookup(agent->tree) };
	if (!tree) return false;

	// ハンドルから実体を引くのはここだけで実行の部品にはデータを渡す
	const BlackboardData* blackboard{ blackboardSystem->Lookup(agent->blackboard) };
	if (!blackboard) return false;
	const BlackboardData* sharedBlackboard{ nullptr };
	if (agent->sharedBlackboard.IsValid())
	{
		sharedBlackboard = blackboardSystem->Lookup(agent->sharedBlackboard);
		if (!sharedBlackboard) return false;
	}
	// 行動の関数へ渡す情報
	BehaviorActionContext context{};
	context.agent = _handle;
	context.blackboard = agent->blackboard;
	context.sharedBlackboard = agent->sharedBlackboard;
	context.userData = agent->userData;
	context.deltaTime = _deltaTime;

	agent->isUpdating = true;
	BehaviorTreeRunner::Update(*tree, *agent, *blackboard, sharedBlackboard, actions, context);
	agent->isUpdating = false;
	return true;
}

BehaviorTreeData* BehaviorTreeSystem::Lookup(BehaviorTreeHandle _handle)
{
	if (!_handle.IsValid())
	{
		DEBUG_LOG_ERROR("無効なハンドルです\n");
		return nullptr;
	}

	int packed{ _handle.GetRaw(PassKey{}) };
	int index{ UnpackIndex(packed) };
	if (index < 0 || index >= static_cast<int>(treeSlots.size()))
	{
		DEBUG_LOG_ERROR("ハンドルに範囲外のサイズが渡されました\n");
		return nullptr; // 範囲チェック
	}

	BehaviorTreeSlot& slot{ treeSlots[index] };
	// 世代チェック
	if (UnpackGen(packed) != static_cast<int>(slot.generation))
	{
		DEBUG_LOG_WARNING("世代が異なります\n");
		return nullptr; // 世代チェック
	}
	return &slot.data; // 実体を返す
}

BehaviorAgentData* BehaviorTreeSystem::Lookup(BehaviorAgentHandle _handle)
{
	if (!_handle.IsValid())
	{
		DEBUG_LOG_ERROR("無効なハンドルです\n");
		return nullptr;
	}

	int packed{ _handle.GetRaw(PassKey{}) };
	int index{ UnpackIndex(packed) };
	if (index < 0 || index >= static_cast<int>(agentSlots.size()))
	{
		DEBUG_LOG_ERROR("ハンドルに範囲外のサイズが渡されました\n");
		return nullptr; // 範囲チェック
	}

	BehaviorAgentSlot& slot{ agentSlots[index] };
	// 世代チェック
	if (UnpackGen(packed) != static_cast<int>(slot.generation))
	{
		DEBUG_LOG_WARNING("世代が異なります\n");
		return nullptr; // 世代チェック
	}
	return &slot.data; // 実体を返す
}

bool BehaviorTreeSystem::ResolveSharedKeys(const BehaviorTreeData& _tree, BlackboardHandle _sharedBlackboard, std::vector<int>& _outKeys)
{
	// 群れ用を付けない個体 木が群れ用の条件を持っているなら作れない
	if (!_sharedBlackboard.IsValid())
	{
		if (_tree.sharedKeys.empty()) return true;
		DEBUG_LOG_ERROR("この木は群れ用のBlackboardを見る条件を持っています 個体の作成に群れ用のBlackboardを渡してください\n");
		return false;
	}

	const BlackboardData* blackboard{ blackboardSystem->Lookup(_sharedBlackboard) };
	if (!blackboard)
	{
		DEBUG_LOG_ERROR("個体の作成に無効な群れ用のBlackboardが渡されました\n");
		return false;
	}
	const BlackboardLayoutData* layout{ blackboardSystem->LookupLayout(blackboard->layout) };
	if (!layout) return false;

	// 木が求めるキーを1つずつ名前で探して実際の番号を並べる
	std::vector<int> keys{};
	for (const BehaviorSharedKey& sharedKey : _tree.sharedKeys)
	{
		int found{ -1 };
		for (std::size_t i{ 0 }; i < layout->keyNames.size(); i++)
		{
			if (layout->keyNames[i] == sharedKey.name) found = static_cast<int>(i);
		}
		if (found < 0)
		{
			DEBUG_LOG_ERROR("木が求めるキーが群れ用のBlackboardにありません Key : {}\n", sharedKey.name);
			return false;
		}
		if (layout->defaultValues[found].index() != sharedKey.valueIndex)
		{
			DEBUG_LOG_ERROR("木が求めるキーの型が群れ用のBlackboardと違います Key : {}\n", sharedKey.name);
			return false;
		}
		keys.push_back(found);
	}
	_outKeys = keys;
	return true;
}
