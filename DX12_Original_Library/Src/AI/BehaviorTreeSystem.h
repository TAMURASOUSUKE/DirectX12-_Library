#pragma once
#include <stack>
#include <vector>
#include <cstdint>
#include "../Core/Handle/BlackboardHandle.h"
#include "../File/FileType.h"
#include "BehaviorTreeInternalType.h"

class BlackboardSystem;
class DebugUISystem;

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

	// 開発用の画面に出す個体の名前と 選ばれた時に付ける印の位置と半径を渡す
	void SetAgentDebugInfo(BehaviorAgentHandle _handle, const char* _name, const Vector3& _position, float _radius);

	// 選んだ個体の木とBBのWindowを出す
	void Draw(DebugUISystem& _debugUI);

	// 選んだ個体の印を返す 選んでいない時は半径が0
	Sphere GetSelectedMark() const;

	// 世代付きハンドルから木のデータを取り出す
	BehaviorTreeData* Lookup(BehaviorTreeHandle _handle);

	// 世代付きハンドルから個体のデータを取り出す
	BehaviorAgentData* Lookup(BehaviorAgentHandle _handle);

private:
	// 木が求める群れ用のキーを実際のBlackboardと照らし合わせて番号の対応を作る
	bool ResolveSharedKeys(const BehaviorTreeData& _tree, BlackboardHandle _sharedBlackboard, std::vector<int>& _outKeys);
	// 開発用の画面で選んだ個体を返す 選んでいない時と破棄された時はnullptr
	const BehaviorAgentData* FindSelectedAgent() const;
	// 木の表の1行を出す
	void DrawNode(DebugUISystem& _debugUI, const std::vector<BehaviorNode>& _nodes, const BehaviorAgentData& _agent, int _row) const;

private:
	BlackboardSystem* blackboardSystem{ nullptr }; // 個体のBlackboardを作る先
	std::vector<BehaviorTreeSlot> treeSlots{}; // 木の台帳
	std::stack<int> treeFreeList{}; // 破棄されて空いた木の席
	std::vector<BehaviorAgentSlot> agentSlots{}; // 個体の台帳
	std::stack<int> agentFreeList{}; // 破棄されて空いた個体の席
	std::vector<BehaviorAction> actions{}; // 名前で登録された行動
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	int selectedAgent{ -1 }; // 画面で選んだ個体の席の番号
	uint32_t selectedGeneration{ 0 }; // 選んだ時の席の世代
#endif
};
