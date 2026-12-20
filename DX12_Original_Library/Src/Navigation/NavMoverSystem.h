#pragma once
#include <cstdint>
#include <stack>
#include <vector>
#include "NavAirSearch.h"
#include "NavMoverInternalType.h"

class NavAirSystem;
class NavigationSystem;

// 経路に沿って動く体を管理する 位置はゲームが持ち ここは次に動く速度だけを決める
class NavMoverSystem
{
public:
	NavMoverSystem() = default;
	~NavMoverSystem() = default;

	NavMoverSystem(const NavMoverSystem& _other) = delete;
	NavMoverSystem& operator=(const NavMoverSystem& _other) = delete;

	// 台帳の初期化 経路を探す相手を受け取る
	void Setup(NavigationSystem& _ground, NavAirSystem& _sky);

	// 全部の動く体を破棄する
	void Shutdown();

	// 動く体を登録する
	NavMoverHandle Create(const NavMoverDesc& _desc, const Vector3& _position);

	// 動く体を破棄する
	bool Destroy(NavMoverHandle _handle);

	// ゲームが実際に動かした後の足元の位置と速度を伝える
	bool SetTransform(NavMoverHandle _handle, const Vector3& _position, const Vector3& _velocity);

	// 目的地を決める 毎フレーム呼んでよい(大きく動いた時だけ経路を探し直す)
	bool SetGoal(NavMoverHandle _handle, const Vector3& _goal, NavMoveMode _mode);

	// 決まった道筋に沿って飛ばす
	bool SetRoute(NavMoverHandle _handle, const NavPath& _route, bool _isLoop);

	// 点を順に回る巡回を最初の点から始める
	bool SetWaypoints(NavMoverHandle _handle, const std::vector<NavWaypoint>& _waypoints, bool _isLoop);

	// 追いかけるなどで止めた巡回を 向かっていた点から続ける
	bool ResumeWaypoints(NavMoverHandle _handle);

	// 目的地を捨てて止まる
	bool Stop(NavMoverHandle _handle);

	// 経路の検索を進めて 全部の体の次の速度を決める 固定更新の中で1回呼ぶ
	void Update(float _deltaTime, const std::vector<NavObstacle>& _obstacles);

	// 次の速度と今の段階を返す
	bool GetState(NavMoverHandle _handle, NavMoverState& _outState);

	// 進んでいる経路を返す
	bool GetPath(NavMoverHandle _handle, NavPath& _outPath);

private:
	// 世代付きハンドルから動く体を取り出す
	NavMoverData* Lookup(NavMoverHandle _handle);

	// 目的地を変えて 必要なら経路を探し直す
	void ChangeGoal(NavMoverData& _mover, const Vector3& _goal, NavMoveMode _mode);

	// 巡回をやめる 回る点と向かっていた番号は残す
	void PausePatrol(NavMoverData& _mover);

	// 巡回で向かう点を決めて そこへの経路を探し始める
	void HeadToWaypoint(NavMoverData& _mover, int _index);

	// 今の点に着いたか行けないかを見て 次の点へ進める
	void UpdateWaypoint(NavMoverData& _mover, float _deltaTime);

	// 順番を待っている体の経路の検索を 決めた数だけ進める
	void UpdateSearch();

	// 次に進む段階を決めて経路の検索を始める
	bool BeginSearch(NavMoverData& _mover);

	// 探し終えた経路を体へ渡す
	void FinishSearch(NavMoverData& _mover);

	// 経路の点を進めて 進みたい速度を返す
	Vector3 FollowPath(NavMoverData& _mover);

	// 段階の最後まで着いた時に次の段階へ移す
	void FinishLeg(NavMoverData& _mover);

	// 周りの体を避けた速度を返す
	Vector3 Avoid(const NavMoverData& _mover, int _index, const Vector3& _desired, const std::vector<NavObstacle>& _obstacles);

	// 避ける相手を1つ足す
	float GetBodyRadius(const NavMoverData& _mover);
	void AddNeighbor(const NavMoverData& _mover, const NavObstacle& _other, bool _isReciprocal);

private:
	NavAirSearch airSearch{}; // 数フレームに分ける空の検索
	std::vector<NavMoverSlot> slots{}; // 動く体の台帳
	std::vector<NavNeighbor> neighbors{}; // 避ける相手の作業用の並び
	std::vector<NavVelocityCandidate> candidates{}; // 速度の候補の作業用の並び
	std::stack<int> freeList{}; // 破棄されて空いた席
	NavigationSystem* ground{ nullptr }; // 歩ける面
	NavAirSystem* sky{ nullptr }; // 飛べる空間
	int searchIndex{ -1 }; // 経路を探している体の番号(-1なら誰も探していない)
	int lastSearchIndex{ -1 }; // 最後に探した体の番号(順番を公平に回す)
};
