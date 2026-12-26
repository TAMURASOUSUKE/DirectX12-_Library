#include <algorithm>
#include <cmath>
#include "../Core/Handle/HandlePacking.h"
#include "../Debug/DebugLogs.h"
#include "NavigationInternalConstant.h"
#include "NavAirSystem.h"
#include "NavAvoidance.h"
#include "NavLinkFinder.h"
#include "NavigationSystem.h"
#include "NavMoverSystem.h"

namespace
{
	constexpr float CORNER_RADIUS_RATE{ 0.5f }; // 曲がり角を通ったとみなす距離(体の半径に対する割合)
	constexpr float STRAY_RADIUS_RATE{ 6.0f }; // 経路からこれだけ離れたら探し直す(体の半径の何倍か)
	constexpr float LINK_RANGE_RATE{ 40.0f }; // 離着陸の点を探す範囲(体の半径の何倍か)
	constexpr float AVOID_HORIZON{ 2.0f }; // 何秒先までのぶつかりを避けるか
	constexpr float WALL_CHECK_TIME{ 0.3f }; // 避けた先に壁が無いかを見る秒数
	constexpr float PASS_AHEAD_TIME{ 0.1f }; // 巡回の点を通り過ぎる時に何秒前から次の経路を探し始めるか
	constexpr float SEARCH_BEGIN_COST{ 0.1f }; // 検索を1本始めるのに使う量(1回の更新で使える量に対する割合)
}

namespace
{
	// 足元から体の中心までの高さを返す
	Vector3 ToCenter(const NavMoverData& _mover)
	{
		return Vector3::Up * (_mover.desc.height * 0.5f);
	}

	// 歩く段階では高さを除いた差を返す 坂の上り下りはゲームの移動処理が決める
	Vector3 ToOffset(const NavMoverData& _mover, const Vector3& _point)
	{
		if (_mover.state.leg == NavMoverLeg::Walk) return Vector3{ _point.x - _mover.position.x, 0.0f, _point.z - _mover.position.z };
		return _point - (_mover.position + ToCenter(_mover));
	}

	// 点から線分までの距離を返す
	float GetSegmentDistance(const Vector3& _toStart, const Vector3& _toEnd)
	{
		const Vector3 segment{ _toEnd - _toStart };
		const float lengthSquared{ segment.LengthSquared() };
		if (lengthSquared <= 0.0f) return _toStart.Length();
		const float rate{ std::clamp(-Vector3::Dot(_toStart, segment) / lengthSquared, 0.0f, 1.0f) };
		return (_toStart + segment * rate).Length();
	}

	// 真上か真下へ動く段階かを返す
	bool IsVerticalLeg(NavMoverLeg _leg)
	{
		return _leg == NavMoverLeg::TakeOff || _leg == NavMoverLeg::Land;
	}

	// 経路の最後の点から離れて止まってよい距離を返す
	float GetStopDistance(const NavMoverData& _mover)
	{
		// 離着陸の点と道筋の途中はぴったり合わせたいので 広い到着の距離は本当の目的地だけに使う
		const bool isGoalLeg{ !_mover.isRoute && !IsVerticalLeg(_mover.state.leg) && (_mover.mode == NavMoveMode::Fly) == _mover.isFlying };
		return isGoalLeg ? _mover.desc.arriveDistance : 0.0f;
	}

	// 今向かっている巡回の点を 止まらずに通り過ぎるかを返す
	bool IsPassingWaypoint(const NavMoverData& _mover)
	{
		if (!_mover.isPatrolling) return false;
		// 待つ点と 戻らない巡回の最後の点では止まる
		const bool isLastWaypoint{ !_mover.isPatrolLoop && _mover.nextWaypoint + 1 == static_cast<int>(_mover.waypoints.size()) };
		if (_mover.waypoints[_mover.nextWaypoint].waitTime > 0.0f || isLastWaypoint) return false;
		return GetStopDistance(_mover) > 0.0f; // 離着陸の点へ向かう途中では止まる
	}
}

