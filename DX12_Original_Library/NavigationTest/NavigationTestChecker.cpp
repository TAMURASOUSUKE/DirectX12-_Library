#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include "NavigationTestAgent.h"
#include "NavigationTestChecker.h"
#include "NavigationTestWorld.h"
#include "../Src/Facade/TSLib.h"

namespace
{
	// Playerを置く場面
	struct TestPhase
	{
		const char* name{ "" }; // 画面に出す名前
		Vector3 playerPosition{ Vector3::Zero }; // Playerを置く足元の位置
		float duration{ 0.0f }; // 続ける秒数
	};

	const Vector3 FAR_POSITION{ 70.0f, 0.0f, 10.0f }; // どの敵からも見えない所
	// 期待する場所と時間は場面の箱の配置と敵の速さから決めた数
	const TestPhase PHASES[]
	{
		{ "全部の敵が巡回する", FAR_POSITION, 80.0f },
		{ "地上の敵の近くへ行く", { -12.0f, 0.0f, -52.0f }, 35.0f },
		{ "地上の敵から離れる", FAR_POSITION, 30.0f },
		{ "空中の敵の近くで止まって飛ぶ", { 45.0f, 30.0f, -34.0f }, 25.0f },
		{ "空中の敵から離れる", FAR_POSITION, 25.0f },
		{ "浮島の真ん中へ降りる", { -45.0f, 30.0f, 40.0f }, 45.0f },
		{ "浮島の崖の端へ動く", { -35.3f, 30.0f, 40.0f }, 15.0f },
		{ "浮島から離れる", FAR_POSITION, 40.0f },
		{ "浮島の崖の端へ直接行く", { -35.3f, 30.0f, 40.0f }, 45.0f },
		{ "壁の中へ入る", { -50.0f, 1.0f, -50.0f }, 30.0f },
		{ "壁の中から出て離れる", FAR_POSITION, 40.0f },
		{ "すれ違う敵の道の上に立つ", { 4.0f, 0.0f, 0.0f }, 20.0f },
		{ "最後に離れる", FAR_POSITION, 20.0f },
	};
	constexpr int PHASE_COUNT{ static_cast<int>(std::size(PHASES)) };

	constexpr float BODY_DISTANCE{ AGENT_RADIUS + PLAYER_RADIUS }; // 敵とPlayerの体が触れる距離
	constexpr float CATCH_TOLERANCE{ 0.7f }; // 止まる距離より離れていてよい長さ
	constexpr float WAYPOINT_TOLERANCE{ 0.4f }; // 着いたとみなす距離より離れていてよい長さ
	constexpr float NEAR_WAYPOINT{ 1.0f }; // Waypointの近くに居るとみなす距離
	constexpr float PATH_SAMPLE_LENGTH{ 0.5f }; // 経路を調べる間隔
	constexpr float PATH_TOLERANCE{ 0.05f }; // 経路が半径より近づいてよい長さ
	constexpr float BODY_CLEARANCE{ AGENT_RADIUS + 0.2f }; // 飛んでいる体の中心が箱から離れていてほしい距離
	constexpr float OVERLAP_TOLERANCE{ 0.1f }; // 敵どうしが重なってよい長さ
	constexpr float BLOCKED_LIMIT{ 1.5f }; // 箱に止められてよい秒数の合計
	constexpr float WAIT_EXPECTED{ 1.5f }; // 近いWaypointで待つはずの秒数
	constexpr float WAIT_TOLERANCE{ 1.0f }; // 待つ秒数が長くてよい長さ
	constexpr float GROUND_TOLERANCE{ AGENT_RADIUS * 0.5f }; // 着地の段階が終わる時に足元が床から離れていてよい長さ ライブラリは点から半径の半分までで着いたとみなす
	constexpr float ISLAND_TOP{ 30.0f }; // 浮島の上の高さ

