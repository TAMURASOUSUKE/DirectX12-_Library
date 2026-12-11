#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include "CollisionInternalConstant.h"
#include "CollisionInternalType.h"
#include "ClosestPointFunction.h"
#include "../Math/TSMath.h"
#include "CollisionSystem.h"

using namespace::ClosestPointFunction;

namespace 
{
	// 指定した方向に垂直な単位ベクトルを一つ求める 最近点同士が一致して通常の押し戻し方向を決められない場合の退避方向に使う。
	Vector3 PerpendicularTo(const Vector3& direction)
	{
		// まずUpとの外積からdirectionに垂直な方向を作る。
		Vector3 normal{ Vector3::Cross(direction, Vector3::Up) };
		// directionとUpが平行なら外積がゼロになるため、Rightを基準に作り直す。
		if (normal.LengthSquared() <= Math::EPSILON * Math::EPSILON) normal = Vector3::Cross(direction, Vector3::Right);
		// direction自体もゼロなら垂直方向を決められないため、固定方向を返す。
		if (normal.LengthSquared() <= Math::EPSILON * Math::EPSILON) return Vector3::Right;
		// 押し戻し距離へ方向ベクトルの長さが影響しないよう単位化する。
		normal.Normalize();
		return normal;
	}

	// 動くカプセルを触れない分だけすすめることを繰り返して最初に触れるところを探す
	template<typename ClosestPairFunction>
	bool AdvanceUntilContact(const Capsule& _moving, const Vector3& _direction, float _maxDistance, float _targetRadius, ClosestPairFunction _closestPair, RayToShapeResult& _result)
	{
		const float radiusSum{ _moving.radius + _targetRadius };
		float traveled{ 0.0f }; // ここまで進んだ距離

		for (int i = 0; i < SWEEP_ITERATION_COUNT; i++)
		{
			const Vector3 offset{ _direction * traveled };
			const SegmentPair pair{ _closestPair(_moving.startPos + offset, _moving.endPos + offset) }; // 動かした位置で見る
			const Vector3 toMoving{ pair.first - pair.second }; // 相手から動く形へ向かうベクトル
			const float distance{ toMoving.Length() };
			const float gap{ distance - radiusSum }; // 表面上の隙間

			// 最近点が重なって向きを作れない場合は進む向きの逆を法線とする
			const Vector3 normal{ distance > Math::EPSILON ? toMoving / distance : -_direction };
			const float closingSpeed{ -Vector3::Dot(_direction, normal) }; // 進む向きのうち相手に近づく成分
			if (closingSpeed <= Math::EPSILON) return false; // 離れていくか並んで動いている

			// 近づいていて隙間が許す誤差以下なら触れたとみなす
			if (gap <= SWEEP_TOLERANCE)
			{
				_result.distance = traveled;
				_result.normal = normal;
				_result.worldPosition = pair.second + normal * _targetRadius; // 相手の表面上の点
				return true;
			}

			traveled += gap / closingSpeed; // 今の近づく速さで隙間が0になる分だけすすめる
			if (traveled > _maxDistance) return false;
		}
		return false; // 回数の上限まで触れなかった
	}

	// 箱の6面の内外向きの法線が_directionに一番向いている面を探す
	BoxFace FindBoxFace(const Box& _box, const std::array<Vector3, 3>& _axes, const Vector3& _direction)
	{
		const std::array<float, 3> half{ _box.halfSize.x, _box.halfSize.y, _box.halfSize.z };
		int bestAxis{ 0 };
		float bestFacing{ -1.0f };
		for (int i = 0; i < 3; i++)
		{
			const float facing{ std::abs(Vector3::Dot(_axes[i], _direction)) };
			if (facing <= bestFacing) continue;
			bestFacing = facing;
			bestAxis = i;
		}

		// 軸の正の側の面か負の側の面か
		const float sign{ Vector3::Dot(_axes[bestAxis], _direction) >= 0.0f ? 1.0f : -1.0f };
		const int axisU{ (bestAxis + 1) % 3 };
		const int axisV{ (bestAxis + 2) % 3 };
		BoxFace face{};
		face.center = _box.center + _axes[bestAxis] * (half[bestAxis] * sign);
		face.normal = _axes[bestAxis] * sign;
		face.axisU = _axes[axisU];
		face.axisV = _axes[axisV];
		face.halfU = half[axisU];
		face.halfV = half[axisV];
		return face;
	}

	// 多角形を平面で切り、平面の内側(法線と逆の側)だけを残す 残った頂点の数を返す
	int ClipPolygon(const std::array<Vector3, MAX_CLIP_POINT_COUNT>& _points, int _pointCount, const Vector3& _planePoint, const Vector3& _planeNormal, 
		std::array<Vector3, MAX_CLIP_POINT_COUNT>& _outPoints)
	{
		int outCount{ 0 };
		for (int i = 0; i < _pointCount; i++)
		{
			const Vector3& current{ _points[i] };
			const Vector3& next{ _points[(i + 1) % _pointCount] };
			const float currentDistance{ Vector3::Dot(current - _planePoint, _planeNormal) }; // 正なら平面の外
			const float nextDistance{ Vector3::Dot(next - _planePoint, _planeNormal) };

			// 内側の頂点は残す
			if (currentDistance <= 0.0f && outCount < MAX_CLIP_POINT_COUNT) _outPoints[outCount++] = current;

			// 辺が平面をまたぐなら 平面との交点を足す
			const bool isCrossing{ (currentDistance < 0.0f && nextDistance > 0.0f) || (currentDistance > 0.0f && nextDistance < 0.0f) };
			// 辺が平面を交差しているので片方が負である点から引き算で合計を出して現在の長さを割ることで比率を出せる
			if (isCrossing && outCount < MAX_CLIP_POINT_COUNT) _outPoints[outCount++] = current + (next - current) * (currentDistance / (currentDistance - nextDistance));
		}
		return outCount;
	}
}

bool CollisionSystem::Intersect(Rect _rect01, Rect _rect02)
{
	if (!_rect01.IsValid() || !_rect02.IsValid()) return false;

	const Vector2 min01{ _rect01.GetMinPos() }; // 一つめの最小
	const Vector2 max01{ _rect01.GetMaxPos() }; // 一つめの最大
	const Vector2 min02{ _rect02.GetMinPos() }; // 二つめの最小
	const Vector2 max02{ _rect02.GetMaxPos() }; // 二つ目の最大
	// 判定を行う どれか一つでも重なっていなければ当たっていない
	if (max01.x < min02.x || min01.x > max02.x) return false;
	if (max01.y < min02.y || min01.y > max02.y) return false;
	return true;
}

bool CollisionSystem::Intersect(Box _box01, Box _box02)
{
	if (!_box01.IsValid() || !_box02.IsValid()) return false;

	// 回転がない場合はAABBを行う
	if (_box01.rotation == Quaternion::Identity && _box02.rotation == Quaternion::Identity)
	{
		const Vector3 min01{ _box01.center - _box01.halfSize }; // 一つめの最小
		const Vector3 max01{ _box01.center + _box01.halfSize }; // 一つめの最大
		const Vector3 min02{ _box02.center - _box02.halfSize }; // 二つめの最小
		const Vector3 max02{ _box02.center + _box02.halfSize }; // 二つ目の最大
		// 判定を行う どれか一つでも重なっていなければ当たっていない
		if (max01.x < min02.x || min01.x > max02.x) return false;
		if (max01.y < min02.y || min01.y > max02.y) return false;
		if (max01.z < min02.z || min01.z > max02.z) return false;
		return true;
	}

	// OBBをSATで行う
	const Vector3 dir{ Vector3::FromTo(_box01.center, _box02.center) }; // 中心間

	// 各軸をRotatevectorで回してワールド空間の方向を出す
	const Vector3 axisX01{ _box01.rotation.RotateVector({ 1.0f, 0.0f, 0.0f }) };
	const Vector3 axisY01{ _box01.rotation.RotateVector({ 0.0f, 1.0f, 0.0f }) };
	const Vector3 axisZ01{ _box01.rotation.RotateVector({ 0.0f, 0.0f, 1.0f }) };
	const Vector3 axisX02{ _box02.rotation.RotateVector({ 1.0f, 0.0f, 0.0f }) };
	const Vector3 axisY02{ _box02.rotation.RotateVector({ 0.0f, 1.0f, 0.0f }) };
	const Vector3 axisZ02{ _box02.rotation.RotateVector({ 0.0f, 0.0f, 1.0f }) };

	// 中心から面までのベクトル
	const Vector3 halfEdgeX01{ axisX01 * _box01.halfSize.x };
	const Vector3 halfEdgeY01{ axisY01 * _box01.halfSize.y };
	const Vector3 halfEdgeZ01{ axisZ01 * _box01.halfSize.z };
	const Vector3 halfEdgeX02{ axisX02 * _box02.halfSize.x };
	const Vector3 halfEdgeY02{ axisY02 * _box02.halfSize.y };
	const Vector3 halfEdgeZ02{ axisZ02 * _box02.halfSize.z };

	// 任意軸を受け取りその軸上において二つの箱が重なっているかをチェックする
	const auto overlapsOnAxis = [&dir, &halfEdgeX01, &halfEdgeY01, &halfEdgeZ01, &halfEdgeX02, &halfEdgeY02, &halfEdgeZ02](const Vector3& _n)
		{
			const float distDotN{ std::abs(Vector3::Dot(dir, _n)) }; // 分離軸候補に投影した中心間隔
			const float rA{ std::abs(Vector3::Dot(halfEdgeX01, _n)) + std::abs(Vector3::Dot(halfEdgeY01, _n)) + std::abs(Vector3::Dot(halfEdgeZ01, _n)) }; // 片方のBoxの分離軸に対する投影線分
			const float rB{ std::abs(Vector3::Dot(halfEdgeX02, _n)) + std::abs(Vector3::Dot(halfEdgeY02, _n)) + std::abs(Vector3::Dot(halfEdgeZ02, _n)) }; // 片方のBoxの分離軸に対する投影線分
			return (distDotN <= (rA + rB));
		};

	if (!overlapsOnAxis(axisX01)) return false; // Box1のローカルX軸方向の分離軸
	if (!overlapsOnAxis(axisY01)) return false; // Box1のローカルY軸方向の分離軸
	if (!overlapsOnAxis(axisZ01)) return false; // Box1のローカルZ軸方向の分離軸
	if (!overlapsOnAxis(axisX02)) return false; // Box2のローカルX軸方向の分離軸
	if (!overlapsOnAxis(axisY02)) return false; // Box2のローカルY軸方向の分離軸
	if (!overlapsOnAxis(axisZ02)) return false; // Box2のローカルZ軸方向の分離軸
	if (!overlapsOnAxis(Vector3::Cross(axisX01, axisX02))) return false; // Box1のローカルXとBox2のローカルXの2の外積による分離軸
	if (!overlapsOnAxis(Vector3::Cross(axisX01, axisY02))) return false; // Box1のローカルXとBox2のローカルYの2の外積による分離軸
	if (!overlapsOnAxis(Vector3::Cross(axisX01, axisZ02))) return false; // Box1のローカルXとBox2のローカルZの2の外積による分離軸
	if (!overlapsOnAxis(Vector3::Cross(axisY01, axisX02))) return false; // Box1のローカルYとBox2のローカルXの2の外積による分離軸
	if (!overlapsOnAxis(Vector3::Cross(axisY01, axisY02))) return false; // Box1のローカルYとBox2のローカルYの2の外積による分離軸
	if (!overlapsOnAxis(Vector3::Cross(axisY01, axisZ02))) return false; // Box1のローカルYとBox2のローカルZの2の外積による分離軸
	if (!overlapsOnAxis(Vector3::Cross(axisZ01, axisX02))) return false; // Box1のローカルZとBox2のローカルXの2の外積による分離軸
	if (!overlapsOnAxis(Vector3::Cross(axisZ01, axisY02))) return false; // Box1のローカルZとBox2のローカルYの2の外積による分離軸
	if (!overlapsOnAxis(Vector3::Cross(axisZ01, axisZ02))) return false; // Box1のローカルZとBox2のローカルZの2の外積による分離軸

	// ここまできたら当たっていると判定
	return true;
}

