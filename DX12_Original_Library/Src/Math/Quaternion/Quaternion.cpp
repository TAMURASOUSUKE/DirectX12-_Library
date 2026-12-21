#include <cmath>
#include <algorithm>
#include "../MathConstant.h"
#include "Quaternion.h"

// 定数
const Quaternion Quaternion::Identity{ 0.0f, 0.0f, 0.0f, 1.0f };

// 軸と角度から生成する
Quaternion Quaternion::FromAxisAngle(const Vector3& _axis, float _radians)
{
	Vector3 axis{ Vector3::Normalized(_axis) }; // 軸の正規化

	float halfAngle{ _radians / 2.0f }; // 半角

	// sinとcosのキャッシュ
	float s{ std::sinf(halfAngle) };
	float c{ std::cosf(halfAngle) };

	// 実部にはcos(θ/2)虚部にはsin(θ/2)
	Quaternion result
	{
		axis.x * s,
		axis.y * s,
		axis.z * s,
		c
	};
	result.Normalize();
	return result;
}

// オイラー角から生成する
Quaternion Quaternion::FromEuler(const float _pitch, const float _yaw, const float _roll)
{
	Quaternion qx{ FromAxisAngle(Vector3::Right, _pitch) };
	Quaternion qy{ FromAxisAngle(Vector3::Up, _yaw) };
	Quaternion qz{ FromAxisAngle(Vector3::Forward, _roll) };

	// Unityと同じ基準でYXZ順序を採用。
	// pitch±90°でジンバルロックがかかるが実行中に向くのは稀かつそもそも内部でFromEuler関数を使うことが稀なため
	// この方法を採用
	Quaternion result{ qy * qx * qz };
	result.Normalize();
	return result;
}

Quaternion Quaternion::FromEuler(const Vector3& _rotation)
{
	return FromEuler(_rotation.x, _rotation.y, _rotation.z);
}

Quaternion Quaternion::FromToRotation(const Vector3& _from, const Vector3& _to)
{
	// ゼロベクトルには方向がないのでIdentityを返す
	if (_from.LengthSquared() <= Math::EPSILON * Math::EPSILON || _to.LengthSquared() <= Math::EPSILON * Math::EPSILON) return Quaternion::Identity;

	// 正規化
	const Vector3 from{ Vector3::Normalized(_from) };
	const Vector3 to{ Vector3::Normalized(_to) };

	// 浮動小数点誤差でacosの定義域を超えないようにする
	const float dot{ std::clamp(Vector3::Dot(from, to), -1.0f, 1.0f) };

	// ほぼ同じ方向なら回転は必要ない
	if (dot >= 1.0f - Math::EPSILON) return Quaternion::Identity;

	// ほぼ真逆なら外積が0になって回転軸を作れない
	if (dot <= -1.0f + Math::EPSILON)
	{
		// Fromと並行ではない軸を作って垂直な回転軸を作る
		Vector3 axis{ Vector3::Cross(from, Vector3::Right) };
		// FromがRightと並行だった場合は別の方向を使う
		if (axis.LengthSquared() <= Math::EPSILON * Math::EPSILON) axis = Vector3::Cross(from, Vector3::Forward);

		axis.Normalize();

		// 真逆なので180度回転させる
		return Quaternion::FromAxisAngle(axis, Math::PI);
	}

	// 通常の場合は外積から回転軸を求める
	Vector3 rotationAxis{ Vector3::Cross(from, to) };
	rotationAxis.Normalize();
	const float angle{ std::acosf(dot)};
	return Quaternion::FromAxisAngle(rotationAxis, angle);
}

// 補完
Quaternion Quaternion::Slerp(const Quaternion& _from, const Quaternion& _to, float _t)
{
	_t = std::clamp(_t, 0.0f, 1.0f);

	Quaternion from{ Normalized(_from) };
	Quaternion to{ Normalized(_to) };

	float dot{ Dot(from, to) };

	if (dot < 0.0f)
	{
		to.x = -to.x;
		to.y = -to.y;
		to.z = -to.z;
		to.w = -to.w;
		dot = -dot;
	}

	constexpr float DOT_THRESHOLD = 0.9995f;
	if (dot > DOT_THRESHOLD)
	{
		Quaternion result
		{
			from.x + (to.x - from.x) * _t,
			from.y + (to.y - from.y) * _t,
			from.z + (to.z - from.z) * _t,
			from.w + (to.w - from.w) * _t
		};
		result.Normalize();
		return result;
	}

	float theta0{ std::acosf(std::clamp(dot, -1.0f, 1.0f)) };
	float theta{ theta0 * _t };

	float sinTheta{ std::sinf(theta) };
	float sinTheta0{ std::sinf(theta0) };

	float s0{ std::cosf(theta) - dot * sinTheta / sinTheta0 };
	float s1{ sinTheta / sinTheta0 };

	Quaternion result
	{
		from.x * s0 + to.x * s1,
		from.y * s0 + to.y * s1,
		from.z * s0 + to.z * s1,
		from.w * s0 + to.w * s1
	};

	result.Normalize();
	return result;
}