	// 縦に立ったカプセルどうしの中心の線の距離
	float GetCapsuleDistance(const Vector3& _a, float _radiusA, float _heightA, const Vector3& _b, float _radiusB, float _heightB)
	{
		const float gapUp{ (_a.y + _radiusA) - (_b.y + _heightB - _radiusB) };
		const float gapDown{ (_b.y + _radiusB) - (_a.y + _heightA - _radiusA) };
		const float gap{ std::max({ gapUp, gapDown, 0.0f }) };
		return Vector3{ _a.x - _b.x, gap, _a.z - _b.z }.Length();
	}

	// Waypointの番号が 0 1 2 0 1 2 のように順に進んだか
	bool IsInOrder(const std::vector<WaypointVisit>& _visits, int _count)
	{
		for (std::size_t i{ 1 }; i < _visits.size(); i++)
		{
			if (_visits[i].index != (_visits[i - 1].index + 1) % _count) return false;
		}
		return true;
	}

	// Waypointへ着いた時の距離の一番大きい値
	float GetMaxError(const std::vector<WaypointVisit>& _visits)
	{
		float error{ 0.0f };
		for (const WaypointVisit& visit : _visits)
		{
			error = std::max(error, visit.error);
		}
		return error;
	}

	int ToIndex(TestAgentID _id) { return static_cast<int>(_id); }
}

bool NavigationTestChecker::Start(NavigationTestWorld& _world)
{
	if (!_world.Reset()) return false;
	records.assign(_world.GetAgents().size(), AgentRecord{});
	for (std::size_t i{ 0 }; i < records.size(); i++)
	{
		records[i].startPosition = _world.GetAgents()[i]->GetPosition();
		records[i].leg = _world.GetAgents()[i]->GetState().leg;
	}
	results.clear();
	maxMoverTime = 0.0f;
	totalMoverTime = 0.0;
	updateCount = 0;
	phase = 0;
	BeginPhase(_world);
	return true;
}

void NavigationTestChecker::FixedUpdate(NavigationTestWorld& _world, float _deltaTime)
{
	if (!IsRunning()) return;
	for (int i{ 0 }; i < static_cast<int>(records.size()); i++)
	{
		Record(_world, i, _deltaTime);
	}
	maxMoverTime = std::max(maxMoverTime, _world.GetMoverTime());
	totalMoverTime += _world.GetMoverTime();
	updateCount++;

	phaseTime += _deltaTime;
	if (phaseTime < PHASES[phase].duration) return;
	CheckPhase(_world);
	phase++;
	if (phase < PHASE_COUNT)
	{
		BeginPhase(_world);
		return;
	}
	CheckRecords(_world);
	phase = -1;
}

std::string NavigationTestChecker::GetPhaseName() const
{
	if (!IsRunning()) return "止まっている";
	return std::format("{} / {} {} 残り{:.0f}秒", phase + 1, PHASE_COUNT, PHASES[phase].name, PHASES[phase].duration - phaseTime);
}

int NavigationTestChecker::GetFailedCount() const
{
	return static_cast<int>(std::count_if(results.begin(), results.end(), [](const TestResult& _result) { return !_result.isPassed; }));
}

std::string NavigationTestChecker::GetReport() const
{
	std::string report{};
	for (const TestResult& result : results)
	{
		report += std::format("{} {} : {}\n", result.isPassed ? "[PASS]" : "[FAIL]", result.name, result.detail);
	}
	report += std::format("確かめた数 {} 期待と違う数 {}\n", results.size(), GetFailedCount());
	report += std::format("UpdateMovers 敵{}体 平均 {:.3f}ms 最大 {:.3f}ms\n", records.size(), totalMoverTime / std::max(updateCount, 1), maxMoverTime);
	return report;
}