void NavMoverSystem::Setup(NavigationSystem& _ground, NavAirSystem& _sky)
{
	Shutdown();
	ground = &_ground;
	sky = &_sky;
	slots.reserve(MAX_NAV_MOVER_COUNT);
}

void NavMoverSystem::Shutdown()
{
	slots.clear();
	while (!freeList.empty())
	{
		freeList.pop();
	}
	ground = nullptr;
	sky = nullptr;
	searchIndex = -1;
	lastSearchIndex = -1;
}

NavMoverHandle NavMoverSystem::Create(const NavMoverDesc& _desc, const Vector3& _position)
{
	const bool isValidSize{ _desc.radius > 0.0f && _desc.height > 0.0f && _desc.walkSpeed > 0.0f && _desc.flySpeed > 0.0f && _desc.acceleration > 0.0f };
	const bool isValidDistance{ _desc.arriveDistance > 0.0f && _desc.replanDistance > 0.0f };
	if (!isValidSize || !isValidDistance || !Vector3::IsFinite(_position))
	{
		DEBUG_LOG_ERROR("動く体の設定が無効です\n");
		return NavMoverHandle{};
	}

	// 新しく確保できるか再利用できるか
	const bool canRegister{ !freeList.empty() || slots.size() < MAX_NAV_MOVER_COUNT };
	DEBUG_ASSERT(canRegister && "動く体の登録上限に達しました\n");
	if (!canRegister) return NavMoverHandle{};

	int index{ static_cast<int>(slots.size()) };
	if (!freeList.empty())
	{
		index = freeList.top(); // 破棄された席を再利用する
		freeList.pop();
	}
	else
	{
		slots.push_back(NavMoverSlot{}); // 空きがないなら新しく作る
	}
	NavMoverSlot& slot{ slots[index] };
	slot.isUsed = true;
	slot.data = NavMoverData{};
	slot.data.desc = _desc;
	slot.data.position = _position;
	slot.data.linkRange = _desc.radius * LINK_RANGE_RATE;
	slot.data.isFlying = _desc.isFlying;
	slot.data.state.leg = _desc.isFlying ? NavMoverLeg::Fly : NavMoverLeg::Walk;
	return NavMoverHandle{ PassKey{}, Pack(index, static_cast<int>(slot.generation)) };
}

bool NavMoverSystem::Destroy(NavMoverHandle _handle)
{
	if (!Lookup(_handle)) return false;
	const int index{ UnpackIndex(_handle.GetRaw(PassKey{})) };
	if (searchIndex == index) searchIndex = -1; // 探している途中の経路を捨てる
	slots[index].data = NavMoverData{};
	slots[index].isUsed = false;
	slots[index].generation = NextGeneration(slots[index].generation); // 世代を上げて破棄前のハンドルを使えなくする
	freeList.push(index);
	return true;
}

bool NavMoverSystem::SetTransform(NavMoverHandle _handle, const Vector3& _position, const Vector3& _velocity)
{
	NavMoverData* mover{ Lookup(_handle) };
	if (!mover || !Vector3::IsFinite(_position) || !Vector3::IsFinite(_velocity)) return false;
	mover->position = _position;
	mover->velocity = _velocity;
	return true;
}

bool NavMoverSystem::SetGoal(NavMoverHandle _handle, const Vector3& _goal, NavMoveMode _mode)
{
	NavMoverData* mover{ Lookup(_handle) };
	if (!mover || !Vector3::IsFinite(_goal)) return false;
	PausePatrol(*mover); // ゲームが行き先を決めたので巡回より優先する
	ChangeGoal(*mover, _goal, _mode);
	return true;
}

