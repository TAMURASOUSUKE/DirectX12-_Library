#include <cmath>
#include <variant>
#include "../Math/MathConstant.h"
#include "PhysicsValidation.h"

namespace
{
	// 形ごとの慣性(主軸の回しにくさ)と主軸の向きを求める 形の中心がbodyの位置にあるものとしてあつかう
	void ComputeInertia(const Sphere& _sphere, float _mass, Vector3& _outInertia, Quaternion& _outRotation)
	{
		// 球はどの軸に対しても(2/5) * 質量 * 半径の二乗
		const float inertia{ 0.4f * _mass * _sphere.radius * _sphere.radius };
		_outInertia = Vector3{ inertia, inertia, inertia };
		_outRotation = Quaternion::Identity;
	}

	void ComputeInertia(const Box& _box, float _mass, Vector3& _outInertia, Quaternion& _outRotation)
	{
		// 箱は軸ごとに(1/3) * 質量 * (ほかの二軸の半分の長さの二乗の合計)
		const Vector3 halfSize{ _box.halfSize };
		_outInertia = Vector3{
			_mass * (halfSize.y * halfSize.y + halfSize.z * halfSize.z) / 3.0f,
			_mass* (halfSize.x * halfSize.x + halfSize.z * halfSize.z) / 3.0f,
			_mass * (halfSize.x * halfSize.x + halfSize.y * halfSize.y) / 3.0f
		};
		_outRotation = _box.rotation;
	}

	void ComputeInertia(const Capsule& _capsule, float _mass, Vector3& _outInertia, Quaternion& _outRotation)
	{
		// 円柱と両端の半球二つ(実質球1)に分け 体積の割合で質量を分ける
		const Vector3 axis{ _capsule.endPos - _capsule.startPos };
		const float height{ axis.Length() };
		const float radius{ _capsule.radius };
		const float cylinderVolume{ Math::PI * radius * radius * height };
		const float sphereVolume{ 4.0f / 3.0f * Math::PI * radius * radius * radius };
		const float cylinderMass{ _mass * cylinderVolume / (cylinderVolume + sphereVolume) };
		const float sphereMass{ _mass - cylinderMass };

		// 軸の周り : 円柱は(1/2)mr^2 球は(2/5)mr^2
		const float axisInertia{ 0.5f * cylinderMass * radius * radius + 0.4f * sphereMass * radius * radius };
		// 軸に垂直な向き : 円柱はm(h^2/12 + r^2/4)半球二つは中心から離れている分が足される
		const float sideInertia{ cylinderMass * (height * height / 12.0f + radius * radius / 4) + sphereMass * (0.4f * radius * radius + height * height / 4.0f + 0.375f * height * radius) };
		// 主軸のYをカプセルの軸へ合わせる(長さが0なら球なので回さない)
		_outInertia = Vector3{ sideInertia, axisInertia, sideInertia };
		_outRotation = height > Math::EPSILON ? Quaternion::FromToRotation(Vector3::Up, axis / height) : Quaternion::Identity;
	}

	// 三角形と高さの格子はStatic専用なので慣性を持たない
	void ComputeInertia(const TriangleMeshShape& _sphere, float _mass, Vector3& _outInertia, Quaternion& _outRotation)
	{
		_outInertia = Vector3::Zero;
		_outRotation = Quaternion::Identity;
	}

	void ComputeInertia(const HeightFieldShape& _sphere, float _mass, Vector3& _outInertia, Quaternion& _outRotation)
	{
		_outInertia = Vector3::Zero;
		_outRotation = Quaternion::Identity;
	}
}

bool PhysicsValidation::IsFinite(const Vector3& _value)
{
	return std::isfinite(_value.x) && std::isfinite(_value.y) && std::isfinite(_value.z);
}

bool PhysicsValidation::IsValidRotation(const Quaternion& _rotation)
{
	const bool isValidVector{ std::isfinite(_rotation.x) && std::isfinite(_rotation.y) && std::isfinite(_rotation.z) && std::isfinite(_rotation.w) }; // 4成分部分の有限値確認
	const bool isValidLength{ std::abs(_rotation.LengthSquared() - 1.0f) <= Math::EPSILON }; // 長さが1か確認
	return isValidVector && isValidLength;
}

bool PhysicsValidation::IsValidDesc(const BodyDesc& _desc)
{
	// 入力された形状のIsValid関数を呼び出すvisit
	const bool isValidShape{ std::visit([](const auto& _shape) { return _shape.IsValid(); }, _desc.shapeData) };
	if (!isValidShape) return false;

	if (!IsFinite(_desc.position) || !IsValidRotation(_desc.rotation)) return false;
	if (!IsFinite(_desc.velocity) || !IsFinite(_desc.angularVelocity)) return false;
	if (!std::isfinite(_desc.friction) || _desc.friction < 0.0f) return  false; // 摩擦は0未満になってはならない

	// 逆数を取るので質量は正の値だけ
	const bool isDynamic{ _desc.motionType == MotionType::Dynamic };
	if (isDynamic && !(std::isfinite(_desc.mass) && _desc.mass > 0.0f)) return false;
	return true;
}

BodyData PhysicsValidation::MakeBodyData(const BodyDesc& _desc)
{
	const bool isStatic{ _desc.motionType == MotionType::Static };
	const bool isDynamic{ _desc.motionType == MotionType::Dynamic };
	BodyData data{};
	data.shape = _desc.shapeData;
	data.position = _desc.position;
	data.rotation = _desc.rotation;
	data.velocity = isStatic ? Vector3::Zero : _desc.velocity; // Staticは速度を持たない
	data.massInverse = isDynamic ? 1.0f / _desc.mass : 0.0f; // 0は力では動かないことを表す
	data.friction = _desc.friction;
	data.motionType = _desc.motionType;
	data.isTrigger = _desc.isTrigger;
	data.isGravityEnabled = _desc.isGravityEnabled;
	data.layer = _desc.layer;
	data.collisionMask = _desc.collisionMask;
	data.userData = _desc.userData;

	// Staticと回らないBodyは角速度を持たない
	const bool canRotate{ !isStatic && _desc.isRotationEnabled };
	data.angularVelocity = canRotate ? _desc.angularVelocity : Vector3::Zero;

	// 回るDynamicだけ慣性を持つ(逆数で持つ 0は接触で回らないことを表す)
	if (isDynamic && _desc.isRotationEnabled)
	{
		Vector3 inertia{ Vector3::Zero };
		std::visit([&_desc, &inertia, &data](const auto& _shape) { ComputeInertia(_shape, _desc.mass, inertia, data.inertiaRotation); }, _desc.shapeData);
		data.inertiaInverse = Vector3{
			inertia.x > Math::EPSILON ? 1.0f / inertia.x : 0.0f,
			inertia.y > Math::EPSILON ? 1.0f / inertia.y : 0.0f,
			inertia.z > Math::EPSILON ? 1.0f / inertia.z : 0.0f };
	}

	return data;
}
