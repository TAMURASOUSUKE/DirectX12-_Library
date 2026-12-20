#pragma once
#include <string>
#include <vector>
#include "NavigationTestType.h"

class NavigationTestAgent;
class NavigationTestWorld;

// Playerを決まった順に動かして 敵が期待どおりに動いたかを確かめる
class NavigationTestChecker
{
public:
	NavigationTestChecker() = default;
	~NavigationTestChecker() = default;

	// 敵を最初の位置へ戻して確かめ始める
	bool Start(NavigationTestWorld& _world);

	// 1回の固定更新の後に呼ぶ 記録を取って場面を進める
	void FixedUpdate(NavigationTestWorld& _world, float _deltaTime);

	bool IsRunning() const { return phase >= 0; }
	const std::vector<TestResult>& GetResults() const { return results; }
	std::string GetPhaseName() const;
	int GetFailedCount() const;

	// 全部の結果と更新にかかった時間を文字にする
	std::string GetReport() const;

private:
	// 敵1体の記録を進める
	void Record(const NavigationTestWorld& _world, int _index, float _deltaTime);

	// 今の場面が終わった時にPlayerとの距離などを確かめる
	void CheckPhase(const NavigationTestWorld& _world);

	// 最後まで見た記録を確かめる
	void CheckRecords(const NavigationTestWorld& _world);

	// 次の場面へPlayerを移す
	void BeginPhase(NavigationTestWorld& _world);

	// 追い付いた所と Playerに重なっていないことを確かめる
	void CheckCaught(const NavigationTestWorld& _world, int _index, const std::string& _name, NavMoverLeg _leg);

	// 結果を1つ足して 期待と違えばログにも出す
	void AddResult(const std::string& _name, bool _isPassed, const std::string& _detail);

private:
	std::vector<AgentRecord> records{}; // 敵ごとの記録
	std::vector<TestResult> results{}; // 確かめた結果
	float phaseTime{ 0.0f }; // 今の場面が始まってからの秒数
	float maxMoverTime{ 0.0f }; // UpdateMoversに一番長くかかったミリ秒
	double totalMoverTime{ 0.0 }; // UpdateMoversにかかったミリ秒の合計
	int updateCount{ 0 }; // 見た更新の回数
	int phase{ -1 }; // 今の場面の番号 -1なら動いていない
};
