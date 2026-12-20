#pragma once
#include <cstdint>
#include <vector>
#include "../Math/TSMath.h"
#include "../Core/Handle/NavMeshHandle.h"
#include "../Core/Handle/NavAirHandle.h"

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