bool NavMoverSystem::SetRoute(NavMoverHandle _handle, const NavPath& _route, bool _isLoop)
{
	NavMoverData* mover{ Lookup(_handle) };
	if (!mover || !mover->isFlying || _route.points.size() < 2) return false;
	const int index{ UnpackIndex(_handle.GetRaw(PassKey{})) };
	if (searchIndex == index) searchIndex = -1;
	PausePatrol(*mover);
	mover->isSearching = false;
	mover->path = _route;
	mover->nextPoint = 0;
	mover->isRoute = true;
	mover->isRouteLoop = _isLoop;
	mover->isPlanNeeded = false;
	mover->hasGoal = true;
	mover->state.leg = NavMoverLeg::Fly;
	mover->state.status = NavMoverStatus::Moving;
	return true;
}

bool NavMoverSystem::SetWaypoints(NavMoverHandle _handle, const std::vector<NavWaypoint>& _waypoints, bool _isLoop)
{
	NavMoverData* mover{ Lookup(_handle) };
	if (!mover || _waypoints.empty()) return false;
	for (const NavWaypoint& waypoint : _waypoints)
	{
		if (!Vector3::IsFinite(waypoint.position) || !(waypoint.waitTime >= 0.0f)) return false;
	}
	mover->waypoints = _waypoints;
	mover->isPatrolLoop = _isLoop && _waypoints.size() > 1; // 1点だけなら着いた所で終わる
	mover->isPatrolling = true;
	mover->skippedCount = 0;
	HeadToWaypoint(*mover, 0);
	return true;
}

bool NavMoverSystem::ResumeWaypoints(NavMoverHandle _handle)
{
	NavMoverData* mover{ Lookup(_handle) };
	if (!mover || mover->waypoints.empty()) return false;
	if (mover->isPatrolling) return true; // もう巡回しているので そのまま続ける
	mover->isPatrolling = true;
	mover->skippedCount = 0;
	HeadToWaypoint(*mover, mover->nextWaypoint);
	return true;
}

bool NavMoverSystem::Stop(NavMoverHandle _handle)
{
	NavMoverData* mover{ Lookup(_handle) };
	if (!mover) return false;
	const int index{ UnpackIndex(_handle.GetRaw(PassKey{})) };
	if (searchIndex == index) searchIndex = -1;
	PausePatrol(*mover);
	mover->isSearching = false;
	mover->path.points.clear();
	mover->hasGoal = false;
	mover->isRoute = false;
	mover->isPlanNeeded = false;
	mover->state.leg = mover->isFlying ? NavMoverLeg::Fly : NavMoverLeg::Walk;
	mover->state.status = NavMoverStatus::Idle;
	return true;
}

void NavMoverSystem::Update(float _deltaTime, const std::vector<NavObstacle>& _obstacles)
{
	if (!ground || !sky || !(_deltaTime > 0.0f)) return;
	for (NavMoverSlot& slot : slots)
	{
		if (slot.isUsed) UpdateWaypoint(slot.data, _deltaTime); // 次の点への経路をこの更新から探せるように検索の前に進める
	}
	UpdateSearch();
	for (int i{ 0 }; i < static_cast<int>(slots.size()); i++)
	{
		if (!slots[i].isUsed) continue;
		NavMoverData& mover{ slots[i].data };
		const Vector3 target{ Avoid(mover, i, FollowPath(mover), _obstacles) };

		// 1回の更新で変えられる速さまでに抑えて急に曲がらないようにする
		Vector3 current{ mover.velocity };
		if (mover.state.leg == NavMoverLeg::Walk) current.y = 0.0f;
		const Vector3 change{ target - current };
		const float limit{ mover.desc.acceleration * _deltaTime };
		const float length{ change.Length() };
		mover.state.velocity = length > limit ? current + change * (limit / length) : target;
	}
}

bool NavMoverSystem::GetState(NavMoverHandle _handle, NavMoverState& _outState)
{
	const NavMoverData* mover{ Lookup(_handle) };
	if (!mover) return false;
	_outState = mover->state;
	return true;
}

bool NavMoverSystem::GetPath(NavMoverHandle _handle, NavPath& _outPath)
{
	const NavMoverData* mover{ Lookup(_handle) };
	if (!mover) return false;
	_outPath = mover->path;
	return true;
}