void NavigationTestChecker::Record(const NavigationTestWorld& _world, int _index, float _deltaTime)
{
	const NavigationTestAgent& agent{ *_world.GetAgents()[_index] };
	const NavMoverState& state{ agent.GetState() };
	const Vector3 center{ agent.GetPosition() + Vector3::Up * (AGENT_HEIGHT * 0.5f) };
	AgentRecord& record{ records[_index] };

	// 向かっていたWaypointの番号が変わったら 前の番号の記録を締める
	if (state.waypoint != record.current.index)
	{
		const bool isPatrolling{ agent.GetBehavior() == TestBehavior::Patrol && record.behavior == TestBehavior::Patrol };
		if (record.current.index >= 0 && isPatrolling)
		{
			record.current.error = Vector3::Distance(agent.GetPosition(), agent.GetWaypoints()[record.current.index].position);
			record.visits.push_back(record.current);
			if (record.patrolCount > 0) record.resumedVisitCount++;
		}
		record.current = WaypointVisit{};
		record.current.index = state.waypoint;
	}
	record.current.duration += _deltaTime;
	record.current.travel += agent.GetVelocity().Length() * _deltaTime;
	if (state.waypoint >= 0 && Vector3::Distance(agent.GetPosition(), agent.GetWaypoints()[state.waypoint].position) < NEAR_WAYPOINT) record.current.stayTime += _deltaTime;

	// 行動の切り替わり 距離は敵に聞かずにここで測り直す
	const float distance{ Vector3::Distance(agent.GetPosition(), _world.GetPlayerPosition()) };
	const float seeDistance{ agent.GetFindDistance() * (record.behavior == TestBehavior::Chase ? AGENT_LOST_RATE : 1.0f) };
	const TestBehavior expected{ distance < seeDistance ? TestBehavior::Chase : TestBehavior::Patrol };
	if (agent.GetBehavior() != expected) record.isLateSwitch = true;
	if (record.behavior == TestBehavior::Patrol && agent.GetBehavior() == TestBehavior::Chase)
	{
		record.chaseCount++;
		record.resumedVisitCount = 0; // 最後に追った後の分だけを数える
		if (record.pausedWaypoint < 0) record.pausedWaypoint = record.visits.empty() ? 0 : (record.visits.back().index + 1) % static_cast<int>(agent.GetWaypoints().size());
	}
	if (record.behavior == TestBehavior::Chase && agent.GetBehavior() == TestBehavior::Patrol) record.patrolCount++;
	if (record.patrolCount > 0 && record.resumedWaypoint < 0 && state.waypoint >= 0) record.resumedWaypoint = state.waypoint;
	record.behavior = agent.GetBehavior();

	// 離陸と着地
	if (record.leg == NavMoverLeg::Walk && state.leg == NavMoverLeg::TakeOff) record.takeOffCount++;
	if (record.leg == NavMoverLeg::Land && state.leg == NavMoverLeg::Walk) record.landings.push_back(agent.GetPosition());
	record.leg = state.leg;

	// 箱との距離は NavMeshに聞かずに箱の式で測る
	if (state.leg == NavMoverLeg::Fly)
	{
		record.airClearance = std::min(record.airClearance, _world.GetScene().GetDistance(center));
		const NavPath& path{ agent.GetPath() };
		if (updateCount % 10 == 0)
		{
			for (std::size_t i{ 1 }; i < path.points.size(); i++)
			{
				const int count{ static_cast<int>(Vector3::Distance(path.points[i - 1], path.points[i]) / PATH_SAMPLE_LENGTH) + 1 };
				for (int j{ i == 1 ? count : 0 }; j <= count; j++)
				{
					const Vector3 point{ Vector3::Lerp(path.points[i - 1], path.points[i], static_cast<float>(j) / static_cast<float>(count)) };
					record.pathClearance = std::min(record.pathClearance, _world.GetScene().GetDistance(point));
				}
			}
		}
	}
	if (agent.IsBlocked()) record.blockedTime += _deltaTime;

	// 他の敵とPlayerとの重なり
	for (int i{ 0 }; i < static_cast<int>(records.size()); i++)
	{
		if (i == _index) continue;
		const float gap{ GetCapsuleDistance(agent.GetPosition(), AGENT_RADIUS, AGENT_HEIGHT, _world.GetAgents()[i]->GetPosition(), AGENT_RADIUS, AGENT_HEIGHT) };
		float& overlap{ state.leg == NavMoverLeg::Walk ? record.groundOverlap : record.airOverlap };
		overlap = std::max(overlap, AGENT_RADIUS * 2.0f - gap);
	}
	// Playerは場面の初めに急に現れるので 止まってからの重なりだけを見る
	if (phaseTime > 1.0f) record.playerOverlap = std::max(record.playerOverlap, BODY_DISTANCE - GetCapsuleDistance(agent.GetPosition(), AGENT_RADIUS, AGENT_HEIGHT, _world.GetPlayerPosition(), PLAYER_RADIUS, PLAYER_HEIGHT));
}