// 正規化
Quaternion Quaternion::Normalized(Quaternion _quaternion)
{
	_quaternion.Normalize();
	return _quaternion;
}

Quaternion Quaternion::FromRotationMatrix(const Mat4x4& _matrix)
{
	// 行列の上の3行は変換後のX軸 Y軸 Z軸で 拡縮が入るとその長さが倍率になる
	// 長さで割って長さ1の軸に戻すと回転だけが残る
	const float lengthX{ _matrix.rows[0].ToVec3().Length() };
	const float lengthY{ _matrix.rows[1].ToVec3().Length() };
	const float lengthZ{ _matrix.rows[2].ToVec3().Length() };

	// 拡縮が0の軸は向きを持たないので回転を決められない
	if (lengthX <= Math::EPSILON || lengthY <= Math::EPSILON || lengthZ <= Math::EPSILON) return Quaternion::Identity;

	const Vector3 axisX{ _matrix.rows[0].ToVec3() / lengthX };
	const Vector3 axisY{ _matrix.rows[1].ToVec3() / lengthY };
	const Vector3 axisZ{ _matrix.rows[2].ToVec3() / lengthZ };

	// ToMat4x4の式を逆にたどる 対角の和m00+m11+m22は4w^2-1になり 1+m00-m11-m22は4x^2になる yとzも同じ形
	// 4つの成分のうち一番大きい物を平方根で先に出し 残りは対角の外の和と差をその4倍で割って出す
	// 小さい成分から出すと0に近い数で割って誤差が大きくなるので一番大きい物を選ぶ
	const float trace{ axisX.x + axisY.y + axisZ.z };
	Quaternion result{};
	if (trace > 0.0f)
	{
		// wが一番大きい 対角の和が0より大きいのはw^2が0.25より大きい時で 回す角度が120度より小さい時になる
		const float s{ std::sqrtf(trace + 1.0f) * 2.0f }; // 4w
		result.w = 0.25f * s;
		result.x = (axisY.z - axisZ.y) / s;
		result.y = (axisZ.x - axisX.z) / s;
		result.z = (axisX.y - axisY.x) / s;
	}
	else if (axisX.x > axisY.y && axisX.x > axisZ.z)
	{
		// xが一番大きい 120度以上回っていて回す軸がX軸に一番近い
		const float s{ std::sqrtf(1.0f + axisX.x - axisY.y - axisZ.z) * 2.0f }; // 4x
		result.w = (axisY.z - axisZ.y) / s;
		result.x = 0.25f * s;
		result.y = (axisX.y + axisY.x) / s;
		result.z = (axisZ.x + axisX.z) / s;
	}
	else if (axisY.y > axisZ.z)
	{
		// yが一番大きい 120度以上回っていて回す軸がY軸に一番近い
		const float s{ std::sqrtf(1.0f - axisX.x + axisY.y - axisZ.z) * 2.0f }; // 4y
		result.w = (axisZ.x - axisX.z) / s;
		result.x = (axisX.y + axisY.x) / s;
		result.y = 0.25f * s;
		result.z = (axisY.z + axisZ.y) / s;
	}
	else
	{
		// zが一番大きい 120度以上回っていて回す軸がZ軸に一番近い
		const float s{ std::sqrtf(1.0f - axisX.x - axisY.y + axisZ.z) * 2.0f }; // 4z
		result.w = (axisX.y - axisY.x) / s;
		result.x = (axisZ.x + axisX.z) / s;
		result.y = (axisY.z + axisZ.y) / s;
		result.z = 0.25f * s;
	}

	// 軸の長さを割った時の誤差で長さが1から少しずれるので整える
	result.Normalize();
	return result;
}