bool CollisionSystem::Intersect(Sphere _sphere01, Sphere _sphere02)
{
	if (!_sphere01.IsValid() || !_sphere02.IsValid()) return false; // 正しい値が入っているか確認

	const Vector3 center01{ _sphere01.center }; // 一つ目の球の中心
	const Vector3 center02{ _sphere02.center }; // 二つ目の球の中心

	const float distanceSquared{ Vector3::DistanceSquared(center01, center02) }; // 中心の距離の二乗
	const float totalRadiusSquared{ (_sphere01.radius + _sphere02.radius) * (_sphere01.radius + _sphere02.radius) }; // 半径の合計の二乗

	if (distanceSquared > totalRadiusSquared) return false; // 二つの球の半径の合計値より距離が離れていればfalse

	return  true;
}

bool CollisionSystem::Intersect(Sphere _sphere, Box  _box)
{
	if (!_sphere.IsValid() || !_box.IsValid()) return false; // 不正な値ならfalse

	const Vector3 dir{ Vector3::FromTo(_box.center, _sphere.center) }; // 中心同士のベクトル(差分)
	const Quaternion reverseRot{ Vector4{ -_box.rotation.x, -_box.rotation.y, -_box.rotation.z, _box.rotation.w } }; // 箱の逆回転
	const Vector3 localCenter{ reverseRot.RotateVector(dir) }; // 箱基準の球の中心座標

	// 最近点を求める
	const Vector3 nearestPosition{ std::clamp(localCenter.x, -_box.halfSize.x, _box.halfSize.x),
															  std::clamp(localCenter.y, -_box.halfSize.y, _box.halfSize.y),
															  std::clamp(localCenter.z, -_box.halfSize.z, _box.halfSize.z) };

	return Vector3::DistanceSquared(nearestPosition, localCenter) <= _sphere.radius * _sphere.radius;
}

bool CollisionSystem::Intersect(Capsule _capsule01, Capsule _capsule02)
{
	if (!_capsule01.IsValid() || !_capsule02.IsValid()) return false;
	const Vector3 A{ _capsule01.startPos };
	const Vector3 B{ _capsule01.endPos };
	const Vector3 C{ _capsule02.startPos };
	const Vector3 D{ _capsule02.endPos };

	// 点Pに最も近い、線分start-end上の点を返す
	const auto closestPointOnSegment = [](const Vector3& _P, const Vector3& _start, const Vector3& _end)
		{
			const Vector3 direction{ _end - _start };
			const float lengthSquared{ direction.LengthSquared() };

			if (lengthSquared <= Math::EPSILON * Math::EPSILON) return _start; // 線分の長さがほぼ0なら点として扱う
			const float t{ std::clamp(Vector3::Dot(_P - _start, direction) / lengthSquared, 0.0f, 1.0f) }; // 最近点までの割合
			return _start + direction * t;
		};

	// 最初の候補としてAとCD上でAに最も近い点
	Vector3 Q01{ A };
	Vector3 Q02{ closestPointOnSegment(A, C, D) };
	float minDistanceSquared{ Vector3::DistanceSquared(Q01, Q02) };

	// よりよい組が見つかったら距離と両方の点を更新
	const auto consider = [&](const Vector3& _point01, const Vector3& _point02)
		{
			const float distanceSquared{ Vector3::DistanceSquared(_point01, _point02) };
			if (distanceSquared < minDistanceSquared)
			{
				minDistanceSquared = distanceSquared;
				Q01 = _point01;
				Q02 = _point02;
			}
		};

	// 残り3つの端点候補
	consider(B, closestPointOnSegment(B, C, D));
	consider(closestPointOnSegment(C, A, B), C);
	consider(closestPointOnSegment(D, A, B), D);

	// 両方の線分の途中が最近点になる候補
	const Vector3 u{ B - A };
	const Vector3 v{ D - C };
	const Vector3 w{ A - C };

	// ほぼ平行な線分でも計算が崩れにくいよう、割合はdoubleで計算
	const auto dotD = [](const Vector3& _lhs, const Vector3& _rhs)
		{
			return static_cast<double>(_lhs.x) * _rhs.x + static_cast<double>(_lhs.y) * _rhs.y + static_cast<double>(_lhs.z) * _rhs.z;
		};

	const double a{ dotD(u, u) };
	const double b{ dotD(u, v) };
	const double c{ dotD(v, v) };
	const double d{ dotD(u, w) };
	const double e{ dotD(v, w) };
	const double denominator{ a * c - b * b };

	// 平行または長さ0ならこの候補は使わない　その場合の端点はもう調べてある
	if (denominator > 0.0f)
	{
		const double s{ (b * e - c * d) / denominator };
		const double t{ (a * e - b * d) / denominator };

		// 無限直線上の最近点が、両方の「線分内」にあるときだけ採用
		if (s >= 0.0 && s <= 1.0 && t >= 0.0 && t <= 1.0) consider(A + u * static_cast<float>(s), C + v * static_cast<float>(t));
	}

	// カプセルとして半径比較
	const float radiusSum{ _capsule01.radius + _capsule02.radius };
	return minDistanceSquared <= radiusSum * radiusSum;
}

bool CollisionSystem::Intersect(Capsule _capsule, Box _box)
{
	if (!_capsule.IsValid() || !_box.IsValid()) return false;
	// Boxの回転を打ち消しカプセルの軸線分をBoxのローカル空間へ移す
	const Quaternion inverseRotation{ Vector4{ -_box.rotation.x, -_box.rotation.y, -_box.rotation.z, _box.rotation.w } };
	const Vector3 a{ inverseRotation.RotateVector(_capsule.startPos - _box.center) };
	const Vector3 b{ inverseRotation.RotateVector(_capsule.endPos - _box.center) };
	const Vector3 direction{ b - a };

	const std::array<float, 3> start{ a.x, a.y, a.z };
	const std::array<float, 3> dir{ direction.x, direction.y, direction.z };
	const std::array<float, 3> half{ _box.halfSize.x, _box.halfSize.y, _box.halfSize.z };

	// 軸線分上の点 P(t) とBoxとの距離の二乗  t=0始点 t=1終点
	const auto distanceSquaredAt = [&](float _t)
		{
			const Vector3 point{ a + direction * _t };
			const Vector3 nearest{
				std::clamp(point.x, -_box.halfSize.x, _box.halfSize.x),
				std::clamp(point.y, -_box.halfSize.y, _box.halfSize.y),
				std::clamp(point.z, -_box.halfSize.z, _box.halfSize.z)
			};
			return (point - nearest).LengthSquared();
		};

	// 線分がBoxの各面の延長平面を横切るtを集めるその境界で距離関数の式が切り替わる。
	std::array<float, 8> cuts{};
	int cutCount{ 2 };
	cuts[0] = 0.0f;
	cuts[1] = 1.0f;

	for (int axis = 0; axis < 3; axis++)
	{
		if (dir[axis] == 0.0f) continue;

		for (int sign : { -1, 1 })
		{
			const float plane{ static_cast<float>(sign) * half[axis] };
			const float t{ (plane - start[axis]) / dir[axis] };

			if (t > 0.0f && t < 1.0f)
			{
				cuts[cutCount++] = t;
			}
		}
	}

	std::sort(cuts.begin(), cuts.begin() + cutCount);

	// 境界点を候補にする。
	float minDistanceSquared{ distanceSquaredAt(cuts[0]) };
	for (int i = 1; i < cutCount; i++)
	{
		minDistanceSquared = std::min(minDistanceSquared, distanceSquaredAt(cuts[i]));
	}

	// 各区間内では「Boxの外側にある軸」が変わらず距離の二乗は二次関数になる その最小位置も調べる
	for (int i = 0; i + 1 < cutCount; i++)
	{
		const float left{ cuts[i] };
		const float right{ cuts[i + 1] };
		if (right <= left) continue;

		const float middle{ (left + right) * 0.5f };
		float numerator{ 0.0f };
		float denominator{ 0.0f };

		for (int axis = 0; axis < 3; axis++)
		{
			const float valueAtMiddle{ start[axis] + dir[axis] * middle };

			float nearestFace{};
			if (valueAtMiddle < -half[axis]) nearestFace = -half[axis];
			else if (valueAtMiddle > half[axis]) nearestFace = half[axis];
			else continue; // この軸ではBoxの内側

			numerator += dir[axis] * (start[axis] - nearestFace);
			denominator += dir[axis] * dir[axis];
		}

		if (denominator > 0.0f)
		{
			const float nearestT{ std::clamp(-numerator / denominator, left, right) };
			minDistanceSquared = std::min(minDistanceSquared, distanceSquaredAt(nearestT));
		}
	}

	// 表面がちょうど触れる場合もtrue。
	return minDistanceSquared <= _capsule.radius * _capsule.radius;
}

