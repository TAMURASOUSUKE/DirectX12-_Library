#pragma once

class BehaviorTreeSystem;

// AIに関するユーザーに公開しない内部関数を定義する
namespace AIInternal {
	// 初期化
	void Initialize();
	// 終了処理
	void Finish();

	// 開発用の画面へ渡すために実体を返す
	BehaviorTreeSystem& GetBehaviorTreeSystem();
}