// 内積
float Quaternion::Dot(const Quaternion& _a, const Quaternion& _b)
{
	return _a.x * _b.x + _a.y * _b.y + _a.z * _b.z + _a.w * _b.w;
}

bool Quaternion::IsFinite(const Quaternion& _quaternion)
{
	return std::isfinite(_quaternion.x) && std::isfinite(_quaternion.y) && std::isfinite(_quaternion.z) && std::isfinite(_quaternion.w);
}

// 長さ
float Quaternion::Length() const
{
	return std::sqrtf(x * x + y * y + z * z + w * w);
}

// 4x4行列の変換
Mat4x4 Quaternion::ToMat4x4() const
{
	Quaternion q{ Normalized((*this))};
	float xx{ q.x * q.x };
	float yy{ q.y * q.y };
	float zz{ q.z * q.z };
	float xy{ q.x * q.y };
	float xz{ q.x * q.z };
	float yz{ q.y * q.z };
	float wx{ q.w * q.x };
	float wy{ q.w * q.y };
	float wz{ q.w * q.z };

	return Mat4x4
	{
		Vector4{ 1.0f - 2.0f * (yy + zz), 2.0f * (xy + wz), 2.0f * (xz - wy), 0.0f },
		Vector4{ 2.0f * (xy - wz), 1.0f - 2.0f * (xx + zz), 2.0f * (yz + wx), 0.0f },
		Vector4{ 2.0f * (xz + wy), 2.0f * (yz - wx), 1.0f - 2.0f * (xx + yy), 0.0f },
		Vector4{ 0.0f, 0.0f,  0.0f, 1.0f }
	};
}

// ベクトルの回転
Vector3 Quaternion::RotateVector(const Vector3& _vec) const
{
	Quaternion q{ Normalized((*this)) };
	Quaternion vq{ _vec, 0.0f };
	// 虚部の符号を反転させて単位Quaternionの逆回転を作る
	Quaternion inv{ -q.x, -q.y, -q.z, q.w };

	Quaternion result{ q * vq * inv };
	return Vector3{ result.x, result.y, result.z };
}

// 長さの二乗
float Quaternion::LengthSquared() const
{
	return x * x + y * y + z * z + w * w;
}

// 自身を正規化する
void Quaternion::Normalize()
{
	float length{ Length() };

	if (length > Math::EPSILON)
	{
		x /= length;
		y /= length;
		z /= length;
		w /= length;
	}
}

Vector3 Quaternion::ToEuler() const
{
	// 回転行列のy行z列がpitchのsinに-を付けた値になる
	const float sinPitch{ std::clamp(2.0f * (w * x - y * z), -1.0f, 1.0f) };
	const float pitch{ std::asin(sinPitch) };

	// 真上か真下を向くとyawとrollが同じ軸になるのでrollを0にしてyawへまとめる
	if (std::abs(sinPitch) >= 1.0f - Math::EPSILON)
	{
		const float lockedYaw{ std::atan2(2.0f * (w * y - x * z), 1.0f - 2.0f * (y * y + z * z)) };
		return Vector3{ pitch, lockedYaw, 0.0f };
	}

	const float yaw{ std::atan2(2.0f * (w * y + x * z), 1.0f - 2.0f * (x * x + y * y)) };
	const float roll{ std::atan2(2.0f * (w * z + x * y), 1.0f - 2.0f * (x * x + z * z)) };
	return Vector3{ pitch, yaw, roll };
}

// operator
Quaternion Quaternion::operator *(const Quaternion& _other) const
{
	return Quaternion
	{
		w * _other.x + x * _other.w + y * _other.z - z * _other.y,
		w * _other.y - x * _other.z + y * _other.w + z * _other.x,
		w * _other.z + x * _other.y - y * _other.x + z * _other.w,
		w * _other.w - x * _other.x - y * _other.y - z * _other.z
	};
}

// 等価
bool Quaternion::operator ==(const Quaternion& _other) const
{
	return
	{
		std::abs(x - _other.x) < Math::EPSILON && std::abs(y - _other.y) < Math::EPSILON && std::abs(z - _other.z) < Math::EPSILON && std::abs(w - _other.w) < Math::EPSILON
	};
}

// 非等価
bool Quaternion::operator !=(const Quaternion& _other) const
{
	return !(*this == _other);
}