NavMoverData* NavMoverSystem::Lookup(NavMoverHandle _handle)
{
	if (!_handle.IsValid())
	{
		DEBUG_LOG_ERROR("無効なハンドルです\n");
		return nullptr;
	}

	const int packed{ _handle.GetRaw(PassKey{}) };
	const int index{ UnpackIndex(packed) };
	if (index < 0 || index >= static_cast<int>(slots.size()))
	{
		DEBUG_LOG_ERROR("ハンドルに範囲外のサイズが渡されました\n");
		return nullptr;
	}

	NavMoverSlot& slot{ slots[index] };
	if (!slot.isUsed || UnpackGen(packed) != static_cast<int>(slot.generation))
	{
		DEBUG_LOG_WARNING("世代が異なります\n");
		return nullptr;
	}
	return &slot.data;
}

void NavMoverSystem::ChangeGoal(NavMoverData& _mover, const Vector3& _goal, NavMoveMode _mode)
{
	const bool isChanged{ !_mover.hasGoal || _mover.isRoute || _mover.mode != _mode };
	const bool isFar{ Vector3::Distance(_goal, _mover.plannedGoal) > _mover.desc.replanDistance };
	_mover.goal = _goal;
	_mover.mode = _mode;
	_mover.hasGoal = true;
	_mover.isRoute = false;

	// 上がり下がりの途中は着いた所で探し直すので待つ 離陸の点へ歩いている間は目的地が動いても行き先は変わらない
	const bool isWalkingToLink{ _mover.state.leg == NavMoverLeg::Walk && _mode == NavMoveMode::Fly && _mover.state.status == NavMoverStatus::Moving };
	if (isChanged || (isFar && !isWalkingToLink))
	{
		_mover.state.status = NavMoverStatus::Moving;
		if (!IsVerticalLeg(_mover.state.leg)) _mover.isPlanNeeded = true;
	}
}

void NavMoverSystem::PausePatrol(NavMoverData& _mover)
{
	_mover.isPatrolling = false;
	_mover.state.waypoint = -1;
}

void NavMoverSystem::HeadToWaypoint(NavMoverData& _mover, int _index)
{
	const NavWaypoint& waypoint{ _mover.waypoints[_index] };
	_mover.nextWaypoint = _index;
	_mover.state.waypoint = _index;
	_mover.waitTimer = 0.0f;
	_mover.hasGoal = false; // 点どうしが近いと目的地が動いていない扱いになるので 必ず探し直させる
	ChangeGoal(_mover, waypoint.position, waypoint.mode);
}

void NavMoverSystem::UpdateWaypoint(NavMoverData& _mover, float _deltaTime)
{
	if (!_mover.isPatrolling) return;

	// 経路が目的地まで続いていないなら 近くまで歩かせずに この点をあきらめる 探し直しを待っている間は前の点への経路が残っているので まだ決めない
	const bool isPathReady{ !_mover.path.points.empty() && !_mover.isPlanNeeded && !_mover.isSearching };
	const bool isUnreachable{ _mover.state.status == NavMoverStatus::Blocked || (isPathReady && !_mover.path.isReached) };
	if (isUnreachable)
	{
		_mover.skippedCount++;
	}
	else
	{
		// 通り過ぎる点は少し手前で着いたことにする 前の経路を進みながら次の経路を探すので止まらない
		const float passDistance{ GetStopDistance(_mover) + _mover.velocity.Length() * PASS_AHEAD_TIME };
		const bool isPassing{ isPathReady && IsPassingWaypoint(_mover) && _mover.nextPoint + 1 == static_cast<int>(_mover.path.points.size()) &&
			ToOffset(_mover, _mover.path.points.back()).Length() <= passDistance };
		if (_mover.state.status != NavMoverStatus::Arrived && !isPassing) return; // まだ向かっている途中
		_mover.skippedCount = 0;
		_mover.waitTimer += _deltaTime;
		if (_mover.waitTimer < _mover.waypoints[_mover.nextWaypoint].waitTime) return; // 着いた点で待っている
	}

	// どの点へも行けないなら 毎回探し続けないように止める
	const int count{ static_cast<int>(_mover.waypoints.size()) };
	if (_mover.skippedCount >= count)
	{
		PausePatrol(_mover);
		_mover.path.points.clear();
		_mover.state.status = NavMoverStatus::Blocked;
		return;
	}

	// 3点なら 0 1 2 と進み 次は 3 % 3 で 0 へ戻る
	const int next{ (_mover.nextWaypoint + 1) % count };
	if (next == 0 && !_mover.isPatrolLoop)
	{
		PausePatrol(_mover); // 戻らない巡回は 最後の点で終わる
		return;
	}
	HeadToWaypoint(_mover, next);
}