bool CollisionSystem::Intersect(Capsule _capsule, Sphere _sphere)
{
	if (!_capsule.IsValid() || !_sphere.IsValid()) return false;

	const Vector3 A{ _capsule.startPos };
	const Vector3 B{ _capsule.endPos };
	const Vector3 P{ _sphere.center };
	Vector3 Q{ Vector3::Zero }; // 最近点
	Vector3 dir{ Vector3::FromTo(A, B) }; // capsule間のベクトル

	// 0除算を避けるために長さがない場合は始点とする
	if (dir.LengthSquared() < Math::EPSILON)
	{
		Q = A;
	}
	else
	{
		// カプセル始点->球までのベクトルを出し、カプセル間のベクトルと内積を取って投影してどの位置にあるのかをみる。そしてそれを割合にする(Dot(P-A, dir)ですでに1回dirがかかっているので二乗で割る)
		const float t{ std::clamp(Vector3::Dot(P - A, dir) / dir.LengthSquared(), 0.0f, 1.0f) };
		Q = A + t * dir;
	}

	// 最近点から級までの長さがカプセルの半径と級の半径を合計した距離より短いか
	return std::abs(Vector3::FromTo(Q, P).LengthSquared()) <= (_capsule.radius + _sphere.radius) * (_capsule.radius + _sphere.radius);
}

bool CollisionSystem::ComputePushOut(Rect _movable, Rect _obstacle, Vector2& _outMove)
{
	_outMove = Vector2::Zero;
	if (!Intersect(_movable, _obstacle)) return false;

	const Vector2 aMin{ _movable.GetMinPos() }; // 押し戻される方の最小
	const Vector2 aMax{ _movable.GetMaxPos() }; // 押し戻されるほうの最大
	const Vector2 bMin{ _obstacle.GetMinPos() }; // 固定されている方の最小
	const Vector2 bMax{ _obstacle.GetMaxPos() }; // 固定されている方の最大

	// 外へ出す候補
	const std::array<Vector2, 4> candidates{
		Vector2{ bMin.x - aMax.x, 0.0f },
		Vector2{ bMax.x - aMin.x, 0.0f },
		Vector2{ 0.0f, bMin.y - aMax.y },
		Vector2{ 0.0f, bMax.y - aMin.y }
	};
	_outMove = candidates[0];

	// 状態を見て戻す量を渡す
	for (const Vector2& candidate : candidates)
	{
		if (candidate.LengthSquared() < _outMove.LengthSquared()) _outMove = candidate;
	}
	return true;
}

bool CollisionSystem::ComputePushOut(Sphere _movable, Sphere _obstacle, Vector3& _outMove)
{
	// 非衝突時でも呼び出し側へ古い移動量を残さない。
	_outMove = Vector3::Zero;
	if (!Intersect(_movable, _obstacle)) return false;

	const Vector3 difference{ _movable.center - _obstacle.center }; // 障害物中心から移動側中心への方向
	const float distanceSquared{ difference.LengthSquared() }; // 中心一致判定用の距離の二乗
	// 2球がちょうど接触するときに必要な中心間距離。
	const float radiusSum{ _movable.radius + _obstacle.radius };
	// 中心が一致すると方向を決められず距離による除算もできないため、固定方向へ退避する。
	if (distanceSquared <= Math::EPSILON * Math::EPSILON)
	{
		_outMove = Vector3::Right * radiusSum; // 中心一致時は方向を固定する : 仮で右
		return true;
	}
	// differenceを単位方向に直し、半径合計-distanceのめり込み量だけ押し戻す。
	const float distance{ std::sqrt(distanceSquared) };
	// 中心間の距離を距離で割ることで法線とする radiusSum - distanceは押し戻す量
	_outMove = difference * (std::max(0.0f, radiusSum - distance) / distance);
	return true;
}

bool CollisionSystem::ComputePushOut(Sphere _movable, Box _obstacle, Vector3& _outMove)
{
	_outMove = Vector3::Zero;
	if (!Intersect(_movable, _obstacle)) return false;

	// Boxの逆回転で球中心をBoxローカル空間へ移し、回転のないAABBとして計算する。
	const Quaternion inverse{ Vector4{ -_obstacle.rotation.x, -_obstacle.rotation.y, -_obstacle.rotation.z, _obstacle.rotation.w } };
	const Vector3 center{ inverse.RotateVector(_movable.center - _obstacle.center) };

	// 球中心の各座標をBox範囲へ収め、Box上で球に最も近い点を求める。
	const Vector3 nearest{
		std::clamp(center.x, -_obstacle.halfSize.x, _obstacle.halfSize.x),
		std::clamp(center.y, -_obstacle.halfSize.y, _obstacle.halfSize.y),
		std::clamp(center.z, -_obstacle.halfSize.z, _obstacle.halfSize.z)
	};


	const Vector3 difference{ center - nearest }; // Box上の最近点から球中心へのローカル方向
	const float distanceSquared{ difference.LengthSquared() };
	Vector3 localMove{};
	// 球中心がBox外なら、最近点から球中心へ向かう方向にめり込み量だけ戻す。
	if (distanceSquared > Math::EPSILON * Math::EPSILON)
	{
		const float distance{ std::sqrt(distanceSquared) };
		localMove = difference * (std::max(0.0f, _movable.radius - distance) / distance); // 円の半径を考慮して押し戻し量を出す
	}
	else
	{
		// 球中心が箱の内側・表面上ならdifferenceがゼロになる。
		// 6面への移動量を比較し、最も近い面から球全体を出す。
		const std::array<float, 3> p{ center.x, center.y, center.z };
		const std::array<float, 3> h{ _obstacle.halfSize.x, _obstacle.halfSize.y, _obstacle.halfSize.z };
		float best{ std::numeric_limits<float>::infinity() };
		int bestAxis{ 0 };
		for (int axis = 0; axis < 3; axis++)
		{
			// 正負それぞれの面を越え、球の反対側までBox外へ出す移動量。
			const float positive{ h[axis] + _movable.radius - p[axis] };
			const float negative{ -h[axis] - _movable.radius - p[axis] };
			if (std::abs(positive) < std::abs(best))
			{
				best = positive;
				bestAxis = axis;
			}
			if (std::abs(negative) < std::abs(best))
			{
				best = negative;
				bestAxis = axis;
			}
		}
		// 最小移動となる一軸だけへ移動量を設定する
		if (bestAxis == 0) localMove.x = best;
		if (bestAxis == 1) localMove.y = best;
		if (bestAxis == 2) localMove.z = best;
	}
	_outMove = _obstacle.rotation.RotateVector(localMove); // ローカルの移動量をワールド空間へ戻す
	return true;
}

bool CollisionSystem::ComputePushOut(Capsule _movable, Sphere _obstacle, Vector3& _outMove)
{
	_outMove = Vector3::Zero;
	if (!Intersect(_movable, _obstacle)) return false;

	const Vector3 closest{ ClosestPointOnSegment(_obstacle.center, _movable.startPos, _movable.endPos) }; // 球中心に最も近いカプセル軸上の点
	const Vector3 difference{ closest - _obstacle.center }; // 球中心からカプセル軸上の最近点への方向
	const float distanceSquared{ difference.LengthSquared() };
	const float radiusSum{ _movable.radius + _obstacle.radius };

	// 最近点と球中心が一致すると通常の方向を作れないため、カプセル軸に垂直な方向へ退避する。
	if (distanceSquared <= Math::EPSILON * Math::EPSILON)
	{
		_outMove = PerpendicularTo(_movable.endPos - _movable.startPos) * radiusSum;
		return true;
	}

	const float distance{ std::sqrt(distanceSquared) };
	// 最近点同士を結ぶ単位方向へ、半径合計から実距離を引いためり込み量だけ戻す。
	_outMove = difference * (std::max(0.0f, radiusSum - distance) / distance);
	return true;
}

bool CollisionSystem::ComputePushOut(Capsule _movable, Capsule _obstacle, Vector3& _outMove)
{
	_outMove = Vector3::Zero;
	if (!Intersect(_movable, _obstacle)) return false;

	// 2本のカプセル中心軸について、それぞれの線分上の最近点を求める。
	const SegmentPair pair{ ClosestSegmentPair(_movable.startPos, _movable.endPos, _obstacle.startPos, _obstacle.endPos) };
	// 障害物側の最近点から移動側の最近点へ向かう方向。
	const Vector3 difference{ pair.first - pair.second };
	const float distanceSquared{ difference.LengthSquared() };
	const float radiusSum{ _movable.radius + _obstacle.radius };
	// 最近点同士が一致するとdifferenceがゼロになり、通常の分離方向を作れない。
	if (distanceSquared <= Math::EPSILON * Math::EPSILON)
	{
		const Vector3 firstAxis{ _movable.endPos - _movable.startPos };
		const Vector3 secondAxis{ _obstacle.endPos - _obstacle.startPos };
		// 非平行なら、両方の軸に垂直な外積方向を退避方向にする。
		Vector3 normal{ Vector3::Cross(firstAxis, secondAxis) };

		// 平行なら外積もゼロになるため、長い方の軸に垂直な方向を使う。
		if (normal.LengthSquared() <= Math::EPSILON * Math::EPSILON) normal = PerpendicularTo(firstAxis.LengthSquared() > secondAxis.LengthSquared() ? firstAxis : secondAxis);
		else normal.Normalize();

		_outMove = normal * radiusSum;
		return true;
	}
	const float distance{ std::sqrt(distanceSquared) };
	// 最近点同士を結ぶ単位方向へ、半径合計から実距離を引いためり込み量だけ戻す。
	_outMove = difference * (std::max(0.0f, radiusSum - distance) / distance);
	return true;
}