void NavigationTestChecker::CheckPhase(const NavigationTestWorld& _world)
{
	const NavigationTestAgent& wallAgent{ *_world.GetAgents()[ToIndex(TestAgentID::Ground)] };
	switch (phase)
	{
	case 0:
		for (const TestAgentID id : { TestAgentID::Ground, TestAgentID::Air, TestAgentID::Mixed })
		{
			const AgentRecord& record{ records[ToIndex(id)] };
			const int count{ static_cast<int>(_world.GetAgents()[ToIndex(id)]->GetWaypoints().size()) };
			const bool isEnough{ static_cast<int>(record.visits.size()) > count }; // 1周より多く回ったか
			const float error{ GetMaxError(record.visits) };
			AddResult(_world.GetAgents()[ToIndex(id)]->GetName() + " Waypointを順に回る", isEnough && IsInOrder(record.visits, count) && error < AGENT_CHASE_DISTANCE + WAYPOINT_TOLERANCE, std::format("{}個通った 一番離れた時 {:.2f}m", record.visits.size(), error));
		}
		return;
	case 1:
		CheckCaught(_world, ToIndex(TestAgentID::Ground), "地上で追い付く", NavMoverLeg::Walk);
		return;
	case 3:
		CheckCaught(_world, ToIndex(TestAgentID::Air), "空中で追い付く", NavMoverLeg::Fly);
		return;
	case 5:
		CheckCaught(_world, ToIndex(TestAgentID::Mixed), "浮島へ飛んで着地して追い付く", NavMoverLeg::Walk);
		return;
	case 6:
		CheckCaught(_world, ToIndex(TestAgentID::Mixed), "浮島の崖の端へ歩いて追い付く", NavMoverLeg::Walk);
		return;
	case 8:
		CheckCaught(_world, ToIndex(TestAgentID::Mixed), "浮島の崖の端へ飛んで追い付く", NavMoverLeg::Walk);
		return;
	case 9:
		AddResult("Playerが壁の中に居ても体が箱へ入らない", _world.GetScene().GetDistance(wallAgent.GetPosition() + Vector3::Up * (AGENT_HEIGHT * 0.5f)) > AGENT_RADIUS - PATH_TOLERANCE, std::format("箱まで {:.2f}m", _world.GetScene().GetDistance(wallAgent.GetPosition() + Vector3::Up * (AGENT_HEIGHT * 0.5f))));
		return;
	default:
		return;
	}
}

