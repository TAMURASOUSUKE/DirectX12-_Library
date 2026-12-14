#pragma once
#include <stack>
#include <vector>
#include <cstdint>
#include "../Core/Handle/BlackboardHandle.h"
#include "../File/FileType.h"
#include "BehaviorTreeInternalType.h"

class BlackboardSystem;

// BTの個体の生成・更新・破棄を管理する
class BehaviorTreeSystem
{
public:
	BehaviorTreeSystem() = default;
	~BehaviorTreeSystem() = default;

	BehaviorTreeSystem(const BehaviorTreeSystem& _other) = delete;
	BehaviorTreeSystem& operator=(const BehaviorTreeSystem& _other) = delete;

	// 台帳の初期化
	void Setup(BlackboardSystem* _blackboardSystem);

	// 台帳と全部の木と個体と登録された行動を破棄する
	void Shutdown();

	// 行動の関数を名前で登録する
	bool RegisterAction(const char* _name, BehaviorActionFunction _function);

	// JSONの文書から木を作る
	BehaviorTreeHandle CreateTree(const JSONDocument& _document);

	// 木を破棄する
	bool DestroyTree(BehaviorTreeHandle _handle);

	// 木を実行する個体を作る
	BehaviorAgentHandle CreateAgent(BehaviorTreeHandle _tree, std::uint64_t _userData, BlackboardHandle _sharedBlackboard);

	// 個体と自分用のBlackboardを破棄する
	bool DestroyAgent(BehaviorAgentHandle _handle);

	// 個体の自分用のBlackboardを返す
	BlackboardHandle GetBlackboard(BehaviorAgentHandle _handle);

	// 個体の木を1回分進める
	bool UpdateAgent(BehaviorAgentHandle _handle, float _deltaTime);

	// 世代付きハンドルから木のデータを取り出す
	BehaviorTreeData* Lookup(BehaviorTreeHandle _handle);

	// 世代付きハンドルから個体のデータを取り出す
	BehaviorAgentData* Lookup(BehaviorAgentHandle _handle);

private:
	// 木が求める群れ用のキーを実際のBlackboardと照らし合わせて番号の対応を作る
	bool ResolveSharedKeys(const BehaviorTreeData& _tree, BlackboardHandle _sharedBlackboard, std::vector<int>& _outKeys);

private:
	BlackboardSystem* blackboardSystem{ nullptr }; // 個体のBlackboardを作る先
	std::vector<BehaviorTreeSlot> treeSlots{}; // 木の台帳
	std::stack<int> treeFreeList{}; // 破棄されて空いた木の席
	std::vector<BehaviorAgentSlot> agentSlots{}; // 個体の台帳
	std::stack<int> agentFreeList{}; // 破棄されて空いた個体の席
	std::vector<BehaviorAction> actions{}; // 名前で登録された行動
};