bool CollisionSystem::ComputePushOut(Box _movable, Box _obstacle, Vector3& _outMove)
{
	_outMove = Vector3::Zero;
	if (!Intersect(_movable, _obstacle)) return false;

	// 各BoxのローカルX・Y・Z軸を回転させ、ワールド空間での向きを求める。
	const std::array<Vector3, 3> axesA{
		_movable.rotation.RotateVector(Vector3::Right),
		_movable.rotation.RotateVector(Vector3::Up),
		_movable.rotation.RotateVector(Vector3::Forward)
	};
	const std::array<Vector3, 3> axesB{
		_obstacle.rotation.RotateVector(Vector3::Right),
		_obstacle.rotation.RotateVector(Vector3::Up),
		_obstacle.rotation.RotateVector(Vector3::Forward)
	};

	// 各ローカル軸方向の半分の長さ。候補軸への投影半径を求めるときに使う。
	const std::array<float, 3> halfA{ _movable.halfSize.x, _movable.halfSize.y, _movable.halfSize.z };
	const std::array<float, 3> halfB{ _obstacle.halfSize.x, _obstacle.halfSize.y, _obstacle.halfSize.z };
	// 移動側Boxの中心から障害物Boxの中心へ向かうベクトル。
	const Vector3 centerDelta{ _obstacle.center - _movable.center };
	// 全候補軸のうち、最も浅い重なりとその分離方向を保持する。
	float smallestOverlap{ std::numeric_limits<float>::infinity() };
	Vector3 moveDirection{ Vector3::Right };

	// 一つの分離軸候補へ両Boxを投影し、その軸上の重なり量を調べる。
	const auto consider = [&](Vector3 _axis)
		{
			const float lengthSquared{ _axis.LengthSquared() };
			if (lengthSquared <= Math::EPSILON * Math::EPSILON) return; // 平行軸の外積は無効
			_axis /= std::sqrt(lengthSquared); // 異なる軸の深さを比較できるよう単位化
			const float signedDistance{ Vector3::Dot(centerDelta, _axis) }; // 候補軸上の符号付き中心間距離
			float radiusA{ 0.0f };
			float radiusB{ 0.0f };
			// Boxの3本の半辺を候補軸へ投影し、絶対値の合計から投影半径を求める。
			for (int i = 0; i < 3; i++)
			{
				radiusA += halfA[i] * std::abs(Vector3::Dot(axesA[i], _axis));
				radiusB += halfB[i] * std::abs(Vector3::Dot(axesB[i], _axis));
			}
			// 投影半径の合計から中心間距離を引いた値が、この軸上の重なり量。
			const float overlap{ std::max(0.0f, radiusA + radiusB - std::abs(signedDistance)) };
			// 最も浅い重なりの軸が、最小移動で分離できるMTVになる。
			if (overlap < smallestOverlap)
			{
				smallestOverlap = overlap;
				moveDirection = signedDistance > 0.0f ? -_axis : _axis; // 障害物とは反対側を選ぶ
			}
		};

	// OBB同士のSATで必要な15軸を調べる。
	// 両Box自身の面法線6軸と、各軸同士の外積9軸。
	for (const Vector3& axis : axesA)
	{
		consider(axis);
	}

	for (const Vector3& axis : axesB)
	{
		consider(axis);
	}

	for (const Vector3& a : axesA)
	{
		for (const Vector3& b : axesB)
		{
			consider(Vector3::Cross(a, b));
		}
	}

	_outMove = moveDirection * smallestOverlap; // 最も浅い重なり方向へ必要量だけ移動する
	return true;
}

bool CollisionSystem::ComputePushOut(Capsule _movable, Box _obstacle, Vector3& _outMove)
{
	_outMove = Vector3::Zero;
	if (!_movable.IsValid() || !_obstacle.IsValid()) return false;

	// Boxの逆回転でカプセル中心軸をBoxローカル空間へ移す。
	// 回転したOBBを、軸に沿ったAABBとして計算できるようにする。
	const Quaternion inverse{ Vector4{ -_obstacle.rotation.x, -_obstacle.rotation.y, -_obstacle.rotation.z, _obstacle.rotation.w } };
	const Vector3 a{ inverse.RotateVector(_movable.startPos - _obstacle.center) };
	const Vector3 b{ inverse.RotateVector(_movable.endPos - _obstacle.center) };
	const Vector3 direction{ b - a }; // Boxローカル空間でのカプセル中心軸方向
	// X・Y・Zを同じループで処理できるよう配列化する。
	const std::array<float, 3> start{ a.x, a.y, a.z };
	const std::array<float, 3> dir{ direction.x, direction.y, direction.z };
	const std::array<float, 3> half{ _obstacle.halfSize.x, _obstacle.halfSize.y, _obstacle.halfSize.z };

	// 線分上の割合tにある点とAABBとの距離の二乗を求める。t=0が始点、t=1が終点。
	// 座標をBox範囲へclampすると、その点に最も近いBox上の点になる。
	const auto distanceSquaredAt = [&](float _t)
		{
			const Vector3 point{ a + direction * _t };
			const Vector3 nearest{
				std::clamp(point.x, -half[0], half[0]),
				std::clamp(point.y, -half[1], half[1]),
				std::clamp(point.z, -half[2], half[2])
			};
			return (point - nearest).LengthSquared();
		};

	// 線分上で「最も近いBoxの面」が変わる境界tを保存する。
	// Boxの6面と線分の両端を合わせ、境界は最大8個になる。
	std::array<float, 8> cuts{};
	int cutCount{ 2 };
	// 線分の始点t=0と終点t=1は必ず調査対象に含める。
	cuts[0] = 0.0f;
	cuts[1] = 1.0f;
	for (int axis = 0; axis < 3; ++axis)
	{
		// この軸方向へ動かない線分は面を横切らず、除算もできないため飛ばす。
		if (std::abs(dir[axis]) <= Math::EPSILON) continue;
		// 各軸について、Boxのマイナス側とプラス側の面を調べる。
		for (const int sign : { -1, 1 })
		{
			// start+dir*t=sign*halfをtについて解き、線分が面を横切る割合を求める。
			const float t{ (static_cast<float>(sign) * half[axis] - start[axis]) / dir[axis] };
			// 線分内の境界だけ追加する。両端の0と1は登録済み。
			if (t > 0.0f && t < 1.0f) cuts[cutCount++] = t;
		}
	}
	// 始点から終点へ向かう順に並べ、隣り合う値を一つの計算区間として扱う。
	std::sort(cuts.begin(), cuts.begin() + cutCount);

	// 始点を最初の候補とし、よりBoxに近いtが見つかるたびに更新する。
	float nearestT{ cuts[0] };
	float minDistanceSquared{ distanceSquaredAt(nearestT) };

	const auto consider = [&](float _t)
		{
			const float distanceSquared{ distanceSquaredAt(_t) };
			if (distanceSquared < minDistanceSquared)
			{
				minDistanceSquared = distanceSquared;
				nearestT = _t;
			}
		};

	// 面を横切る境界そのものも最短位置になる可能性があるため調べる。
	for (int i = 1; i < cutCount; i++)
	{
		consider(cuts[i]);
	}

	// 各区間の内部に存在する最短位置を調べる。
	// 区間内では各軸がBoxの内側か外側かが変わらず、距離二乗は二次式になる。
	for (int i = 0; i + 1 < cutCount; i++)
	{
		const float left{ cuts[i] };
		const float right{ cuts[i + 1] };

		// 角を同時に横切ると境界が重複するため、幅のない区間は飛ばす。
		if (right <= left) continue;

		// 区間中央を代表点にし、各軸がBoxのどの面より外側かを判定する。
		const float middle{ (left + right) * 0.5f };
		float numerator{ 0.0f };
		float denominator{ 0.0f };

		for (int axis = 0; axis < 3; axis++)
		{
			const float value{ start[axis] + dir[axis] * middle };
			float face{};

			// Box外にある軸だけ距離へ寄与する。内側の軸は最近点と同じなので無視する。
			if (value < -half[axis]) face = -half[axis];
			else if (value > half[axis]) face = half[axis];
			else continue;

			// 距離二乗D(t)^2を微分した式の係数を集める。
			// 最小位置はt=-numerator/denominatorで求められる。
			numerator += dir[axis] * (start[axis] - face);
			denominator += dir[axis] * dir[axis];
		}

		// 求めた最小位置を現在の区間内へ制限して比較する。
		if (denominator > 0.0f) consider(std::clamp(-numerator / denominator, left, right));
	}

	// 中心軸線分とBoxの最短距離がカプセル半径より大きければ非衝突。
	const float radiusSquared{ _movable.radius * _movable.radius };
	if (minDistanceSquared > radiusSquared) return false;

	Vector3 localMove{};
	// 軸の最近点がBox外なら、Box上の最近点から離れる方向へ押し戻す。
	if (minDistanceSquared > Math::EPSILON * Math::EPSILON)
	{
		const Vector3 point{ a + direction * nearestT };
		const Vector3 nearest{
			std::clamp(point.x, -half[0], half[0]),
			std::clamp(point.y, -half[1], half[1]),
			std::clamp(point.z, -half[2], half[2])
		};
		const float distance{ std::sqrt(minDistanceSquared) };
		// 単位分離方向へ、カプセル半径から実距離を引いためり込み量だけ移動する。
		localMove = (point - nearest) * (std::max(0.0f, _movable.radius - distance) / distance);
		localMove = (point - nearest) * (std::max(0.0f, _movable.radius - distance) / distance);
	}
	else
	{
		// 軸線分が箱と交差すると分離方向を作れないため、線分全体＋半径を最短面の外へ出す。
		float best{ std::numeric_limits<float>::infinity() };
		int bestAxis{ 0 };
		for (int axis = 0; axis < 3; ++axis)
		{
			// 線分の両端をこの軸へ投影し、軸方向の最小値と最大値を求める。
			const float end{ start[axis] + dir[axis] };
			const float segmentMin{ std::min(start[axis], end) };
			const float segmentMax{ std::max(start[axis], end) };
			// 線分全体と半径を正負それぞれの面外へ出す移動量。
			const float positive{ half[axis] + _movable.radius - segmentMin };
			const float negative{ -half[axis] - _movable.radius - segmentMax };

			if (std::abs(positive) < std::abs(best)) { best = positive; bestAxis = axis; }
			if (std::abs(negative) < std::abs(best)) { best = negative; bestAxis = axis; }
		}
		// 最小移動となる一軸だけへ移動量を設定する。
		if (bestAxis == 0) localMove.x = best;
		if (bestAxis == 1) localMove.y = best;
		if (bestAxis == 2) localMove.z = best;
	}
	_outMove = _obstacle.rotation.RotateVector(localMove); // ローカルの移動量をワールド空間へ戻す
	return true;
}

