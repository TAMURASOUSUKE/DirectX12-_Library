#pragma once
#include <cstddef>
#include <vector>
#include "../Math/Vector/Vector3.h"
#include "PhysicsType.h"
#include "../Math/Quaternion/Quaternion.h"

// ユーザーに公開しない物理の型などを定義する

// Body一個分のデータ
struct BodyData
{
	Shape shape{}; // 形状データ(中の位置はpositionからの相対)
	Vector3 position{ Vector3::Zero }; // 今の位置
	Quaternion rotation{ Quaternion::Identity }; // 今の回転
	Vector3 velocity{ Vector3::Zero }; // 現在の速度
	Vector3 angularVelocity{ Vector3::Zero }; // 現在の角速度
	Vector3 inertiaInverse{ Vector3::Zero }; // 主軸ごとの慣性の逆数(回らないBodyは0)
	Quaternion inertiaRotation{ Quaternion::Identity }; // 主軸の向き(Bodyのローカル)
	float massInverse{ 0.0f }; // 質量の逆数(StaticとKinematicは0)
	float friction{ 0.0f }; // 摩擦
	MotionType motionType{ MotionType::Static }; // 動かし方
	bool isTrigger{ false }; // トリガーか
	bool isGravityEnabled{ true }; // 重力を使うか
	std::uint32_t layer{ 1u << 0 }; // 自分のレイヤー
	std::uint32_t collisionMask{ 0xFFFFFFFF }; // 判定を行う相手のレイヤー
	std::uint64_t userData{ 0 }; // ユーザーが定義する値
	float restTime{ 0.0f }; // 止まっているとみなせる速さが続いている時間(秒)
	int sleepIsland{ -1 }; // 一緒に眠ったかたまりの番号(眠っていなければ-1)
	bool isSleeping{ false }; // 眠っているか(眠るのはDynamicだけ)
};

// Body一つ分のスロット
struct BodySlot
{
	BodyData data{}; // 実データ
	std::uint32_t generation{ 0 }; // 世代
	bool isAlive{ false }; // 生存フラグ
};

// Bodyを囲む軸に沿った箱
struct BodyBounds
{
	Vector3 min{ Vector3::Zero }; // 最小の角
	Vector3 max{ Vector3::Zero }; // 最大の角
};

// 三角形の集まり一つ分のデータ
struct TriangleMeshData
{
	std::vector<Triangle> triangles{}; // Bodyのローカル空間の三角形
	BodyBounds localBounds{}; // 全部の頂点を囲むローカルの箱(絞り込みで使う)
};

// 三角形の集まり一つ分のスロット
struct TriangleMeshSlot
{
	TriangleMeshData data{}; // 実データ
	std::uint32_t generation{ 0 }; // 世代
	bool isAlive{ false }; // 生存フラグ
};

// Shapeの並びの中のHeightFieldShapeの番号(shape.index()と比べる)
constexpr std::size_t HEIGHT_FIELD_SHAPE_INDEX{ 4 };

// 高さの格子一つ分のデータ(格子の角がローカルの原点 XとZの正の向きへ並ぶ)
struct HeightFieldData
{
	int countX{ 0 }; // X方向の点の数
	int countZ{ 0 }; // Z方向の点の数
	float cellSize{ 0.0f }; // 升の一辺の長さ
	BodyBounds localBounds{}; // 格子全体を囲むローカルの箱(絞り込みで使う)
	std::vector<float> heights{}; // 高さの並び heights[z * countX + x]
};

// 高さの格子一つ分のスロット
struct HeightFieldSlot
{
	HeightFieldData data{}; // 実データ
	std::uint32_t generation{ 0 }; // 世代
	bool isAlive{ false }; // 生存フラグ
};

// 接触1つ分の解決用データ(contactsと同じ並びで持つ)
struct ContactSolveData
{
	int indexA{ 0 }; // slotsの中のAの番号
	int indexB{ 0 }; // slotsの中のBの番号
	Vector3 tangent1{ Vector3::Zero }; // 法線に垂直な向き1(摩擦をかける向き)
	Vector3 tangent2{ Vector3::Zero }; // 法線に垂直な向き2
	Vector3 armA{ Vector3::Zero }; // Aの中心から接触点までの腕
	Vector3 armB{ Vector3::Zero }; // Bの中心から接触点までの腕
	Vector3 normalTurnA{ Vector3::Zero }; // 法線の向きへ力積1を与えた時のAの角速度の変化
	Vector3 normalTurnB{ Vector3::Zero }; // 法線の向きへ力積1を与えた時のBの角速度の変化
	Vector3 tangentTurnA1{ Vector3::Zero }; // 向き1へ力積1を与えた時のAの角速度の変化
	Vector3 tangentTurnB1{ Vector3::Zero }; // 向き1へ力積1を与えた時のBの角速度の変化
	Vector3 tangentTurnA2{ Vector3::Zero }; // 向き2へ力積1を与えた時のAの角速度の変化
	Vector3 tangentTurnB2{ Vector3::Zero }; // 向き2へ力積1を与えた時のBの角速度の変化
	float normalInverseMass{ 0.0f }; // 法線の向きの動きやすさ(質量の逆数と回転の分の合計)
	float tangentInverseMass1{ 0.0f }; // 向き1の動きやすさ
	float tangentInverseMass2{ 0.0f }; // 向き2の動きやすさ
	float normalImpulse{ 0.0f }; // 法線の向きに与えた力積の合計
	float tangentImpulse1{ 0.0f }; // 向き1に与えた摩擦の力積の合計
	float tangentImpulse2{ 0.0f }; // 向き2に与えた摩擦の力積の合計
	float inverseMassSum{ 0.0f }; // 2つの質量の逆数の合計
	float friction{ 0.0f }; // この組の摩擦の強さ
	bool isSolved{ false }; // 押し戻す組か(トリガーはfalse) 
};

// 触れている組一つ分(前のStepと比べるために持つ)
struct ContactPair
{
	int indexA{ 0 }; // slotsの中のAの番号
	int indexB{ 0 }; // slotsの中のBの番号
	std::uint32_t generationA{ 0 }; // Aの世代
	std::uint32_t generationB{ 0 }; // Bの世代
	std::uint64_t userDataA{ 0 }; // AのuserData
	std::uint64_t userDataB{ 0 }; // BのuserData
};

// 絞り込みで並べ替える一つ分
struct BroadPhaseEntry
{
	std::uint32_t mortonCode{ 0 }; // 箱の中心から作ったMorton番号
	int bodyIndex{ 0 }; // slotsの中の番号
	BodyBounds bounds{}; // Bodyを囲む箱
};

// 絞り込みを行うnodeの一つ分
struct BroadPhaseNode
{
	BodyBounds bounds{}; // この節より下の全部を囲む箱
	int left{ -1 }; // 左の子の番号(葉は-1)
	int right{ -1 }; // 右の子の番号(葉は-1)
	int entryIndex{ -1 }; // 葉が指すBroadPhaseTreeのentriesの番号(葉でなければ-1)
};

// 探索木一つ分
struct BroadPhaseTree
{
	std::vector<BroadPhaseEntry> entries{}; // 木に入っているBodyの一覧(Morton番号順)
	std::vector<BroadPhaseNode> nodes{}; // この木に入っているNode(0がRoot)
};

// 絞り込みで見つけた細かく調べる組一つ分
struct BroadPhasePair
{
	int indexA{ 0 }; // slotsの中の小さいほうの番号
	int indexB{ 0 }; // slotsの中の大きいほうの番号
};
