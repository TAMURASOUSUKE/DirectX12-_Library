#pragma once
#include <string>
#include "../../Core/Handle/VFXEffectHandle.h"

// 演出を編集する画面の内部で使う型

// 画面で押された操作
enum class VFXEditCommandKind
{
	None,
	CreateEffect, // 空の演出を作る
	DuplicateEffect, // 演出を丸ごと増やす
	DeleteEffect, // 演出を保存したファイルごと消す
	SaveEffect, // 演出を保存する
	AddLayer, // 層を足す
	DuplicateLayer, // 層を増やす
	RemoveLayer, // 層を消す
	MoveLayer, // 層を動かす
};

// 画面で押された操作1つ分
struct VFXEditCommand
{
	VFXEditCommandKind kind{ VFXEditCommandKind::None }; // 操作の種類
	VFXEffectHandle effect{}; // 対象の演出
	int layerID{ 0 }; // 対象の層
	int targetID{ 0 }; // 層を動かす先にある層
	std::string text{}; // 新しい演出の名前か足す層の種類
};

// 見本の後ろの明るさ1つ分
struct VFXPreviewBackground
{
	const char* name{ nullptr }; // 画面に出す名前
	float brightness{ 0.0f }; // rgbに入れる値 HDRの範囲を収める前の明るさ
	bool isFilled{ false }; // 塗るか falseならゲームの画面のまま
};

// 選んでいる物 HierarchyとInspectorとPreviewが同じ物を見る
struct VFXSelection
{
	VFXEffectHandle effect{}; // 選んでいる演出
	int layerID{ 0 }; // 選んでいる層 0なら演出そのもの
};
