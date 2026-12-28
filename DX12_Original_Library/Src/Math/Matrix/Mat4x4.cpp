#include <cmath>
#include "Mat4x4.h"

// 単位行列
const Mat4x4 Mat4x4::Identity
{
	Mat4x4
	{
		Vector4{1.0f, 0.0f, 0.0f, 0.0f},
		Vector4{0.0f, 1.0f, 0.0f, 0.0f},
		Vector4{0.0f, 0.0f, 1.0f, 0.0f},
		Vector4{0.0f, 0.0f, 0.0f, 1.0f},
	}
};

// 平行移動行列を作成する
Mat4x4 Mat4x4::MakeTranslation(const Vector3& _pos)
{
	Mat4x4 result{};
	result.rows[0].x = 1.0f, result.rows[0].y = 0.0f, result.rows[0].z = 0.0f, result.rows[0].w = 0.0f;
	result.rows[1].x = 0.0f, result.rows[1].y = 1.0f, result.rows[1].z = 0.0f, result.rows[1].w = 0.0f;
	result.rows[2].x = 0.0f, result.rows[2].y = 0.0f, result.rows[2].z = 1.0f, result.rows[2].w = 0.0f;
	result.rows[3].x = _pos.x, result.rows[3].y = _pos.y, result.rows[3].z = _pos.z, result.rows[3].w = 1.0f;

	return result;
}

// X軸回転行列
Mat4x4 Mat4x4::MakeRotationX(float _radians)
{
	float cosCache{ std::cosf(_radians) }; // cos用キャッシュ
	float sinCache{ std::sinf(_radians) }; // sin用キャッシュ

	Mat4x4 result
	{
		Vector4{1.0f, 0.0f, 0.0f, 0.0f},
		Vector4{0.0f, cosCache, sinCache, 0.0f},
		Vector4{0.0f, -sinCache, cosCache, 0.0f},
		Vector4{0.0f, 0.0f, 0.0f, 1.0f}
	};

	return result;
}

// Y軸回転行列
Mat4x4 Mat4x4::MakeRotationY(float _radians)
{
	float cosCache{ std::cosf(_radians) }; // cos用キャッシュ
	float sinCache{ std::sinf(_radians) }; // sin用キャッシュ

	Mat4x4 result
	{
		Vector4{cosCache, 0.0f, -sinCache, 0.0f},
		Vector4{0.0f, 1.0f, 0.0f, 0.0f},
		Vector4{sinCache, 0.0f, cosCache, 0.0f},
		Vector4{ 0.0f, 0.0f, 0.0f, 1.0f}
	};

	return result;
}

// Z軸回転行列
Mat4x4 Mat4x4::MakeRotationZ(float _radians)
{
	float cosCache{ std::cosf(_radians) }; // cos用キャッシュ
	float sinCache{ std::sinf(_radians) }; // sin用キャッシュ

	Mat4x4 result
	{
		Vector4{cosCache, sinCache, 0.0f, 0.0f},
		Vector4{-sinCache, cosCache, 0.0f, 0.0f},
		Vector4{0.0f, 0.0f, 1.0f, 0.0f},
		Vector4{0.0f, 0.0f, 0.0f, 1.0f}
	};

	return result;
}

// 拡縮行列
Mat4x4 Mat4x4::MakeScaling(const Vector3& _scale)
{
	Mat4x4 result{};
	result.rows[0].x = _scale.x, result.rows[0].y = 0.0f, result.rows[0].z = 0.0f, result.rows[0].w = 0.0f;
	result.rows[1].x = 0.0f, result.rows[1].y = _scale.y, result.rows[1].z = 0.0f, result.rows[1].w = 0.0f;
	result.rows[2].x = 0.0f, result.rows[2].y = 0.0f, result.rows[2].z = _scale.z, result.rows[2].w = 0.0f;
	result.rows[3].x = 0.0f, result.rows[3].y = 0.0f, result.rows[3].z = 0.0f, result.rows[3].w = 1.0f;

	return result;
}

