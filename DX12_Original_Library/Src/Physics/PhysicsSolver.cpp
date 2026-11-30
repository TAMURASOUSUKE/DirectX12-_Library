#include "PhysicsSolver.h"

Vector3 PhysicsSolver::ApplyInverseInertia(const BodyData& _body, const Vector3& _vector)
{
	// 主軸のワールドでの向き(Bodyの回転と形の中の主軸の向きを合わせる)
	const Quaternion axisRotation{ _body.rotation * _body.inertiaRotation };
	const Quaternion inverseRotation{ Vector4{ -axisRotation.x, -axisRotation.y, -axisRotation.z, axisRotation.w } };

	// 主軸の向きへ直して軸ごとに逆数を掛けてワールドへ戻す
	const Vector3 local{ inverseRotation.RotateVector(_vector) };
	return axisRotation.RotateVector(Vector3{ local.x * _body.inertiaInverse.x, local.y * _body.inertiaInverse.y, local.z * _body.inertiaInverse.z });
}

Vector3 PhysicsSolver::GetPointVelocity(const BodyData& _body, const Vector3& _arm)
{
	return _body.velocity + Vector3::Cross(_body.angularVelocity, _arm);
}

float PhysicsSolver::GetInverseMassAt(const BodyData& _body, const Vector3& _arm, const Vector3& _direction)
{
	// 押したときに生まれる角速度が腕の先をDirectionへどれだけ動かすか
	const Vector3 turn{ ApplyInverseInertia(_body, Vector3::Cross(_arm, _direction)) };
	return _body.massInverse + Vector3::Dot(Vector3::Cross(turn, _arm), _direction);
}

void PhysicsSolver::ApplyImpulse(BodyData& _bodyA, BodyData& _bodyB, const Vector3& _armA, const Vector3& _armB, const Vector3& _impulse)
{
	_bodyA.velocity -= _impulse * _bodyA.massInverse;
	_bodyA.angularVelocity -= ApplyInverseInertia(_bodyA, Vector3::Cross(_armA, _impulse));
	_bodyB.velocity += _impulse * _bodyB.massInverse;
	_bodyB.angularVelocity += ApplyInverseInertia(_bodyB, Vector3::Cross(_armB, _impulse));
}

void PhysicsSolver::MakeTangents(const Vector3& _normal, Vector3& _outTangent1, Vector3& _outTangent2)
{
	Vector3 tangent{ Vector3::Cross(_normal, Vector3::Up) };
	// 法線が上下を向いていると外積が0になるので別の軸を使う
	if (tangent.LengthSquared() <= Math::EPSILON) tangent = Vector3::Cross(_normal, Vector3::Right);
	tangent.Normalize();
	_outTangent1 = tangent;
	_outTangent2 = Vector3::Cross(_normal, tangent);
}
