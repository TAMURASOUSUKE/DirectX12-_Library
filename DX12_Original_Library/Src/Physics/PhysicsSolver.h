#pragma once
#include "../Math/Vector/Vector3.h"
#include "PhysicsInternalType.h"

// 計算の解決のヘルパー
namespace PhysicsSolver 
{
	// ワールドの向きのベクトルへ慣性の逆数を掛ける(主軸の向きへ直す -> 軸ごとに掛ける -> ワールドへ戻す)
	Vector3 ApplyInverseInertia(const BodyData& _body, const Vector3& _vector);

	// 腕の先の点の速度(中心の速度 + 角速度 × 腕)
	Vector3 GetPointVelocity(const BodyData& _body, const Vector3& _arm);

	// 腕の先を _direction へ押した時の動きやすさ(質量の逆数 + 回って逃げる分)
	float GetInverseMassAt(const BodyData& _body, const Vector3& _arm, const Vector3& _direction);

	// AとBの腕の先へ逆向きに同じ力積を与える(速度と角速度の両方が変わる)
	void ApplyImpulse(BodyData& _bodyA, BodyData& _bodyB, const Vector3& _armA, const Vector3& _armB, const Vector3& _impulse);

	// 法線に垂直な向きを2つ作る(摩擦をかける向き)
	void MakeTangents(const Vector3& _normal, Vector3& _outTangent1, Vector3& _outTangent2);
}