void NavMoverSystem::UpdateSearch()
{
	// 1回の更新で使える量を割合で持ち 地上と空で同じように減らす
	float budget{ 1.0f };
	const int count{ static_cast<int>(slots.size()) };
	int checkedCount{ 0 };
	while (budget > 0.0f)
	{
		if (searchIndex < 0)
		{
			// 最後に探した体の次から順に 待っている体を1つ選ぶ
			for (; checkedCount < count && searchIndex < 0 && budget > 0.0f; checkedCount++)
			{
				const int index{ (lastSearchIndex + 1) % count };
				lastSearchIndex = index;
				NavMoverData& mover{ slots[index].data };
				if (!slots[index].isUsed || !mover.isPlanNeeded) continue;
				mover.isPlanNeeded = false;
				budget -= SEARCH_BEGIN_COST; // 始めるだけでも点を寄せたり離着陸の点を探したりする手間がかかる
				if (BeginSearch(mover))
				{
					mover.isSearching = true;
					searchIndex = index;
					continue;
				}
				mover.path.points.clear();
				mover.state.status = NavMoverStatus::Blocked;
			}
			if (searchIndex < 0) return;
		}

		NavMoverData& mover{ slots[searchIndex].data };
		bool isFinished{ false };
		if (mover.isFlying)
		{
			const NavAirData* air{ sky->Lookup(mover.desc.airSpace) };
			const int before{ airSearch.GetClosedCount() };
			isFinished = !air || airSearch.Step(*air, static_cast<int>(std::ceil(NAV_AIR_STEP_COUNT * budget)));
			budget -= static_cast<float>(airSearch.GetClosedCount() - before) / NAV_AIR_STEP_COUNT;
		}
		else
		{
			int stepCount{ 0 };
			isFinished = ground->StepPath(static_cast<int>(std::ceil(NAV_GROUND_STEP_COUNT * budget)), stepCount);
			budget -= static_cast<float>(stepCount) / NAV_GROUND_STEP_COUNT;
		}
		if (!isFinished) return; // 使い切ったので続きは次の更新で進める
		FinishSearch(mover);
		searchIndex = -1;
		return; // 経路へ直す手間もあるので 終えるのは1回の更新で1本まで
	}
}

bool NavMoverSystem::BeginSearch(NavMoverData& _mover)
{
	_mover.plannedGoal = _mover.goal;
	if (_mover.isFlying)
	{
		const NavAirData* air{ sky->Lookup(_mover.desc.airSpace) };
		if (!air) return false;
		Vector3 target{ _mover.goal + ToCenter(_mover) };
		if (_mover.mode == NavMoveMode::Walk)
		{
			// 目的地の近くで降りられる点の真上まで飛ぶ
			if (!NavLinkFinder::FindLink(*ground, *sky, _mover.desc.navMesh, _mover.desc.airSpace, _mover.goal, _mover.linkRange, _mover.link)) return false;
			target = _mover.link.air;
		}
		return airSearch.Begin(*air, _mover.position + ToCenter(_mover), target);
	}

	Vector3 target{ _mover.goal };
	if (_mover.mode == NavMoveMode::Fly)
	{
		// 今いる所の近くで離陸できる点まで歩く
		if (!NavLinkFinder::FindLink(*ground, *sky, _mover.desc.navMesh, _mover.desc.airSpace, _mover.position, _mover.linkRange, _mover.link)) return false;
		target = _mover.link.ground;
	}
	return ground->BeginPath(_mover.desc.navMesh, _mover.position, target);
}