bool CollisionSystem::ComputeShapeContact(Sphere _sphereA, Sphere _sphereB, ShapeToShapeResult& _result)
{
	if (!_sphereA.IsValid() || !_sphereB.IsValid()) return false;

	const Vector3 dir{ _sphereB.center - _sphereA.center }; // 中心差分
	const float lengthSqr{ dir.LengthSquared() };
	const float radiusSum{ _sphereA.radius + _sphereB.radius };
	if (lengthSqr > radiusSum * radiusSum) return false; // 非接触

	const float length{ std::sqrtf(lengthSqr) };
	Vector3 normal{ length <= Math::EPSILON ? Vector3::Right : dir / length }; // 法線
	float depth{ radiusSum - length };
	Vector3 pointPosition{ _sphereA.center + normal * (_sphereA.radius - depth * 0.5f) }; // 接触した側の表面へ
	CollisionPoint point{ pointPosition, depth };
	_result.normal = normal;
	_result.points[0] = point;
	_result.pointCount = 1;
	return true;
}

bool CollisionSystem::ComputeShapeContact(Capsule _capsuleA, Sphere _sphereB, ShapeToShapeResult& _result)
{
	if (!_capsuleA.IsValid() || !_sphereB.IsValid()) return false;
	const Vector3 closestPoint{ ClosestPointOnSegment(_sphereB.center, _capsuleA.startPos, _capsuleA.endPos) }; // その軸上の最近点
	const Sphere closestPointSphere{ closestPoint, _capsuleA.radius }; // 最近点から見た球

	const Vector3 difference{ closestPoint - _sphereB.center }; // 球中心からカプセル軸上の最近点への方向
	const float distanceSquared{ difference.LengthSquared() };
	const float radiusSum{ _capsuleA.radius + _sphereB.radius };

	// 最近点と球中心が一致すると通常の方向を作れないため、カプセル軸に垂直な方向へ退避する
	if (distanceSquared <= Math::EPSILON * Math::EPSILON)
	{
		const Vector3 normal{ PerpendicularTo(_capsuleA.endPos - _capsuleA.startPos) }; // 軸に垂直な長さ1の向き
		const float depth{ radiusSum }; // 中心が重なっているので半径の合計だけ離す
		_result.normal = normal;
		_result.points[0] = CollisionPoint{ closestPoint + normal * (_capsuleA.radius - depth * 0.5f), depth };
		_result.pointCount = 1;
		return true;
	}
	return ComputeShapeContact(closestPointSphere, _sphereB, _result);
}

bool CollisionSystem::ComputeShapeContact(Capsule _capsuleA, Capsule _capsuleB, ShapeToShapeResult& _result)
{
	if (!_capsuleA.IsValid() || !_capsuleB.IsValid()) return false;

	const SegmentPair pair{ ClosestSegmentPair(_capsuleA.startPos, _capsuleA.endPos, _capsuleB.startPos, _capsuleB.endPos) };
	const Sphere sphereA{ pair.first, _capsuleA.radius }; // A側のSphere
	const Sphere sphereB{ pair.second, _capsuleB.radius }; // B側のSphere

	const Vector3 difference{ pair.second - pair.first }; // Aの最近点からBの最近点へ
	if (difference.LengthSquared() <= Math::EPSILON * Math::EPSILON)
	{
		const Vector3 axisA{ _capsuleA.endPos - _capsuleA.startPos };
		const Vector3 axisB{ _capsuleB.endPos - _capsuleB.startPos };

		// それぞれの軸に対して垂直な方向へ法線を作る
		Vector3 normal{ Vector3::Cross(axisA, axisB) };
		// 平行なら外積は0になるので長いほうの軸に垂直な向きを使う
		if (normal.LengthSquared() <= Math::EPSILON * Math::EPSILON) normal = PerpendicularTo(axisA.LengthSquared() > axisB.LengthSquared() ? axisA : axisB);
		else normal.Normalize();

		const float depth{ _capsuleA.radius + _capsuleB.radius };
		_result.normal = normal;
		_result.points[0] = CollisionPoint{ pair.first + normal * (_capsuleA.radius - depth * 0.5f), depth };
		_result.pointCount = 1;
		return true;
	}

	return ComputeShapeContact(sphereA, sphereB, _result);
}

bool CollisionSystem::ComputeShapeContact(Sphere _sphereA, Box _boxB, ShapeToShapeResult& _result)
{
	if (!_sphereA.IsValid() || !_boxB.IsValid()) return false;

	// Boxの逆回転で球中心をBoxローカル空間へ移し、回転のないAABBとして計算する。
	const Quaternion inverse{ Vector4{ -_boxB.rotation.x, -_boxB.rotation.y, -_boxB.rotation.z, _boxB.rotation.w } };
	const Vector3 center{ inverse.RotateVector(_sphereA.center - _boxB.center) }; // 箱を原点としたうえでの球の中心

	// 球中心の各座標をBox範囲へ収め、Box上で球に最も近い点を求める。
	const Vector3 nearest{
		std::clamp(center.x, -_boxB.halfSize.x, _boxB.halfSize.x),
		std::clamp(center.y, -_boxB.halfSize.y, _boxB.halfSize.y),
		std::clamp(center.z, -_boxB.halfSize.z, _boxB.halfSize.z)
	};

	const Vector3 difference{ nearest - center }; // 球から最近点へ
	Vector3 localNormal{ Vector3::Zero }; // ローカル法線
	float depth{ 0.0f }; // 深さ

	// ほぼ0つまり箱の中にあるとき
	if (difference.LengthSquared() <= Math::EPSILON * Math::EPSILON)
	{
		// 6面への移動量を比較し、最も近い面から球全体を出す
		const std::array<float, 3> p{ center.x, center.y, center.z };
		const std::array<float, 3> h{ _boxB.halfSize.x, _boxB.halfSize.y, _boxB.halfSize.z };
		float best{ std::numeric_limits<float>::infinity() }; // 戻す量
		int bestAxis{ 0 }; // 戻す軸
		for (int axis = 0; axis < 3; axis++)
		{
			// 正負それぞれの面を越え球の反対側までBox外へ出す移動量
			const float positive{ h[axis] + _sphereA.radius - p[axis] };
			const float negative{ -h[axis] - _sphereA.radius - p[axis] };
			if (std::abs(positive) < std::abs(best))
			{
				best = positive;
				bestAxis = axis;
			}
			if (std::abs(negative) < std::abs(best))
			{
				best = negative;
				bestAxis = axis;
			}
		}

		// bestAxisの結果を見て該当する軸に値を代入する A->Bへ法線が向くので押し戻す方向の逆にする
		if (bestAxis == 0) localNormal.x = best >= 0 ? -1.0f : 1.0f;
		else if (bestAxis == 1) localNormal.y = best >= 0 ? -1.0f : 1.0f;
		else if (bestAxis == 2) localNormal.z = best >= 0 ? -1.0f : 1.0f;
		depth = std::abs(best);
	}
	else
	{
		const float length{ difference.Length() };
		if (length > _sphereA.radius) return false; // 未接触
		localNormal = difference / length;
		depth = _sphereA.radius - length;
	}

	const Vector3 localPoint{ center + localNormal * (_sphereA.radius - depth * 0.5f) };
	// ワールドに戻す
	_result.normal = _boxB.rotation.RotateVector(localNormal);
	_result.points[0] = CollisionPoint{ _boxB.center + _boxB.rotation.RotateVector(localPoint), depth };
	_result.pointCount = 1;
	return true;
}

bool CollisionSystem::ComputeShapeContact(Capsule _capsuleA, Box _boxB, ShapeToShapeResult& _result)
{
	if (!_capsuleA.IsValid() || !_boxB.IsValid()) return false;

	// 軸の上で箱に最も近い点を探す
	const float nearestT{ ClosestRatioOnSegmentToBox(_capsuleA.startPos, _capsuleA.endPos, _boxB) };

	// 軸上の点
	Vector3 axisPoint{ _capsuleA.startPos + (_capsuleA.endPos - _capsuleA.startPos) * nearestT };
	Sphere nearestSphere{ axisPoint, _capsuleA.radius };
	return ComputeShapeContact(nearestSphere, _boxB, _result);
}