void NavigationTestChecker::CheckRecords(const NavigationTestWorld& _world)
{
	const std::vector<std::unique_ptr<NavigationTestAgent>>& agents{ _world.GetAgents() };

	// 離陸と着地
	const AgentRecord& mixed{ records[ToIndex(TestAgentID::Mixed)] };
	int islandCount{ 0 };
	int groundCount{ 0 };
	float floorError{ 0.0f };
	for (const Vector3& landing : mixed.landings)
	{
		const bool isIsland{ landing.y > ISLAND_TOP * 0.5f };
		(isIsland ? islandCount : groundCount)++;
		floorError = std::max(floorError, std::abs(landing.y - (isIsland ? ISLAND_TOP : 0.0f)));
	}
	AddResult("離陸して浮島と地上の両方へ着地する", mixed.takeOffCount > 0 && islandCount > 0 && groundCount > 0 && floorError < GROUND_TOLERANCE, std::format("離陸{}回 浮島{}回 地上{}回 床とのずれ {:.2f}m", mixed.takeOffCount, islandCount, groundCount, floorError));

	// 行動の切り替わり
	for (const TestAgentID id : { TestAgentID::Ground, TestAgentID::Air, TestAgentID::Mixed })
	{
		const AgentRecord& record{ records[ToIndex(id)] };
		const std::string& name{ agents[ToIndex(id)]->GetName() };
		AddResult(name + " 追うと巡回が距離どおりに切り替わる", record.chaseCount > 0 && record.patrolCount > 0 && !record.isLateSwitch, std::format("追う{}回 戻る{}回", record.chaseCount, record.patrolCount));
		AddResult(name + " 追う前に向かっていたWaypointへ戻る", record.resumedWaypoint >= 0 && record.resumedWaypoint == record.pausedWaypoint, std::format("追う前 {}番 戻った時 {}番", record.pausedWaypoint, record.resumedWaypoint));
		AddResult(name + " 追った後も次のWaypointへ進み続ける", record.resumedVisitCount > 1, std::format("戻ってから{}個通った", record.resumedVisitCount));
	}

	// エッジケース
	const AgentRecord& unreachable{ records[ToIndex(TestAgentID::Unreachable)] };
	float skipTravel{ 0.0f };
	float skipTime{ 0.0f };
	int skipCount{ 0 };
	for (const WaypointVisit& visit : unreachable.visits)
	{
		if (visit.index != 1) continue;
		skipCount++;
		skipTravel = std::max(skipTravel, visit.travel);
		skipTime = std::max(skipTime, visit.duration);
	}
	AddResult("道が無いWaypointへは近づかずに次へ進む", skipCount > 1 && IsInOrder(unreachable.visits, 3) && skipTravel < 1.0f, std::format("{}回 {:.2f}秒 動いた長さ {:.2f}m", skipCount, skipTime, skipTravel));

	const AgentRecord& wait{ records[ToIndex(TestAgentID::Wait)] };
	float minStay{ WORLD_HALF_SIZE };
	float maxStay{ 0.0f };
	for (const WaypointVisit& visit : wait.visits)
	{
		minStay = std::min(minStay, visit.stayTime);
		maxStay = std::max(maxStay, visit.stayTime);
	}
	AddResult("近いWaypointどうしでも順に着いて待つ", wait.visits.size() > 6 && IsInOrder(wait.visits, 3) && GetMaxError(wait.visits) < AGENT_PATROL_ARRIVE_DISTANCE + WAYPOINT_TOLERANCE && minStay >= WAIT_EXPECTED - 0.05f && maxStay < WAIT_EXPECTED + WAIT_TOLERANCE, std::format("{}個 待った秒数 {:.2f}から{:.2f}", wait.visits.size(), minStay, maxStay));

	const NavigationTestAgent& allUnreachable{ *agents[ToIndex(TestAgentID::AllUnreachable)] };
	const float moved{ Vector3::Distance(allUnreachable.GetPosition(), records[ToIndex(TestAgentID::AllUnreachable)].startPosition) };
	AddResult("全部に道が無いなら止まってBlockedになる", allUnreachable.GetState().status == NavMoverStatus::Blocked && allUnreachable.GetState().waypoint < 0 && moved < 1.0f, std::format("動いた長さ {:.2f}m", moved));

	const NavigationTestAgent& once{ *agents[ToIndex(TestAgentID::Once)] };
	const float lastError{ Vector3::Distance(once.GetPosition(), once.GetWaypoints().back().position) };
	AddResult("戻らない巡回は最後のWaypointで止まる", once.GetState().status == NavMoverStatus::Arrived && once.GetState().waypoint < 0 && once.GetVelocity().Length() < 0.1f && lastError < AGENT_PATROL_ARRIVE_DISTANCE + WAYPOINT_TOLERANCE, std::format("最後まで {:.2f}m", lastError));

	// すれ違いと 全部の敵に共通する事
	std::size_t minVisit{ records.back().visits.size() };
	for (std::size_t i{ static_cast<std::size_t>(ToIndex(TestAgentID::CrossStart)) }; i < records.size(); i++)
	{
		minVisit = std::min(minVisit, records[i].visits.size());
	}
	float groundOverlap{ 0.0f };
	float airOverlap{ 0.0f };
	float playerOverlap{ 0.0f };
	float blockedTime{ 0.0f };
	float airClearance{ WORLD_HALF_SIZE };
	float pathClearance{ WORLD_HALF_SIZE };
	for (const AgentRecord& record : records)
	{
		groundOverlap = std::max(groundOverlap, record.groundOverlap);
		airOverlap = std::max(airOverlap, record.airOverlap);
		playerOverlap = std::max(playerOverlap, record.playerOverlap);
		blockedTime = std::max(blockedTime, record.blockedTime);
		airClearance = std::min(airClearance, record.airClearance);
		pathClearance = std::min(pathClearance, record.pathClearance);
	}
	AddResult("すれ違う敵が全員進み続ける", minVisit > 10, std::format("一番少ない敵で {}回渡った", minVisit));
	AddResult("地上の敵どうしが重ならない", groundOverlap < OVERLAP_TOLERANCE, std::format("一番深い重なり {:.2f}m", groundOverlap));
	AddResult("空中の敵どうしが重ならない", airOverlap < OVERLAP_TOLERANCE, std::format("一番深い重なり {:.2f}m", airOverlap));
	AddResult("Playerに重ならない", playerOverlap < OVERLAP_TOLERANCE, std::format("一番深い重なり {:.2f}m", playerOverlap));
	AddResult("箱に引っかかり続けない", blockedTime < BLOCKED_LIMIT, std::format("一番長い敵で合計 {:.2f}秒", blockedTime));
	AddResult("空の経路が箱から翼の半径だけ離れている", pathClearance > AGENT_AIR_RADIUS - PATH_TOLERANCE, std::format("一番近い所 {:.2f}m", pathClearance));
	AddResult("飛んでいる体が箱に近づきすぎない", airClearance > BODY_CLEARANCE, std::format("一番近い所 {:.2f}m", airClearance));
}

void NavigationTestChecker::BeginPhase(NavigationTestWorld& _world)
{
	phaseTime = 0.0f;
	_world.SetPlayerPosition(PHASES[phase].playerPosition);
}

void NavigationTestChecker::CheckCaught(const NavigationTestWorld& _world, int _index, const std::string& _name, NavMoverLeg _leg)
{
	const NavigationTestAgent& agent{ *_world.GetAgents()[_index] };
	const float distance{ Vector3::Distance(agent.GetPosition(), _world.GetPlayerPosition()) };
	const bool isNear{ distance > BODY_DISTANCE - OVERLAP_TOLERANCE && distance < AGENT_CHASE_DISTANCE + CATCH_TOLERANCE };
	AddResult(_name, agent.GetBehavior() == TestBehavior::Chase && agent.GetState().leg == _leg && isNear, std::format("Playerまで {:.2f}m", distance));
}

void NavigationTestChecker::AddResult(const std::string& _name, bool _isPassed, const std::string& _detail)
{
	results.push_back({ _name, _detail, _isPassed });
	if (!_isPassed) DEBUG_LOG_ERROR("[FAIL] {} : {}\n", _name, _detail);
}