void NavMoverSystem::FinishSearch(NavMoverData& _mover)
{
	_mover.isSearching = false;
	bool isFound{ false };
	if (_mover.isFlying)
	{
		const NavAirData* air{ sky->Lookup(_mover.desc.airSpace) };
		if (air) airSearch.Finish(*air, _mover.path);
		isFound = air && !_mover.path.points.empty();
	}
	else
	{
		isFound = ground->FinishPath(_mover.path);
	}
	if (!isFound) _mover.path.points.clear();
	_mover.state.leg = _mover.isFlying ? NavMoverLeg::Fly : NavMoverLeg::Walk;
	_mover.state.status = isFound ? NavMoverStatus::Moving : NavMoverStatus::Blocked;
	_mover.nextPoint = std::min(1, static_cast<int>(_mover.path.points.size()) - 1); // 0番は始点なので次から向かう
}

Vector3 NavMoverSystem::FollowPath(NavMoverData& _mover)
{
	// 動いている最中でないか 道がまだ無いなら その場で止まる
	if (_mover.state.status != NavMoverStatus::Moving || _mover.path.points.empty()) return Vector3::Zero;

	// この距離まで近づいたら点に着いたとみなす
	const int lastPoint{ static_cast<int>(_mover.path.points.size()) - 1 };
	const float cornerDistance{ _mover.desc.radius * CORNER_RADIUS_RATE };
	// 離着陸の点と道筋の途中はぴったり合わせたいので 広い到着の距離は本当の目的地だけに使う
	const float stopDistance{ GetStopDistance(_mover) }; // 目的地の手前で止まってよい距離 離着陸の点と道筋の途中では0になる
	const float arriveDistance{ std::max(stopDistance, cornerDistance) };

	// 済んだ点を飛ばして 今向かう点を決める 速いと1回の更新で2つ以上進むこともあるのでwhileで回す
	Vector3 offset{ ToOffset(_mover, _mover.path.points[_mover.nextPoint]) }; // 体から今向かう点までの差
	while (_mover.nextPoint < lastPoint)
	{
		// 小さい丸に入れなくても 角を通り過ぎていたら次へ進む これが無いと点へ戻ろうとして行ったり来たりする
		const Vector3 toNext{ ToOffset(_mover, _mover.path.points[_mover.nextPoint + 1]) };
		// 内積が負なら 今の点は次の線の向きから見て後ろにある つまりもう通り過ぎている
		const bool isPassed{ offset.Length() <= _mover.desc.radius && Vector3::Dot(offset, toNext - offset) < 0.0f };
		if (offset.Length() > cornerDistance && !isPassed) break; // まだ着いていないので この点へ向かい続ける
		_mover.nextPoint++;
		offset = toNext;
	}

	// 最後の点に着いたなら この段階を終える
	const float distance{ offset.Length() };
	if (_mover.nextPoint == lastPoint && distance <= arriveDistance)
	{
		if (_mover.isPlanNeeded || _mover.isSearching) return Vector3::Zero; // 前の目的地の経路なので着いたことにせず 新しい経路を待つ
		FinishLeg(_mover); // 到着にするか 離着陸の段階へ進めるかをここで決める
		return Vector3::Zero;
	}

	// 押されたり吹き飛ばされたりして経路から離れたら 今の場所から探し直す
	if (!_mover.isRoute && _mover.nextPoint > 0 && !IsVerticalLeg(_mover.state.leg) && !_mover.isPlanNeeded)
	{
		// 1つ前の点と今向かう点を結んだ線から どれだけ離れたかで調べる
		const Vector3 before{ ToOffset(_mover, _mover.path.points[_mover.nextPoint - 1]) };
		if (GetSegmentDistance(before, offset) > _mover.desc.radius * STRAY_RADIUS_RATE) _mover.isPlanNeeded = true;
	}

	// 最後の点では止まれる速さまで落とす v * v = 2 * a * d を v について解いた形
	float speed{ _mover.state.leg == NavMoverLeg::Walk ? _mover.desc.walkSpeed : _mover.desc.flySpeed };
	// 止まる所までの距離で決める 目的地までの距離で決めると 止まりきれずに相手へ重なる 巡回の点を通り過ぎる時と 通り過ぎながら次の経路を待っている間は落とさない
	const bool isPassing{ IsPassingWaypoint(_mover) || (_mover.isPatrolling && (_mover.isPlanNeeded || _mover.isSearching)) };
	if (_mover.nextPoint == lastPoint && !_mover.isRouteLoop && !isPassing) speed = std::min(speed, std::sqrt(2.0f * _mover.desc.acceleration * (distance - stopDistance)));
	return offset * (speed / distance); // 差を距離で割ると長さ1の向きになるので それに速さを掛ける
}