// View行列
Mat4x4 Mat4x4::MakeLookAt(const Vector3& _eyePos, const Vector3& _targetPos, const Vector3& _up)
{
	// カメラの軸を求める
	Vector3 zAxis{ Vector3::Normalized(_targetPos - _eyePos) }; // カメラが見ている方向
	Vector3 xAxis{ Vector3::Normalized(Vector3::Cross(_up, zAxis)) }; // カメラの右方向
	Vector3 yAxis{ Vector3::Cross(zAxis, xAxis) }; // カメラの実際の上方向

	// 結果
	Mat4x4 result
	{
		Vector4{xAxis.x, yAxis.x, zAxis.x, 0.0f},
		Vector4{xAxis.y, yAxis.y, zAxis.y, 0.0f},
		Vector4{xAxis.z, yAxis.z, zAxis.z, 0.0f},
		Vector4{-Vector3::Dot(xAxis, _eyePos), -Vector3::Dot(yAxis, _eyePos), -Vector3::Dot(zAxis, _eyePos), 1.0f},
	};

	return result;
}

// 透視行列
Mat4x4 Mat4x4::MakePerspective(float _fovY, float _aspect, float _nearZ, float _farZ)
{
	float yScale{ 1.0f / std::tanf(_fovY / 2.0f) };
	float xScale{ yScale / _aspect };

	Mat4x4 result
	{
		Vector4{xScale, 0.0f, 0.0f, 0.0f},
		Vector4{0.0f, yScale, 0.0f, 0.0f},
		Vector4{0.0f, 0.0f, _farZ / (_farZ - _nearZ), 1.0f},
		Vector4{0.0f, 0.0f, -_nearZ*_farZ / (_farZ - _nearZ), 0.0f},
	};

	return result;
}

// 転置行列の作成
Mat4x4 Mat4x4::MakeTransposed(const Mat4x4& _other)
{
	Mat4x4 result
	{
		Vector4{_other.rows[0].x, _other.rows[1].x, _other.rows[2].x, _other.rows[3].x},
		Vector4{_other.rows[0].y, _other.rows[1].y, _other.rows[2].y, _other.rows[3].y},
		Vector4{_other.rows[0].z, _other.rows[1].z, _other.rows[2].z, _other.rows[3].z},
		Vector4{_other.rows[0].w, _other.rows[1].w, _other.rows[2].w, _other.rows[3].w}
	};

	return result;
}

// 正射影行列を作成
Mat4x4 Mat4x4::MakeOrthGraphic(float _width, float _height)
{
	// ピクセル座標からNDC座標に変換する行列
	Mat4x4 result
	{
		// X出力 = 入力 * (2 / _width) - 1
		// Y出力 = 入力 * -(2 / _height) + 1
		// スケール変換と移動を適用する
		Vector4{2.0f / _width, 0.0f, 0.0f, 0.0f},
		Vector4{0.0f, -(2.0f / _height), 0.0f, 0.0f},
		Vector4{0.0f, 0.0f, 1.0f, 0.0f},
		Vector4{-1.0f, 1.0f, 0.0f, 1.0f}
	};
	return result;
}

Mat4x4 Mat4x4::MakeOrthGraphic(float _width, float _height, float _nearZ, float _farZ)
{
	// NearからFarまでの奥行き幅(Z座標をDirectXの進度範囲の0-1にする)
	const float depthRange{ _farZ - _nearZ };

	Mat4x4 result
	{
		// Xを-width / 2 ~ width / 2から NDCの-1~+1へ
		Vector4{2.0f / _width, 0.0f, 0.0f, 0.0f},
		// Yを-height / 2 ~ height / 2から NDCの-1~+1へ(3D空間なのでY反転は行わない)
		Vector4{0.0f, 2.0f / _height, 0.0f, 0.0f},
		// ZをNear~Farから0-1へ縮小
		Vector4{0.0f, 0.0f, 1.0f / depthRange, 0.0f},
		// Nearの位置が深度0になるように移動する
		Vector4{0.0f, 0.0f, -_nearZ / depthRange, 1.0f}
	};
	return result;
}

