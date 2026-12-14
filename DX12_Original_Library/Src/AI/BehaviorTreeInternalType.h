#include <cstdint>
#include <string>
#include <vector>
#include "AIType.h"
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
