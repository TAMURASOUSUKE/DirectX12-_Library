#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include "NavAvoidance.h"

namespace
{
	constexpr std::array<float, 2> SPEED_RATES{ 1.0f, 0.5f }; // 候補の速さ(上限に対する割合)
	constexpr std::array<float, 3> AIR_PITCHES{ 0.0f, 0.7f, -0.7f }; // 飛ぶ時の候補の上下の角度(ラジアン)
	constexpr float DESIRED_WEIGHT{ 1.0f }; // 進みたい速度から離れることを嫌う強さ
	constexpr float CURRENT_WEIGHT{ 0.4f }; // 今の速度から急に変わることを嫌う強さ
	constexpr float COLLISION_WEIGHT{ 1.5f }; // ぶつかるまでの短さを嫌う強さ
	constexpr float MIN_COLLISION_TIME{ 0.1f }; // ぶつかるまでの時間の下限(0で割らないようにする)
	constexpr float SIDE_WEIGHT{ 0.05f }; // 左へ避けることを少しだけ嫌う強さ(正面どうしが同じ側へ避け合って止まるのを防ぐ)
	constexpr int DIRECTION_COUNT{ 16 }; // 水平の向きの数
}

namespace
{
	// 今の相対速度のまま進んだ時に 何秒後に触れるかを返す(触れないならFLT_MAX)
	float GetCollisionTime(const Vector3& _offset, const Vector3& _relativeVelocity, float _radius)
	{
		// 相手から見た自分の動きだけを考えると 相手は止まっていて自分だけが動く形になる
		// 自分の点と相手の中心の距離が 2体の半径の合計と同じになる時が 触れる瞬間
		// |offset - v * t| = radius を2乗してtについて解くと a * t * t - 2 * b * t + c = 0 になる
		const float c{ _offset.LengthSquared() - _radius * _radius }; // 正なら離れている 0以下ならもう重なっている
		const float b{ Vector3::Dot(_offset, _relativeVelocity) }; // 正なら相手の方へ近づいている
		if (c <= 0.0f) return b < 0.0f ? FLT_MAX : 0.0f; // 既に重なっているなら 離れていく速度だけを許す
		const float a{ _relativeVelocity.LengthSquared() };
		if (b <= 0.0f || a <= 0.0f) return FLT_MAX; // 近づいていない
		const float discriminant{ b * b - a * c }; // 解の公式の根号の中
		if (discriminant < 0.0f) return FLT_MAX; // 解が無いので 触れずに横を通り過ぎる
		return (b - std::sqrt(discriminant)) / a; // 解は触れる時と離れる時の2つ 先に来る小さい方を返す
	}

	// 速度のまま進んだ時に 見る時間の中で一番早く触れる時を返す(触れないなら見る時間そのもの)
	float GetNearestTime(const NavAvoidanceDesc& _desc, const std::vector<NavNeighbor>& _neighbors, const Vector3& _velocity)
	{
		float nearestTime{ _desc.horizon }; // 誰にも触れないなら 見る時間がそのまま残る
		for (const NavNeighbor& neighbor : _neighbors)
		{
			// 相手も同じように避けるなら 自分は半分だけ速度を変えればよい 変えた分を2倍にして調べると半分ずつになる RVOの考え方
			// 相手が避けてくれないなら 自分だけで全部避ける
			const Vector3 relative{ neighbor.isReciprocal ? _velocity * 2.0f - _desc.current - neighbor.velocity : _velocity - neighbor.velocity };
			const float collisionTime{ GetCollisionTime(neighbor.offset, relative, neighbor.radius) };
			if (collisionTime < neighbor.horizon) nearestTime = std::min(nearestTime, collisionTime); // この相手を見る時間より後のぶつかりは起きないので数えない
		}
		return nearestTime;
	}

	// 速度に点数を付ける
	float Evaluate(const NavAvoidanceDesc& _desc, const std::vector<NavNeighbor>& _neighbors, const Vector3& _velocity)
	{
		// 点数は小さいほどよい 嫌なことを足していく
		const float nearestTime{ GetNearestTime(_desc, _neighbors, _velocity) };
		// 行きたい向きと速さから離れるほど足す 速さで割るのは歩く敵と飛ぶ敵を同じ重みで比べるため
		float score{ Vector3::Distance(_velocity, _desc.desired) / _desc.speed * DESIRED_WEIGHT };
		// 今の速度から急に変わるほど足す これが無いと毎フレーム違う向きを選んで震える
		score += Vector3::Distance(_velocity, _desc.current) / _desc.speed * CURRENT_WEIGHT;
		// すぐぶつかるほど大きく足す 見る時間の端で点数が急に変わらないように 端での値を引いて0から始める
		if (nearestTime < _desc.horizon) score += COLLISION_WEIGHT / std::max(nearestTime, MIN_COLLISION_TIME) - COLLISION_WEIGHT / std::max(_desc.horizon, MIN_COLLISION_TIME);
		// 左側の候補に少しだけ足す 正面どうしの2体がどちらも右へ避けるので 同じ側へ避け合って止まらない
		if (Vector3::Cross(_desc.desired, _velocity).y < 0.0f) score += SIDE_WEIGHT;
		return score;
	}
}

void NavAvoidance::RankVelocities(const NavAvoidanceDesc& _desc, const std::vector<NavNeighbor>& _neighbors, std::vector<NavVelocityCandidate>& _outCandidates)
{
	// 進みたい速度のままと 止まるのも候補に入れる
	_outCandidates.clear();
	_outCandidates.push_back({ _desc.desired, 0.0f });
	// 進みたい速度で誰にも触れないなら ほかの候補は調べない
	if (GetNearestTime(_desc, _neighbors, _desc.desired) >= _desc.horizon) return;
	_outCandidates.push_back({ Vector3::Zero, 0.0f });

	const float baseAngle{ std::atan2(_desc.desired.z, _desc.desired.x) };
	const int pitchCount{ _desc.isFlying ? static_cast<int>(AIR_PITCHES.size()) : 1 };
	for (const float speedRate : SPEED_RATES)
	{
		const float speed{ _desc.speed * speedRate };
		for (int i{ 0 }; i < pitchCount; i++)
		{
			for (int j{ 0 }; j < DIRECTION_COUNT; j++)
			{
				const float angle{ baseAngle + Math::PI * 2.0f * static_cast<float>(j) / static_cast<float>(DIRECTION_COUNT) };
				const float flat{ std::cos(AIR_PITCHES[i]) };
				_outCandidates.push_back({ Vector3{ std::cos(angle) * flat, std::sin(AIR_PITCHES[i]), std::sin(angle) * flat } * speed, 0.0f });
			}
		}
		if (!_desc.isFlying) continue;
		_outCandidates.push_back({ Vector3::Up * speed, 0.0f });
		_outCandidates.push_back({ Vector3::Down * speed, 0.0f });
	}

	for (NavVelocityCandidate& candidate : _outCandidates)
	{
		candidate.score = Evaluate(_desc, _neighbors, candidate.velocity);
	}
	std::sort(_outCandidates.begin(), _outCandidates.end(), [](const NavVelocityCandidate& _a, const NavVelocityCandidate& _b) { return _a.score < _b.score; });
}
