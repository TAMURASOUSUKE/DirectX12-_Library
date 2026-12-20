#pragma once
#include <cstdint>
#include <functional>
#include <vector>
#include "../Math/TSMath.h"
#include "../Core/Handle/NavMeshHandle.h"
#include "../Core/Handle/NavAirHandle.h"
#include "../Core/Handle/NavMoverHandle.h"

// 経路探索の機能でユーザーに公開する型

// 歩く側の体の種類 種類ごとに歩ける面を1つ作る
struct NavAgentDesc
{
	float radius{ 0.5f }; // 体の半径
	float height{ 2.0f }; // 体の高さ
	float stepHeight{ 0.4f }; // 登れる段の高さ(CharacterMoveSettingのstepHeightと同じ値にする)
	float slopeLimit{ 45.0f * Math::DEG_TO_RAD }; // 登れる坂の角度の上限(ラジアン CharacterMoveSettingのslopeLimitと同じ値にする)
};

// 飛ぶ側の体の種類と飛べる範囲 種類ごとに飛べる空間を1つ作る
struct NavAirDesc
{
	Vector3 boundsMin{ Vector3::Zero }; // 飛べる範囲の小さい側の角
	Vector3 boundsMax{ Vector3::Zero }; // 飛べる範囲の大きい側の角(Yが上空の上限)
	float radius{ 1.0f }; // 体の半径
	float cellSize{ 2.0f }; // 一番細かいマスの1辺
};

// 歩ける面を作る元になる地形の三角形
struct NavGeometry
{
	std::vector<Vector3> vertices{}; // ワールド空間の頂点
	std::vector<std::uint32_t> indices{}; // 3つで三角形1枚になる頂点の番号
};

// 探した経路
struct NavPath
{
	std::vector<Vector3> points{}; // 始点から順に曲がり角を並べた点
	bool isReached{ false }; // 目的地まで続いているか(falseなら行ける所で一番近い点まで)
};

// 確認の表示に使う線
struct NavLine
{
	Vector3 start{ Vector3::Zero }; // 始点
	Vector3 end{ Vector3::Zero }; // 終点
};

// 地上と空をつなぐ離着陸の点
struct NavLink
{
	Vector3 ground{ Vector3::Zero }; // 歩ける面の上の点
	Vector3 air{ Vector3::Zero }; // その真上で一番低い空いている点
};

// 位置取りの条件 中心から決めた距離の輪の上に候補を並べて一番よい点を選ぶ
struct NavPositionDesc
{
	Vector3 center{ Vector3::Zero }; // 囲む相手の位置
	Vector3 from{ Vector3::Zero }; // 今いる位置
	float minDistance{ 3.0f }; // 中心から離す距離の下限
	float maxDistance{ 10.0f }; // 中心から離す距離の上限
	float idealDistance{ 6.0f }; // 一番よい距離
	float minHeight{ 0.0f }; // 空で探す時の中心からの高さの下限
	float maxHeight{ 10.0f }; // 空で探す時の中心からの高さの上限
	float idealWeight{ 1.0f }; // 一番よい距離からのずれを嫌う強さ
	float travelWeight{ 0.5f }; // 今いる位置からの遠さを嫌う強さ
	int ringCount{ 3 }; // 輪の数
	int angleCount{ 16 }; // 1つの輪に並べる候補の数
	int layerCount{ 3 }; // 空で探す時の高さの段の数
};

// 候補を使ってよいかをゲームが決める関数(見通しのRaycastなど)
using NavPositionTest = std::function<bool(const Vector3&)>;

// 目的地までの移動のしかた
enum class NavMoveMode
{
	Walk, // 歩いて着く(飛んでいるなら近くに降りてから歩く)
	Fly, // 飛んで着く(歩いているなら離陸してから飛ぶ)
};

// 移動の今の段階
enum class NavMoverLeg
{
	Walk, // 歩いている
	TakeOff, // 離陸の点から真上へ上がっている
	Fly, // 飛んでいる
	Land, // 着地の点へ真下に降りている
};

// 移動の結果
enum class NavMoverStatus
{
	Idle, // 目的地が無い
	Moving, // 経路を待っているか進んでいる
	Arrived, // 目的地に着いた
	Blocked, // 目的地まで続く経路が無い(行ける所で一番近い点で止まる)
};

// 経路に沿って動く体の設定
struct NavMoverDesc
{
	NavMeshHandle navMesh{}; // 歩く時に使う面(歩かないなら無効のまま)
	NavAirHandle airSpace{}; // 飛ぶ時に使う空間(飛ばないなら無効のまま)
	float radius{ 0.5f }; // 体の半径
	float height{ 2.0f }; // 体の高さ
	float walkSpeed{ 4.0f }; // 歩く速さ
	float flySpeed{ 12.0f }; // 飛ぶ速さ
	float acceleration{ 20.0f }; // 1秒で変えられる速さ
	float arriveDistance{ 0.5f }; // 着いたとみなす目的地までの距離
	float replanDistance{ 2.0f }; // 目的地がこれだけ動いたら経路を探し直す
	bool isFlying{ false }; // 始めから飛んでいるか
};

// 順に回る点1つ分(巡回の道筋に使う)
struct NavWaypoint
{
	Vector3 position{ Vector3::Zero }; // 足元の位置
	float waitTime{ 0.0f }; // 着いてから次の点へ向かうまで待つ秒数
	NavMoveMode mode{ NavMoveMode::Walk }; // この点までの移動のしかた
};

// 避ける相手(Playerのように相手からは避けてくれない物)
struct NavObstacle
{
	Vector3 position{ Vector3::Zero }; // 足元の位置
	Vector3 velocity{ Vector3::Zero }; // 速度
	float radius{ 0.5f }; // 半径
	float height{ 2.0f }; // 高さ
};

// 動く体の今の状態
struct NavMoverState
{
	Vector3 velocity{ Vector3::Zero }; // ゲームが次に体を動かす速度
	NavMoverLeg leg{ NavMoverLeg::Walk }; // 今の段階
	NavMoverStatus status{ NavMoverStatus::Idle }; // 結果
	int waypoint{ -1 }; // 巡回で向かっている点の番号(巡回していないか回り終えたなら-1)
};
