#pragma once
#include <d3d12.h>
#include <string>
#include "../Math/Vector/Vector2Int.h"

// DebugUIの内部で使う型

// Windowの並びで切り取る端
enum class DebugUISide
{
	Left, // 左の端
	Top, // 上の端
};

// 最初の並びのWindow1つ分
struct DebugUIWindowArea
{
	std::string windowName{}; // Windowの名前
	DebugUISide side{ DebugUISide::Left }; // どの端を切り取るか 最後のWindowでは使わない
	float ratio{ 0.5f }; // 残りの大きさから切り取る割合 最後のWindowでは使わない
};

// 画像つきの選択肢1つ分 何の画像かは渡す側だけが知っている
struct DebugUIImageItem
{
	std::string name{}; // 選択肢の名前
	D3D12_GPU_DESCRIPTOR_HANDLE srv{}; // 画像のSRV 持ち主は渡す側で ここでは番地だけを借りる 0なら枠だけを出す
	Vector2Int size{}; // 画像の大きさ(ピクセル) 縦横比を保つために使う
};
