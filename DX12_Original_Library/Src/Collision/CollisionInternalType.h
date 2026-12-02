#pragma once
#include "../Math/Vector/Vector3.h"

// ユーザーに提供しない提供しない構造体など

// 三角形の上の最近点がどこにあったか
enum class TriangleRegion
{
	VertexA, // 頂点A
	VertexB, // 頂点B
	VertexC, // 頂点C
	EdgeAB, // 辺AB
	EdgeBC, // 辺BC
	EdgeCA, // 辺CA
	Face, // 面
};

// 三角形の上の最近点とその場所
struct TriangleClosestPoint
{
	Vector3 point{ Vector3::Zero }; // 最近点
	TriangleRegion region{ TriangleRegion::Face }; // 最近点があった場所
};

// 2本の線分についてそれぞれの線分上にある最近点を保持する
struct SegmentPair
{
	// 1本目の線分上にある最近点
	Vector3 first{};
	// 2本目の線分上にある最近点
	Vector3 second{};
};

// 箱の面一つ分
struct BoxFace
{
	Vector3 center{ Vector3::Zero }; // 面の中心
	Vector3 normal{ Vector3::Zero }; // 外向きの法線
	Vector3 axisU{ Vector3::Zero }; // 面の中の軸1
	Vector3 axisV{ Vector3::Zero }; // 面の中の軸2
	float halfU{ 0.0f }; // 軸1の向きの半分の長さ
	float halfV{ 0.0f }; // 軸2の向きの半分の長さ
};
