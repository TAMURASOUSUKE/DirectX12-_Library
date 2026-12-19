#pragma once
#include "../Param/ParamSystem.h"

// 値の調整機能のユーザーに公開しない部分を作成する
namespace ParamInternal
{
	// フレームの最初の処理 書き換えられたファイルを読み直す
	void BeginFrame(float _deltaTime);
	// 開発用の画面へ渡すために実体を返す
	ParamSystem& GetSystem();
}
