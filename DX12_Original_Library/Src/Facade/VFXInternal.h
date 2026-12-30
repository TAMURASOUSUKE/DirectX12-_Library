#pragma once
#include "../Math/Vector/Vector4.h"

class ParamSystem;
class VFXEditor;
class VFXPlaySystem;

// 演出に関するユーザーに公開しない部分を作成する
namespace VFXInternal
{
	// 初期化 描画機能の初期化の後に呼ぶ 他のFacadeの実体はTSLibが仲介して渡す
	bool Initialize(VFXPlaySystem& _playSystem, ParamSystem& _paramSystem);
	// フレームの最後の処理 再生中の演出を進めて描画とComputeへ登録する 転送とComputeの記録より前に呼ぶ
	void EndFrame(float _deltaTime, float _unscaledDeltaTime);
	// 終了処理 描画機能と値の調整の終了より前に呼ぶ
	void Finish();
	// 開発用の画面へ渡すために編集の画面の実体を返す
	VFXEditor& GetEditor();
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	// 見本の後ろを塗る色を返す aが0なら塗らない 描くのは描画機能なのでTSLibが仲介して渡す
	Vector4 GetPreviewBackground();
#endif
}
