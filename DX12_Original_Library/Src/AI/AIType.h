#pragma once
#include <cstdint>
#include <functional>
#include "../Core/Handle/BlackboardHandle.h"
#include "../Core/Handle/BehaviorTreeHandle.h"
#include "../Core/Handle/BehaviorAgentHandle.h"

// AI機能でユーザーに公開する型

// 行動の関数が返す結果
enum class BehaviorStatus
{
	Success, // 成功して終わった
	Failure, // 失敗して終わった
	Running, // まだ続いている(次の更新でも呼ばれる状態)
};

// 行動の関数へ渡される情報
struct BehaviorActionContext
{
	BehaviorAgentHandle agent{}; // この行動を行っている個体
	BlackboardHandle blackboard{}; // 個体が自分だけで持つBB
	BlackboardHandle sharedBlackboard{}; // 群れで共有するBB(付けていないなら無効なハンドル)

	std::uint64_t userData{ 0 }; // 個体の作成時に渡された値(敵のIDなど)
	float deltaTime{ 0.0f }; // 前の更新からの経過秒
	bool isAborted{ false }; // trueなら条件の変化で中断された合図(後片付けだけ行う 戻り値は使われない)
};

// 行動の関数(名前で登録して木のJSONから名前で指す)
using BehaviorActionFunction = std::function<BehaviorStatus(const BehaviorActionContext&)>;