void NavMoverSystem::FinishLeg(NavMoverData& _mover)
{
	if (_mover.isRoute)
	{
		if (_mover.isRouteLoop) _mover.nextPoint = 0;
		else _mover.state.status = NavMoverStatus::Arrived;
		return;
	}

	const Vector3 center{ _mover.position + ToCenter(_mover) };
	switch (_mover.state.leg)
	{
	case NavMoverLeg::Walk:
	case NavMoverLeg::Fly:
		if ((_mover.mode == NavMoveMode::Fly) == _mover.isFlying || !_mover.path.isReached)
		{
			// 本当の目的地か 行ける所で一番近い点
			_mover.state.status = _mover.path.isReached ? NavMoverStatus::Arrived : NavMoverStatus::Blocked;
			return;
		}
		// 離着陸の点に着いたので真上か真下へ動く
		_mover.path.points = { center, _mover.isFlying ? _mover.link.ground + ToCenter(_mover) : _mover.link.air };
		_mover.nextPoint = 1;
		_mover.state.leg = _mover.isFlying ? NavMoverLeg::Land : NavMoverLeg::TakeOff;
		return;
	case NavMoverLeg::TakeOff:
	case NavMoverLeg::Land:
		// 上がり終えたか降り終えたので 残りの道を探す
		_mover.isFlying = _mover.state.leg == NavMoverLeg::TakeOff;
		_mover.state.leg = _mover.isFlying ? NavMoverLeg::Fly : NavMoverLeg::Walk;
		_mover.path.points.clear();
		_mover.isPlanNeeded = true;
		return;
	}
}