bool CollisionSystem::ComputeShapeContact(Box _boxA, Box _boxB, ShapeToShapeResult& _result)
{
	if (!Intersect(_boxA, _boxB)) return false; // 未接触

	// 各BoxのローカルX・Y・Z軸を回転させ、ワールド空間での向きを求める
	const std::array<Vector3, 3> axesA{
		_boxA.rotation.RotateVector(Vector3::Right),
		_boxA.rotation.RotateVector(Vector3::Up),
		_boxA.rotation.RotateVector(Vector3::Forward)
	};
	const std::array<Vector3, 3> axesB{
		_boxB.rotation.RotateVector(Vector3::Right),
		_boxB.rotation.RotateVector(Vector3::Up),
		_boxB.rotation.RotateVector(Vector3::Forward)
	};

	// 各ローカル軸方向の半分の長さ。候補軸への投影半径を求めるときに使う。
	const std::array<float, 3> halfA{ _boxA.halfSize.x, _boxA.halfSize.y, _boxA.halfSize.z };
	const std::array<float, 3> halfB{ _boxB.halfSize.x, _boxB.halfSize.y, _boxB.halfSize.z };
	// 移動側Boxの中心から障害物Boxの中心へ向かうベクトル。
	const Vector3 centerDelta{ _boxB.center - _boxA.center };
	// 全候補軸のうち、最も浅い重なりとその分離方向を保持する。
	float smallestOverlap{ std::numeric_limits<float>::infinity() };
	Vector3 moveDirection{ Vector3::Right };

	// 一つの分離軸候補へ両Boxを投影し、その軸上の重なり量を調べる。
	const auto consider = [&](Vector3 _axis)
		{
			const float lengthSquared{ _axis.LengthSquared() };
			if (lengthSquared <= Math::EPSILON * Math::EPSILON) return; // 平行軸の外積は無効
			_axis /= std::sqrt(lengthSquared); // 異なる軸の深さを比較できるよう単位化
			const float signedDistance{ Vector3::Dot(centerDelta, _axis) }; // 候補軸上の符号付き中心間距離
			float radiusA{ 0.0f };
			float radiusB{ 0.0f };
			// Boxの3本の半辺を候補軸へ投影し、絶対値の合計から投影半径を求める。
			for (int i = 0; i < 3; i++)
			{
				radiusA += halfA[i] * std::abs(Vector3::Dot(axesA[i], _axis));
				radiusB += halfB[i] * std::abs(Vector3::Dot(axesB[i], _axis));
			}
			// 投影半径の合計から中心間距離を引いた値が、この軸上の重なり量。
			const float overlap{ std::max(0.0f, radiusA + radiusB - std::abs(signedDistance)) };
			// 最も浅い重なりの軸が、最小移動で分離できるMTVになる。
			if (overlap < smallestOverlap)
			{
				smallestOverlap = overlap;
				moveDirection = signedDistance > 0.0f ? -_axis : _axis; // 障害物とは反対側を選ぶ
			}
		};

	// OBB同士のSATで必要な15軸を調べる 先に両Box自身の面法線6軸
	for (const Vector3& axis : axesA)
	{
		consider(axis);
	}

	for (const Vector3& axis : axesB)
	{
		consider(axis);
	}

	// 各軸同士の外積9軸 一番浅い軸になった時はどの辺の組だったかを覚えておく
	int edgeAxisA{ -1 };
	int edgeAxisB{ -1 };
	for (int i = 0; i < 3; i++)
	{
		for (int j = 0; j < 3; j++)
		{
			const float overlapBefor{ smallestOverlap }; // 現状までの一番浅いところを覚えておく
			consider(Vector3::Cross(axesA[i], axesB[j]));
			if (smallestOverlap >= overlapBefor) continue; // 今の値が今までより浅いなら超える
			edgeAxisA = i;
			edgeAxisB = j;
		}
	}

	const Vector3 normal{ -moveDirection }; // 動く方向の逆方向が法線になる
	const float depth{ smallestOverlap };
	_result.normal = normal;
	_result.pointCount = 0;

	// 法線に一番向いている面をAとBそれぞれ選ぶ (Aは法線の向きBは法線と逆の向き)
	const BoxFace faceA{ FindBoxFace(_boxA, axesA, normal) };
	const BoxFace faceB{ FindBoxFace(_boxB, axesB, -normal) };
	const float alignA{ Vector3::Dot(faceA.normal, normal) };
	const float alignB{ Vector3::Dot(faceB.normal, -normal) };

	// 面同士の接触 法線とそろっている方の面を基準にして相手の面をその枠で切り取る
	if ((std::max)(alignA, alignB) >= BOX_FACE_ALIGN_MIN)
	{
		const bool isReferenceA{ alignA >= alignB };
		const BoxFace& reference{ isReferenceA ? faceA : faceB };

		// 相手の箱の面のうち 基準と向かい合っている面
		const BoxFace incident{ isReferenceA ? FindBoxFace(_boxB, axesB, -reference.normal) : FindBoxFace(_boxA, axesA, -reference.normal) };

		// 相手の面の4つの角
		std::array<Vector3, MAX_CLIP_POINT_COUNT> polygon{};
		std::array<Vector3, MAX_CLIP_POINT_COUNT> clipped{};
		const Vector3 incidentU{ incident.axisU * incident.halfU };
		const Vector3 incidentV{ incident.axisV * incident.halfV };
		polygon[0] = incident.center + incidentU + incidentV;
		polygon[1] = incident.center - incidentU + incidentV;
		polygon[2] = incident.center - incidentU - incidentV;
		polygon[3] = incident.center + incidentU - incidentV;
		int polygonCount{ 4 };

		// 基準の面の4つの辺の外側を切り落とす
		const Vector3 referenceU{ reference.axisU * reference.halfU };
		const Vector3 referenceV{ reference.axisV * reference.halfV };
		polygonCount = ClipPolygon(polygon, polygonCount, reference.center + referenceU, reference.axisU, clipped);
		polygonCount = ClipPolygon(clipped, polygonCount, reference.center - referenceU, -reference.axisU, polygon);
		polygonCount = ClipPolygon(polygon, polygonCount, reference.center + referenceV, reference.axisV, clipped);
		polygonCount = ClipPolygon(clipped, polygonCount, reference.center - referenceV, -reference.axisV, polygon);

		// 基準の面より内側に入っている点だけが接触点 深さは面からの距離
		std::array<CollisionPoint, MAX_CLIP_POINT_COUNT> candidates{};
		int candidateCount{ 0 };
		for (int i = 0; i < polygonCount; i++)
		{
			const float distance{ Vector3::Dot(polygon[i] - reference.center, reference.normal) };
			if (distance > 0.0f) continue;
			// 点は相手の表面にあるので深さの半分だけ基準の面の側へすすめると二つの表面の真ん中になる
			candidates[candidateCount++] = CollisionPoint{ polygon[i] + reference.normal * (-distance * 0.5f), -distance };
		}

		if (candidateCount <= static_cast<int>(MAX_CONTACT_POINT_COUNT))
		{
			for (int i = 0; i < candidateCount; i++)
			{
				_result.points[i] = candidates[i];
			}
			_result.pointCount = candidateCount;
		}
		else
		{
			// 4つを超えたら面の対角の4つの向きに一番遠い点を1つずつ残す(広い範囲で支える)
			const std::array<Vector3, 4> directions{ reference.axisU + reference.axisV, reference.axisU - reference.axisV, -reference.axisU + reference.axisV, -reference.axisU - reference.axisV };
			for (const Vector3& direction : directions)
			{
				int farthest{ 0 };
				for (int i = 1; i < candidateCount; i++)
				{
					// i番目の点の方が今の一番よりdirectionの向きへ遠くへあるか
					if (Vector3::Dot(candidates[i].worldPosition, direction) > Vector3::Dot(candidates[farthest].worldPosition, direction)) farthest = i;
				}
				_result.points[_result.pointCount++] = candidates[farthest]; // 一番遠かった点を接触点として残す
			}
		}
		if (_result.pointCount > 0) return true;
	}

		// 辺どうしの接触 二本の辺の一番近い点どうしの真ん中を接触点にする
		if (edgeAxisA >= 0)
		{
			// 辺の真ん中の点(辺の向き以外の2軸は相手に近い側の端へ進む)
			Vector3 edgePointA{ _boxA.center };
			Vector3 edgePointB{ _boxB.center };
			for (int  i = 0; i < 3; i++)
			{
				if (i != edgeAxisA) edgePointA += axesA[i] * (Vector3::Dot(axesA[i], normal) >= 0.0f ? halfA[i] : -halfA[i]);
				if (i != edgeAxisB) edgePointB += axesB[i] * (Vector3::Dot(axesB[i], -normal) >= 0.0f ? halfB[i] : -halfB[i]);
			}

			// 2本の直線の一番近い点(辺の長さへ収める)
			const Vector3 directionA{ axesA[edgeAxisA] };
			const Vector3 directionB{ axesB[edgeAxisB] };
			const Vector3 between{ edgePointA - edgePointB };
			const float dotAB{ Vector3::Dot(directionA, directionB) };
			const float dotA{ Vector3::Dot(directionA, between) };
			const float dotB{ Vector3::Dot(directionB, between) };
			// 最近点同士を結んだベクトルが両方のDirectionに対して垂直になる辺上の点までの割合を求めるための連立方程式を解いたときの分母
			const float denominator{ 1 - dotAB * dotAB };
			float lengthA{ 0.0f };
			float lengthB{ 0.0f };
			if (denominator > Math::EPSILON)
			{
				// 範囲を箱の枠の中に制限する
				lengthA = std::clamp((dotAB * dotB - dotA) / denominator, -halfA[edgeAxisA], halfA[edgeAxisA]);
				lengthB = std::clamp((dotB - dotAB * dotA) / denominator, -halfB[edgeAxisB], halfB[edgeAxisB]);
			}

			const Vector3 closestA{ edgePointA + directionA * lengthA };
			const Vector3 closestB{ edgePointB + directionB * lengthB };
			_result.points[0] = CollisionPoint{ (closestA + closestB) * 0.5f, depth };
			_result.pointCount = 1;
			return true;
		}
	// どちらでも点が作れなかった時は 2つの箱の中心の間に1点を置く
	_result.points[0] = CollisionPoint{ (_boxA.center + _boxB.center) * 0.5f, depth };
	_result.pointCount = 1;
	return true;
}

bool CollisionSystem::ComputeShapeContact(Sphere _sphereA, Triangle _triangleB, ShapeToShapeResult& _result)
{
	if (!_sphereA.IsValid() || !_triangleB.IsValid()) return false;

	TriangleClosestPoint closestPoint{ ClosestPointOnTriangle(_sphereA.center, _triangleB.a, _triangleB.b, _triangleB.c) };
	const Vector3 difference{ closestPoint.point - _sphereA.center };

	// 中心と最近点が重なっている場合
	if (difference.LengthSquared() <= Math::EPSILON * Math::EPSILON)
	{
		// 法線を出して正規化して逆ベクトルにする
		Vector3 normal{ Vector3::Cross(_triangleB.b - _triangleB.a, _triangleB.c - _triangleB.a) };
		normal.Normalize();
		const float depth{ _sphereA.radius };
		_result.normal = -normal;
		_result.pointCount = 1;
		_result.points[0] = CollisionPoint{ _sphereA.center + _result.normal * (_sphereA.radius - depth * 0.5f), depth };
		return true;
	}

	// 半径が0の球にして既存関数で判定を行う
	Sphere closestSphere{ closestPoint.point, 0.0f };
	return ComputeShapeContact(_sphereA, closestSphere, _result);
}

bool CollisionSystem::ComputeShapeContact(Capsule _capsuleA, Triangle _triangleB, ShapeToShapeResult& _result)
{
	if (!_capsuleA.IsValid() || !_triangleB.IsValid()) return false;

	// 軸の上で三角形に最も近い点に球を置き 球と三角形の判定へ渡す(カプセルと箱と同じ形)
	const Vector3 axisPoint{ ClosestPointOnSegmentToTriangle(_capsuleA.startPos, _capsuleA.endPos, _triangleB) };
	const Sphere nearestSphere{ axisPoint, _capsuleA.radius };
	return ComputeShapeContact(nearestSphere, _triangleB, _result);
}

