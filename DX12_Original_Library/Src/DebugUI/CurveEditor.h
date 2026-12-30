#pragma once
#include <string>
#include "../Math/Curve/Curve.h"
#include "../Math/TSMath.h"
#include "CurveEditorInternalType.h"
#include "CurveHistory.h"
#include "CurveView.h"

// カーブの小さな欄と それを押すと開く編集の窓を受け持つクラス
// 編集中のカーブが消えたり動いたりしても安全なように 中身は欄が出たその呼び出しの間だけ触る
class CurveEditor
{
public:
	CurveEditor() = default;
	~CurveEditor() = default;

	// コピー代入禁止
	CurveEditor(const CurveEditor& _other) = delete;
	CurveEditor& operator=(const CurveEditor& _other) = delete;

	// フレームの最初の処理 欄が出たかの印を戻す
	void BeginFrame();
	// フレームの最後の処理 相手の欄が出なかった時に見るだけの窓を出す
	void EndFrame();
	// 窓を閉じて覚えている物を捨てる
	void Close();

	// 小さな線の欄を出す 開いている窓の相手なら窓も出す 変わったフレームだけtrue
	bool Edit(const std::string& _name, Curve& _curve);

private:
	// 小さな線の欄を出す 押されたフレームだけtrue
	bool DrawField(const std::string& _name, const Curve& _curve, bool _isEditing);
	// 欄のカーブを窓の相手にする
	void Open(unsigned int _fieldID, const std::string& _name, const Curve& _curve);
	// 窓の外で中身が変わったか別の物に入れ替わっていたら 選択と元に戻す分を捨てて合わせる
	void Follow(const Curve& _curve);
	// 編集の窓を出す 閉じるボタンが押されたらfalse
	bool DrawWindow(Curve& _curve, bool _canEdit);
	// 全体を映すボタンと元に戻すボタンと形のボタンを出す
	void DrawToolbar(Curve& _curve);
	// 選んだキーの数の欄を出す
	void DrawKeyFields(Curve& _curve);
	// 目盛りと線とキーを描いてマウスの操作を受ける
	void DrawCanvas(Curve& _curve, bool _canEdit);
	// マウスで押した時と引いた時とホイールの操作
	void UpdateMouse(Curve& _curve);
	// つかんでいる物をマウスに合わせて動かす
	void UpdateDrag(Curve& _curve);
	// 右を押した時のメニューを出す
	void DrawMenu(Curve& _curve);
	// キーボードの操作
	void UpdateShortcut(Curve& _curve);
	// 両端を保ったまま よく使う形に入れ替える
	void ApplyPreset(Curve& _curve, CurvePresetKind _kind);
	// キーの傾きを前後から決める 片側だけの時は左右を分ける
	void ApplyTangent(Curve& _curve, CurveTangentKind _kind, CurveTangentSide _side);
	// 選んだキーを消す
	void RemoveSelectedKey(Curve& _curve);
	// 元に戻すかやり直す
	void Restore(Curve& _curve, bool _isRedo);
	// キーを選ぶ 番号が使えない時は何も選ばない
	void Select(const Curve& _curve, int _index);
	// 画面の位置にある取っ手かキーを探す
	CurveHit FindHit(const Curve& _curve, const Vector2& _position) const;

private:
	Curve shownCurve{}; // 前に窓へ出した中身の写し 外で変わったかを比べる時と欄が無い時に使う
	CurveHistory history{}; // 元に戻すための前の形
	CurveView view{}; // 映している範囲
	std::string title{}; // 窓の見出しに出す欄の名前
	const void* shownAddress{ nullptr }; // 前に窓へ出したカーブの住所 比べるだけで中身は読まない
	Vector2 dragOffset{ 0.0f, 0.0f }; // つかんだ点の中心からマウスまでの差
	Vector2 windowPosition{ 0.0f, 0.0f }; // 初めて窓を出す時の左上の位置
	Vector2 menuPosition{ 0.0f, 0.0f }; // メニューを出した画面の位置
	unsigned int fieldID{ 0 }; // 窓の相手の欄のしるし 0なら窓は閉じている
	int selectedKey{ -1 }; // 選んだキーの番号 選んでいない時は-1
	CurveDragKind dragKind{ CurveDragKind::None }; // つかんでいる物
	bool isFieldShown{ false }; // 今のフレームに相手の欄が出たか
	bool isTangentBroken{ false }; // 選んだキーの左右の傾きを別々に動かすか
	bool isFitRequested{ false }; // 次に窓を描く時に全体を映すか
	bool isFocusRequested{ false }; // 次に窓を出す時に手前へ出すか
};