Vector3 NavMoverSystem::Avoid(const NavMoverData& _mover, int _index, const Vector3& _desired, const std::vector<NavObstacle>& _obstacles)
{
	if (IsVerticalLeg(_mover.state.leg)) return _desired; // 真上と真下の移動は点に合わせるのが先
	neighbors.clear();
	for (int i{ 0 }; i < static_cast<int>(slots.size()); i++)
	{
		if (i == _index || !slots[i].isUsed) continue;
		const NavMoverData& other{ slots[i].data };
		AddNeighbor(_mover, NavObstacle{ other.position, other.velocity, GetBodyRadius(other), other.desc.height }, !IsVerticalLeg(other.state.leg));
	}
	for (const NavObstacle& obstacle : _obstacles)
	{
		AddNeighbor(_mover, obstacle, false);
	}

	// 混み合った所では近い相手だけを見る 遠い相手は近づいた時に入ってくる
	if (neighbors.size() > MAX_NAV_NEIGHBOR_COUNT)
	{
		std::nth_element(neighbors.begin(), neighbors.begin() + MAX_NAV_NEIGHBOR_COUNT, neighbors.end(), [](const NavNeighbor& _a, const NavNeighbor& _b) { return _a.offset.LengthSquared() < _b.offset.LengthSquared(); });
		neighbors.resize(MAX_NAV_NEIGHBOR_COUNT);
	}

	NavAvoidanceDesc desc{};
	desc.desired = _desired;
	desc.current = _mover.velocity;
	desc.isFlying = _mover.state.leg == NavMoverLeg::Fly;
	if (!desc.isFlying) desc.current.y = 0.0f;
	desc.speed = desc.isFlying ? _mover.desc.flySpeed : _mover.desc.walkSpeed;
	desc.horizon = AVOID_HORIZON;
	NavAvoidance::RankVelocities(desc, neighbors, candidates);
	if (candidates.size() == 1) return _desired;

	// よい順に 壁や縁の外へ出ない速度を選ぶ
	for (const NavVelocityCandidate& candidate : candidates)
	{
		const Vector3 move{ candidate.velocity * WALL_CHECK_TIME };
		if (desc.isFlying)
		{
			const Vector3 center{ _mover.position + ToCenter(_mover) };
			if (sky->IsLineClear(_mover.desc.airSpace, center, center + move)) return candidate.velocity;
			continue;
		}
		Vector3 point{};
		if (ground->IsStraightWalkable(_mover.desc.navMesh, _mover.position, _mover.position + move, point)) return candidate.velocity;
	}
	return _desired; // 面の外に出ている時は経路へ戻ることを優先する
}

float NavMoverSystem::GetBodyRadius(const NavMoverData& _mover)
{
	// 飛んでいる時は翼を広げているので 経路を探す時と同じ半径で避ける
	if (_mover.state.leg != NavMoverLeg::Fly) return _mover.desc.radius;
	const NavAirData* air{ sky->Lookup(_mover.desc.airSpace) };
	return air ? std::max(air->desc.radius, _mover.desc.radius) : _mover.desc.radius;
}

void NavMoverSystem::AddNeighbor(const NavMoverData& _mover, const NavObstacle& _other, bool _isReciprocal)
{
	const bool isFlying{ _mover.state.leg == NavMoverLeg::Fly };
	NavNeighbor neighbor{};
	neighbor.offset = _other.position - _mover.position;
	neighbor.velocity = _other.velocity;
	neighbor.radius = GetBodyRadius(_mover) + _other.radius;
	neighbor.isReciprocal = _isReciprocal;
	if (isFlying)
	{
		neighbor.offset += Vector3::Up * ((_other.height - _mover.desc.height) * 0.5f); // 体の中心どうしで比べる
	}
	else
	{
		// 上下に重なっていない相手(橋の上と下など)は避けない
		if (neighbor.offset.y > _mover.desc.height || neighbor.offset.y < -_other.height) return;
		neighbor.offset.y = 0.0f;
		neighbor.velocity.y = 0.0f;
	}
	// 見る時間の中で絶対に触れない遠い相手を先に捨てる
	const float speed{ (isFlying ? _mover.desc.flySpeed : _mover.desc.walkSpeed) + neighbor.velocity.Length() };
	const float reach{ neighbor.radius + speed * AVOID_HORIZON };
	if (neighbor.offset.LengthSquared() > reach * reach) return;
	// 止まる所より先でぶつかる相手は避けなくてよい 追っているPlayerのすぐ前まで近づけるようにする
	// 敵どうしは着いた後もすぐ次へ動き出すので 最後まで避け合う
	neighbor.horizon = AVOID_HORIZON;
	if (!_isReciprocal && _mover.state.status == NavMoverStatus::Moving && !_mover.path.points.empty())
	{
		const float remaining{ ToOffset(_mover, _mover.path.points.back()).Length() - GetStopDistance(_mover) };
		neighbor.horizon = std::clamp(remaining / (isFlying ? _mover.desc.flySpeed : _mover.desc.walkSpeed), 0.0f, AVOID_HORIZON);
	}
	neighbors.push_back(neighbor);
}