bool CollisionSystem::ComputeShapeContact(Box _boxA, Triangle _triangleB, ShapeToShapeResult& _result)
{
	if (!_boxA.IsValid() || !_triangleB.IsValid()) return false;

	// BoxのローカルX・Y・Z軸を回転させ、ワールド空間での向きを求める
	const std::array<Vector3, 3> axesA{
		_boxA.rotation.RotateVector(Vector3::Right),
		_boxA.rotation.RotateVector(Vector3::Up),
		_boxA.rotation.RotateVector(Vector3::Forward)
	};
	const std::array<float, 3> halfA{ _boxA.halfSize.x, _boxA.halfSize.y, _boxA.halfSize.z };
	const std::array<Vector3, 3> vertices{ _triangleB.a, _triangleB.b, _triangleB.c };
	const std::array<Vector3, 3> edges{ _triangleB.b - _triangleB.a, _triangleB.c - _triangleB.b, _triangleB.a - _triangleB.c };

	// 全候補軸のうち、最も浅い重なりとそのときの法線(A->B)を保持する
	float smallestOverlap{ std::numeric_limits<float>::infinity() };
	Vector3 normal{ Vector3::Up };
	bool isSeparated{ false }; // 重ならない軸が一つでもあれば非接触

	// 一つの分離軸候補へBoxと三角形を投影し、その軸上の重なり量を調べる
	const auto consider = [&](Vector3 _axis)
		{
			if (isSeparated) return;
			const float lengthSquared{ _axis.LengthSquared() };
			if (lengthSquared <= Math::EPSILON * Math::EPSILON) return; // 平行軸の外積は無効
			_axis /= std::sqrt(lengthSquared); // 異なる軸の深さを比較できるよう単位化

			// Boxを軸へ投影した中心と半径
			const float centerA{ Vector3::Dot(_boxA.center, _axis) };
			float radiusA{ 0.0f };
			for (int i = 0; i < 3; i++)
			{
				radiusA += halfA[i] * std::abs(Vector3::Dot(axesA[i], _axis));
			}

			// 三角形を軸へ投影した範囲(頂点3つの最小と最大)
			float minB{ Vector3::Dot(vertices[0], _axis) };
			float maxB{ minB };
			for (int i = 1; i < 3; i++)
			{
				const float projected{ Vector3::Dot(vertices[i], _axis) };
				minB = std::min(minB, projected);
				maxB = std::max(maxB, projected);
			}

			// 三角形がBoxの+axis側にあるとみたときの重なりと -axis側にあるとみたときの重なり
			const float overlapPlus{ (centerA + radiusA) - minB };
			const float overlapMinus{ maxB - (centerA - radiusA) };
			if (overlapPlus < 0.0f || overlapMinus < 0.0f)
			{
				isSeparated = true;
				return;
			}
			// 浅い方がこの軸で離すのに必要な量 法線はBoxから三角形へ向かう向き
			if (overlapPlus < smallestOverlap)
			{
				smallestOverlap = overlapPlus;
				normal = _axis;
			}
			if (overlapMinus < smallestOverlap)
			{
				smallestOverlap = overlapMinus;
				normal = -_axis;
			}
		};

	// Boxと三角形のSATで必要な13軸を調べる
	// Boxの面法線3軸 三角形の面法線1軸 Boxの軸と三角形の辺の外積9軸
	for (const Vector3& axis : axesA)
	{
		consider(axis);
	}

	consider(Vector3::Cross(edges[0], _triangleB.c - _triangleB.a));

	for (const Vector3& axis : axesA)
	{
		for (const Vector3& edge : edges)
		{
			consider(Vector3::Cross(axis, edge));
		}
	}

	if (isSeparated) return false;

	const float depth{ smallestOverlap };

	_result.normal = normal;
	_result.pointCount = 0;

	// 法線が三角形の面の向きとそろっていれば箱の面を三角形の枠で切り取って複数の点を出す
	Vector3 triangleNormal{ Vector3::Cross(edges[0], _triangleB.c - _triangleB.a) };
	triangleNormal.Normalize();
	if (std::abs(Vector3::Dot(triangleNormal, normal)) >= BOX_FACE_ALIGN_MIN)
	{
		// 箱の面のうち三角形の方を向いている面の4つの角
		const BoxFace face{ FindBoxFace(_boxA, axesA, normal) };
		std::array<Vector3, MAX_CLIP_POINT_COUNT> polygon{};
		std::array<Vector3, MAX_CLIP_POINT_COUNT> clipped{};
		const Vector3 faceU{ face.axisU * face.halfU };
		const Vector3 faceV{ face.axisV * face.halfV };
		polygon[0] = face.center + faceU + faceV;
		polygon[1] = face.center - faceU + faceV;
		polygon[2] = face.center - faceU - faceV;
		polygon[3] = face.center + faceU - faceV;
		int polygonCount{ 4 };

		// 三角形の3つの辺の外側を切り落とす(辺と面の法線の外積が 辺から外へ向く向き)
		polygonCount = ClipPolygon(polygon, polygonCount, vertices[0], Vector3::Cross(edges[0], triangleNormal), clipped);
		polygonCount = ClipPolygon(clipped, polygonCount, vertices[1], Vector3::Cross(edges[1], triangleNormal), polygon);
		polygonCount = ClipPolygon(polygon, polygonCount, vertices[2], Vector3::Cross(edges[2], triangleNormal), clipped);

		// 三角形の面を超えて入っている点だけが接触点深さは面からの距離
		std::array<CollisionPoint, MAX_CLIP_POINT_COUNT> candidates{};
		int candidateCount{ 0 };
		for (int  i = 0; i < polygonCount; i++)
		{
			const float pointDepth{ Vector3::Dot(clipped[i] - vertices[0], normal) };
			if (pointDepth < 0.0f) continue;
			// 点は箱の表面にあるので深さの半分だけ戻すと2つの表面の真ん中になる
			candidates[candidateCount++] = CollisionPoint{ clipped[i] - normal * (pointDepth * 0.5f), pointDepth };
		}

		if (candidateCount <= static_cast<int>(MAX_CONTACT_POINT_COUNT))
		{
			for (int i = 0; i < candidateCount; i++)
			{
				_result.points[i] = candidates[i];
			}
			_result.pointCount = candidateCount;
		}
		else
		{
			// 4つを超えたら面の対角の4つの向きに一番遠い点を1つずつ残す
			const std::array<Vector3, 4> directions{ face.axisU + face.axisV, face.axisU - face.axisV, -face.axisU + face.axisV, -face.axisU - face.axisV };
			for (const Vector3& direction : directions)
			{
				int farthest{ 0 };
				for (int i = 1; i < candidateCount; i++)
				{
					if (Vector3::Dot(candidates[i].worldPosition, direction) > Vector3::Dot(candidates[farthest].worldPosition, direction)) farthest = i;
				}
				_result.points[_result.pointCount++] = candidates[farthest];
			}
		}
		if (_result.pointCount > 0) return true;
	}

	// 面同士でない時は今まで通り箱の一番突き出た角を一点にする
	Vector3 deepestCorner{ _boxA.center };
	for (int i = 0; i < 3; i++)
	{
		// この軸が法線の向きにどれだけ向いているか
		const float facing{ Vector3::Dot(axesA[i], normal) };
		// 向いているなら足す 逆を向いているなら引く(半分の長さだけ軸の向きへ)
		if (facing >= 0.0f) deepestCorner += axesA[i] * halfA[i];
		else deepestCorner -= axesA[i] * halfA[i];
	}

	// 角はBoxの表面なので、深さの半分だけ戻すと2つの表面の真ん中になる
	_result.points[0] = CollisionPoint{ deepestCorner - normal * (depth * 0.5f), depth };
	_result.pointCount = 1;
	return true;
}

bool CollisionSystem::ComputeRayContact(Vector3 _origin, Vector3 _direction, float _maxDistance, Sphere	_sphere, RayToShapeResult& _result)
{
	if (!_sphere.IsValid()) return false;
	if (_direction.LengthSquared() <= Math::EPSILON * Math::EPSILON) return false;

	const Vector3 difference{ _sphere.center - _origin };
	const float radiusSqr{ _sphere.radius * _sphere.radius };

	// 原点がかぶっている場合
	if (difference.LengthSquared() <= radiusSqr)
	{
		_result.worldPosition = _origin;
		_result.normal = -_direction;
		_result.distance = 0.0f;
		return true;
	}

	const float projection{ Vector3::Dot(difference, _direction) };
	if (projection < 0) return false;

	// Rayの直線から球の中心へ下ろした垂線を直接作りその長さの二乗を出す
	const Vector3 perpendicular{ difference - _direction * projection };
	const float lengthSqr{ perpendicular.LengthSquared() };
	if (lengthSqr > radiusSqr) return false;

	// 球の半径の二乗から球の中心から投影位置までの距離の二乗を引く
	const float halfChordLength{ std::sqrtf(radiusSqr - lengthSqr) };
	const float t{ projection - halfChordLength }; // Rayの始点位置から球に入るまでの距離
	if (_maxDistance < t) return false; // 最大距離より遠くにいる

	_result.worldPosition = _origin + _direction * t;
	_result.normal = (_result.worldPosition - _sphere.center) / _sphere.radius;
	_result.distance = t;
	return true;
}

