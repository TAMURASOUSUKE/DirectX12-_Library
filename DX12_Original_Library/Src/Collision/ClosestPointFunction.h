#pragma once
#include "Collider.h"
#include "CollisionInternalType.h"
#include "../Math/Vector/Vector3.h"

// 最近点を求める系の関数群
namespace ClosestPointFunction
{
	// 指定した点に最も近い線分上の点を求める
	Vector3 ClosestPointOnSegment(const Vector3& point, const Vector3& start, const Vector3& end);

	// 2本の線分の最近点を一つずつ求める 点に潰れた線分と平行線分も扱う P(s)=a+(b-a)s、Q(t)=c+(d-c)tと表し、|P(s)-Q(t)|が最小になるsとtを求める
	SegmentPair ClosestSegmentPair(const Vector3& a, const Vector3& b, const Vector3& c, const Vector3& d);
		
	// 三角形上の最近点を出す
	TriangleClosestPoint ClosestPointOnTriangle(const Vector3& _point, const Vector3& _a, const Vector3& _b, const Vector3& _c);

	// 線分の上で三角形に最も近い点を返す(カプセルの軸と三角形の距離計算で使う)
	Vector3 ClosestPointOnSegmentToTriangle(const Vector3& _start, const Vector3& _end, const Triangle& _triangle);

	// 線分の上で箱に最も近い点を始点0終点1の割合で返す
	float ClosestRatioOnSegmentToBox(const Vector3& _start, const Vector3& _end, const Box& _box);
}
