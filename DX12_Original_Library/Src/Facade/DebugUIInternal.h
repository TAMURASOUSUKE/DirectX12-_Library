#pragma once
#include <windows.h>

class ParamSystem;
class BehaviorTreeSystem;
class FrameDebugProfiler;
class RenderDebugSystem;
class ShaderReloadSystem;
class VFXEditor;
enum class RenderPath;

// 開発用の画面のユーザーに提供しない部分を作成する
namespace DebugUIInternal
{
	// 初期化 描画機能の初期化の後に呼ぶ
	bool Initialize(HWND _hwnd);
	// 終了処理 GPUの待機の後に呼ぶ
	void Finish();
	// フレームの最初の処理 入力の更新より前に呼ぶ
	void BeginFrame(bool _isCursorLocked, const Vector2Int& _clientSize);
	// 値の調整用のWindowを出す BeginFrameの後に呼ぶ
	void DrawParam(ParamSystem& _paramSystem);
	// ログのWindowを出す BeginFrameの後に呼ぶ
	void DrawLog();
	// 木とBBのWindowを出す BeginFrameの後に呼ぶ
	void DrawBehaviorTree(BehaviorTreeSystem& _behaviorTreeSystem);
	// 計測を見るWindowを出す BeginFrameの後に呼ぶ
	void DrawProfiler(FrameDebugProfiler& _profiler);
	// 描画の途中の画像を見るWindowを出す BeginFrameの後に呼ぶ 照らし方が選び直されたら_renderPathを書き換えてtrue
	bool DrawRenderDebug(RenderDebugSystem& _renderDebugSystem, const Vector2Int& _screenSize, RenderPath& _renderPath);
	// 演出を編集する画面を出す BeginFrameの後に呼ぶ
	void DrawVFX(VFXEditor& _editor);
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	// 見張っているShaderのWindowを出す BeginFrameの後に呼ぶ
	void DrawShaderReload(ShaderReloadSystem& _shaderReloadSystem);
#endif
	// 溜めた窓を描く
	void Render();
	// ウィンドウのメッセージを渡す 処理し終えたらtrue
	bool HandleMessage(HWND _hwnd, UINT _msg, WPARAM _wp, LPARAM _lp);
	// 開発用の画面がマウスを使っているか
	bool IsMouseCaptured();
	// 開発用の画面がキーボードを使っているか
	bool IsKeyboardCaptured();
	// ゲームの最後の描き先 空ならバックバッファへ描く
	D3D12_CPU_DESCRIPTOR_HANDLE GetGameViewRTV();
	// ゲームの絵を貼った左上の位置
	Vector2Int GetGameViewPosition();
	// ゲームの絵を貼った大きさ 使わない時は0
	Vector2Int GetGameViewSize();
}