bool CollisionSystem::ComputeRayContact(Vector3 _origin, Vector3 _direction, float _maxDistance, Capsule _capsule, RayToShapeResult& _result)
{
	if (!_capsule.IsValid()) return false;
	if (_direction.LengthSquared() <= Math::EPSILON * Math::EPSILON) return false;

	// 始点がカプセルの中かを見る
	const Vector3 nearestOnAxis{ ClosestPointOnSegment(_origin, _capsule.startPos, _capsule.endPos) };
	const float radiusSqr{ _capsule.radius * _capsule.radius };
	if ((nearestOnAxis - _origin).LengthSquared() <= radiusSqr)
	{
		_result.worldPosition = _origin;
		_result.normal = -_direction;
		_result.distance = 0.0f;
		return true;
	}

	// 両端の球
	bool isHit{ false }; // 当たったか
	float nearestDistance{ _maxDistance }; // 一番近いところまでの距離
	RayToShapeResult candidate{};
	if (ComputeRayContact(_origin, _direction, nearestDistance, Sphere{ _capsule.startPos, _capsule.radius }, candidate))
	{
		_result = candidate;
		nearestDistance = candidate.distance;
		isHit = true;
	}
	if (ComputeRayContact(_origin, _direction, nearestDistance, Sphere{ _capsule.endPos, _capsule.radius }, candidate))
	{
		_result = candidate;
		nearestDistance = candidate.distance;
		isHit = true;
	}

	// 側面の筒
	const Vector3 axisVector{ _capsule.endPos - _capsule.startPos };
	const float axisLength{ axisVector.Length() };
	if (axisLength <= Math::EPSILON) return isHit;

	const Vector3 axis{ axisVector / axisLength }; // 軸を単位化する

	// 軸の成分を消す
	const Vector3 toStart{ _capsule.startPos - _origin };
	const Vector3 prepDirection{ _direction - axis * Vector3::Dot(_direction, axis) }; // 軸に沿ったDirectionの長さ分のベクトルから軸に垂直な線分をDirectionまで伸ばす
	const Vector3 prepToStart{ toStart - axis * Vector3::Dot(toStart, axis) }; // Rayの始点 → 軸の直線上の一番近い点（toStartの軸に垂直な成分）
	const float prepLength{ prepDirection.Length() };
	// Rayが軸と平行なら当たらないので弾く
	if (prepLength <= Math::EPSILON) return isHit;

	// 球と同じロジックで垂線を直接作りその長さの二乗を半径と比べる
	const float projection{ Vector3::Dot(prepToStart, prepDirection) / prepLength };
	const Vector3 perpendicular{ prepToStart - prepDirection * (projection / prepLength) };
	const float distanceSqr{ perpendicular.LengthSquared() };
	if (distanceSqr > radiusSqr) return isHit;

	const float halfChord{ std::sqrtf(radiusSqr - distanceSqr) };
	const float tExit{ (projection + halfChord) / prepLength }; // 筒から出るまでの距離
	if (tExit < 0.0f) return isHit; // 筒が後ろにある

	// 入る距離が負なら始点は筒の中なので0にしてsの確認へ進める
	const float t{ std::max((projection - halfChord) / prepLength, 0.0f) };
	if (t > nearestDistance) return isHit;

	const Vector3 point{ _origin + _direction * t };
	const float s{ Vector3::Dot(point - _capsule.startPos, axis) };
	if (s < 0.0f || s > axisLength) return isHit;
	_result.worldPosition = point;
	_result.distance = t;
	_result.normal = (point - (_capsule.startPos + axis * s)) / _capsule.radius;
	isHit = true;

	return isHit;
}

bool CollisionSystem::ComputeRayContact(Vector3 _origin, Vector3 _direction, float _maxDistance, Box _box, RayToShapeResult& _result)
{
	if (!_box.IsValid()) return false;
	if (_direction.LengthSquared() <= Math::EPSILON * Math::EPSILON) return false;

	// Boxの回転を打ち消しRayをBoxのローカル空間へ移す
	const Quaternion inverseRotation{ Vector4{ -_box.rotation.x, -_box.rotation.y, -_box.rotation.z, _box.rotation.w } };
	const Vector3 localOrigin{ inverseRotation.RotateVector(_origin - _box.center) };
	const Vector3 localDirection{ inverseRotation.RotateVector(_direction) };

	const std::array<float, 3> half{ _box.halfSize.x, _box.halfSize.y, _box.halfSize.z };
	const std::array<float, 3> start{ localOrigin.x, localOrigin.y, localOrigin.z };
	const std::array<float, 3> dir{ localDirection.x, localDirection.y, localDirection.z };

	float tEnter{ -std::numeric_limits<float>::max() }; // 入るtの中で一番大きい
	float tExit{ std::numeric_limits<float>::max() }; // 出るtで一番小さい
	std::size_t enterAxis{ 0 }; // tEnterを出した軸
	for (std::size_t i = 0; i < 3; i++)
	{
		// 割り算ができないため向きがほぼ0の軸から行う
		if (std::abs(dir[i]) <= Math::EPSILON)
		{
			// 向きが0の時に始点が探索軸方向に半サイズより大きく出ていれば当たることはないのでfalseを返す
			if (std::abs(start[i]) > half[i]) return false;
			else continue;
		}

		// Start + dir * t = ±halfをtについて解く 
		const float t1{ (-half[i] - start[i]) / dir[i] };
		const float t2{ (half[i] - start[i]) / dir[i] };

		// 小さいほうをnear遠いほうをfarにする
		const float tNear{ std::min(t1, t2) };
		const float tFar{ std::max(t1, t2) };

		// 入る位置が遠いものと出る位置が一番近いところを選ぶ
		if (tNear > tEnter)
		{
			tEnter = tNear;
			enterAxis = i; // 入るところの軸の面を見る
		}
		if (tFar < tExit)
		{
			tExit = tFar;
		}
	}

	if (tEnter > tExit) return false; // 入ったところが出たところの奥にあるのはBoxの外を通っている時なのでfalse
	if (tExit < 0.0f) return false; // 箱が後ろにある場合

	// 始点が箱の中なのでtrue
	if (tEnter <= 0.0f)
	{
		_result.worldPosition = _origin;
		_result.normal = -_direction;
		_result.distance = 0.0f;
		return true;
	}

	if (tEnter > _maxDistance) return false; // 最大距離よりも遠いので届かない

	// 法線の作成
	std::array<float, 3> localNormal{ 0.0f, 0.0f, 0.0f };
	localNormal[enterAxis] = dir[enterAxis] > 0.0f ? -1.0f : 1.0f; // 入った面がどちらかを方向から判断する
	_result.normal = _box.rotation.RotateVector(Vector3{ localNormal[0], localNormal[1], localNormal[2] });
	_result.worldPosition = _origin + _direction * tEnter;
	_result.distance = tEnter;
	return true;
}

bool CollisionSystem::ComputeRayContact(Vector3 _origin, Vector3 _direction, float _maxDistance, Triangle _triangle, RayToShapeResult& _result)
{
	if (!_triangle.IsValid()) return false;

	// 面の向きを出してどれくらい向かっているかを出す
	const Vector3 normal{ Vector3::Cross(_triangle.b - _triangle.a, _triangle.c - _triangle.a) };
	const float denominator{ Vector3::Dot(normal, _direction) };
	if (denominator * denominator <= Math::EPSILON * Math::EPSILON * normal.LengthSquared()) return false;

	// 平面に当たるまでの距離
	const float t{ Vector3::Dot(normal, _triangle.a - _origin) / denominator };
	if (t < 0.0f || t > _maxDistance) return false;

	// 当たった点が三角形の中か
	const Vector3 point{ _origin + _direction * t };
	if (Vector3::Dot(Vector3::Cross(_triangle.b - _triangle.a, point - _triangle.a), normal) < 0.0f) return false;
	if (Vector3::Dot(Vector3::Cross(_triangle.c - _triangle.b, point - _triangle.b), normal) < 0.0f) return false;
	if (Vector3::Dot(Vector3::Cross(_triangle.a - _triangle.c, point - _triangle.c), normal) < 0.0f) return false;
	_result.worldPosition = point;
	_result.distance = t;
	_result.normal = Vector3::Normalized(normal);
	if (denominator > 0.0f) _result.normal = -_result.normal;
	return true;
}

bool CollisionSystem::ComputeSweepContact(Capsule _moving, Vector3 _direction, float _maxDistance, Sphere _sphere, RayToShapeResult& _result)
{
	if (!_moving.IsValid() || !_sphere.IsValid()) return false;
	if (_direction.LengthSquared() <= Math::EPSILON * Math::EPSILON) return false;

	// 軸の上での球の中心に最も近い点と球の中心の組
	const auto closestPair{ [&_sphere](const Vector3& _start, const Vector3& _end) { return SegmentPair{ ClosestPointOnSegment(_sphere.center, _start, _end), _sphere.center }; } };
	return AdvanceUntilContact(_moving, _direction, _maxDistance, _sphere.radius, closestPair, _result);
}

bool CollisionSystem::ComputeSweepContact(Capsule _moving, Vector3 _direction, float _maxDistance, Capsule _capsule, RayToShapeResult& _result)
{
	if (!_moving.IsValid() || !_capsule.IsValid()) return false;
	if (_direction.LengthSquared() <= Math::EPSILON * Math::EPSILON) return false;

	// 2本の軸の最近点の組
	const auto closestPair{ [&_capsule](const Vector3& _start, const Vector3& _end) { return ClosestSegmentPair(_start, _end, _capsule.startPos, _capsule.endPos); } };
	return AdvanceUntilContact(_moving, _direction, _maxDistance, _capsule.radius, closestPair, _result);
}

bool CollisionSystem::ComputeSweepContact(Capsule _moving, Vector3 _direction, float _maxDistance, Box _box, RayToShapeResult& _result)
{
	if (!_moving.IsValid() || !_box.IsValid()) return false;
	if (_direction.LengthSquared() <= Math::EPSILON * Math::EPSILON) return false;

	// 逆回転を作る
	const Quaternion inverse{ Vector4{ -_box.rotation.x, -_box.rotation.y, -_box.rotation.z, _box.rotation.w } };
	// 軸の上で箱に最も近い点とその点に最も近い箱の上の点の組
	const auto closestPair{ [&_box, &inverse](const Vector3& _start, const Vector3& _end)
	{
			const float ratio{ ClosestRatioOnSegmentToBox(_start, _end, _box) };
			const Vector3 onSegment{ _start + (_end - _start) * ratio };
			// 箱のローカルへ移して大きさの中へ収めると箱の上の最近点になる
			const Vector3 local{ inverse.RotateVector(onSegment - _box.center) };
			const Vector3 clamped{
				std::clamp(local.x, -_box.halfSize.x, _box.halfSize.x),
				std::clamp(local.y, -_box.halfSize.y, _box.halfSize.y),
				std::clamp(local.z, -_box.halfSize.z, _box.halfSize.z) };
			return SegmentPair{ onSegment, _box.center + _box.rotation.RotateVector(clamped) };
	} };
	return AdvanceUntilContact(_moving, _direction, _maxDistance, 0.0f, closestPair, _result); // 箱は半径を持たない
}

bool CollisionSystem::ComputeSweepContact(Capsule _moving, Vector3 _direction, float _maxDistance, Triangle _triangle, RayToShapeResult& _result)
{
	if (!_moving.IsValid() || !_triangle.IsValid()) return false;
	if (_direction.LengthSquared() <= Math::EPSILON * Math::EPSILON) return false;
	// 軸の上で三角形に最も近い点と その点に最も近い三角形の上の点の組
	const auto closestPair = [&_triangle](const Vector3& _start, const Vector3& _end)
		{
			const Vector3 onSegment{ ClosestPointOnSegmentToTriangle(_start, _end, _triangle) };
			return SegmentPair{ onSegment, ClosestPointOnTriangle(onSegment, _triangle.a, _triangle.b, _triangle.c).point };
		};
	return AdvanceUntilContact(_moving, _direction, _maxDistance, 0.0f, closestPair, _result); // 三角形は半径を持たない
}