Vector4 Mat4x4::Mul(const Vector4& _vec, const Mat4x4& _mat)
{
	Vector4 result{}; // 結果を返すためのベクトル

	result = _vec.x * _mat.rows[0]
		+ _vec.y * _mat.rows[1]
		+ _vec.z * _mat.rows[2]
		+ _vec.w * _mat.rows[3];

	return result;
}

// 位置に変換する
Vector3 Mat4x4::TransformPoint(const Vector3& _point) const
{
	Vector4 convert{Vector4::FromPosition(_point)}; // Vec4へ変換(w = 1)
	Vector4 mulTransformMat{ Mul(convert, (*this))}; // 行列変換
	return mulTransformMat.ToVec3(); // Vec3に戻す
}

// 方向変換
Vector3 Mat4x4::TransformDirection(const Vector3& _dir) const
{
	Vector4 convert{ Vector4::FromDirection(_dir) }; // Vec4へ変換(w = 0)
	Vector4 mulTransformMat{ Mul(convert, (*this))}; // 行列変換
	return mulTransformMat.ToVec3(); // Vec3に戻す
}

Mat4x4 Mat4x4::MakeAffineInverse() const
{
	const Vector3 a{ rows[0].ToVec3()}; // 変換後のX軸の向きと長さ
	const Vector3 b{ rows[1].ToVec3() }; // 変換後のY軸の向きと長さ
	const Vector3 c{ rows[2].ToVec3() }; // 変換後のZ軸の向きと長さ
	const Vector3 t{ rows[3].ToVec3() }; // 移動

	// それぞれ外積を出す
	const Vector3 cCrossa{ Vector3::Cross(c, a) };
	const Vector3 bCrossc{ Vector3::Cross(b, c) };
	const Vector3 aCrossb{ Vector3::Cross(a, b) };

	// 行列式を出す
	const float det{ Vector3::Dot(a, bCrossc) };
	if (std::abs(det) <= Math::EPSILON) return Identity;

	// 外積を行列式の値で割って列を出す
	Vector4 column0{ bCrossc / det };
	Vector4 column1{ cCrossa / det };
	Vector4 column2{ aCrossb / det };

	// 平行移動は元の4行目を-にして対応列と内積を取ることで出す
	return Mat4x4
	{
		Vector4{column0.x, column1.x, column2.x, 0},
		Vector4{column0.y, column1.y, column2.y, 0},
		Vector4{column0.z, column1.z, column2.z, 0},
		Vector4{Vector3::Dot(-t, column0.ToVec3()), Vector3::Dot(-t, column1.ToVec3()), Vector3::Dot(-t, column2.ToVec3()), 1},
	};
}

// 透視投影行列の逆行列を作成
Mat4x4 Mat4x4::MakePerspectiveInverse() const
{
	const float depthScale{ rows[2].z }; // 深度に掛かっている倍率
	const float depthOffset{ rows[3].z }; // 深度に足されている値

	return Mat4x4
	{
		Vector4{1.0f / rows[0].x, 0.0f, 0.0f, 0.0f},
		Vector4{0.0f, 1.0f / rows[1].y, 0.0f, 0.0f},
		Vector4{0.0f, 0.0f, 0.0f, 1.0f / depthOffset},
		Vector4{0.0f, 0.0f, 1.0f, -depthScale / depthOffset},
	};
}

// 行列同士の乗算
Mat4x4 Mat4x4::operator *(const Mat4x4& _other) const
{
	Mat4x4 result{};

	for (int i = 0; i < Math::MATRIX_SIZE; i++)
	{
		result.rows[i] =
			  rows[i].x * _other.rows[0]
			+ rows[i].y * _other.rows[1]
			+ rows[i].z * _other.rows[2]
			+ rows[i].w * _other.rows[3];
	}

	return result;
}

