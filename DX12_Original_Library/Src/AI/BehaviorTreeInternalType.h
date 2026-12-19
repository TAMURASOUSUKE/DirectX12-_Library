#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "AIType.h"
#include "../Collision/Collider.h"
#include "BlackboardInternalType.h"

// ビヘイビアツリーの内部だけで使う型を定義

// ノードの種類
enum class BehaviorNodeKind
{
	Selector, // 子を順に試して最初に成功した所で成功(優先順位)
	Sequence, // 子を順に行って全部成功したら成功(手順)
	Action, // 登録された行動の関数を呼ぶ葉
};

// 条件が変わった時に何を中断するか
enum class BehaviorAbortKind
{
	None, // 中断しない
	Self, // 自分の下が実行中の時に条件が偽になったら中断する
	LowerPriority, // 自分より後ろの兄弟が実行中の時に条件が真になったら中断して自分へ切り替える
	Both, // SelfとLowerPriorityの両方
};

// 条件の比べ方
enum class BehaviorCompareKind
{
	Equal, // ==
	NotEqual, // !=
	Less, // <
	LessEqual, // <=
	Greater, // >
	GreaterEqual, // >=
};

// 条件がどちらのBBを見るか
enum class BehaviorScopeKind
{
	Own, // 個体が自分だけで持つBB
	Shared, // 群れで共有するBB
};

// ノードにつける条件
struct BehaviorCondition
{
	bool isEnabled{ false }; // 条件がついているか
	BehaviorScopeKind scope{ BehaviorScopeKind::Own }; // どちらのBBを見るか
	int key{ -1 }; // Ownなら自分用のキーの番号 sharedなら木のsharedKeysの番号
	BehaviorCompareKind compare{ BehaviorCompareKind::Equal }; // 比べ方
	BlackboardValue value{}; // 比べる相手の値
	BehaviorAbortKind abort{ BehaviorAbortKind::None }; // 条件が変わった時の中断の仕方
};

// 開発用の画面に出すノードの最後の結果
enum class BehaviorNodeResult
{
	None, // まだ通っていない
	Success, // 成功
	Failure, // 失敗
	Running, // 実行中
	Aborted, // 条件が変わって中断された
	Blocked, // 条件が成り立たず入らなかった
};

// ノード1つの最後の結果の記録
struct BehaviorNodeTrace
{
	BehaviorNodeResult result{ BehaviorNodeResult::None }; // 最後の結果
	std::uint64_t updatedAt{ 0 }; // 記録した時の個体のupdateCount
};

// 木のノード一つ
struct BehaviorNode
{
	BehaviorNodeKind kind{ BehaviorNodeKind::Action }; // ノードの種類
	int parent{ -1 }; // 親の番号 Rootは-1
	int firstChild{ -1 }; // 最初の子の番号 いないなら-1
	int nextSibling{ -1 }; // 次の兄弟の番号 いないなら-1
	int action{ -1 }; // Actionの時に呼ぶ行動の番号
	BehaviorCondition condition{}; // このノードに入るための条件
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	std::string name{}; // 開発用の画面に出す名前 JSONに無ければ空
#endif
};

// 木が群れ用のBlackboardに求めるKey
struct BehaviorSharedKey
{
	std::string name{}; // キーの名前
	std::size_t valueIndex{ 0 }; // 求める型(BlackboardValueの並びの中の番号)
};

// 木1本分のデータ
struct BehaviorTreeData
{
	std::vector<BehaviorNode> nodes{}; // 0番がRoot
	std::vector<BehaviorSharedKey> sharedKeys{}; // 条件が見る群れ用のKeyの一覧
	int layout{ -1 }; // 個体の自分用のBlackboardの並びの番号
	int agentCount{ 0 }; // この木を使っている個体の数
};

struct BehaviorTreeSlot
{
	BehaviorTreeData data{}; // 木のデータ
	uint32_t generation{ 0 }; // 古いハンドルを見分ける世代
};

// 個体1体分のデータ
struct BehaviorAgentData
{
	BehaviorTreeHandle tree{}; // 実行する木
	BlackboardHandle blackboard{}; // 自分用のBB
	BlackboardHandle sharedBlackboard{}; // 群れ用のBB
	std::vector<int> sharedKeys{}; // 木のsharedKeysの番号から群れ用のBBのキーの番号への対応
	std::uint64_t userData{ 0 }; // 行動の関数へ渡す値
	std::uint64_t seenCount{ 0 }; // 前の更新の時の自分用のBBのchangeCount
	std::uint64_t sharedSeenCount{ 0 }; // 前の更新の時の群れ用のBBのchangeCount
	int runningNode{ -1 }; // 実行中の行動のノード番号(無いなら-1で次の更新は根から)
	bool isUpdating{ false }; // 更新の途中か
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	std::vector<BehaviorNodeTrace> traces{}; // ノードごとの最後の結果 番号は木のnodesと同じ
	Sphere mark{}; // 選ばれた時に付ける印 半径0なら付けない
	std::string name{}; // 開発用の画面に出す名前
	std::uint64_t updateCount{ 0 }; // 更新した回数
#endif
};

struct BehaviorAgentSlot
{
	BehaviorAgentData data{}; // 個体のデータ
	uint32_t generation{ 0 }; // 古いハンドルを見分ける世代
};

// 名前で登録された行動
struct BehaviorAction
{
	std::string name{}; // JSONから指す名前
	BehaviorActionFunction function{}; // 呼ぶ関数
};
