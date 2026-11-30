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
