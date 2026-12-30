#pragma once
#include <windows.h>
#include <vector>
#include <functional>
#include <string>
#include "../Math/TSMath.h"
#include "../Component/Transform.h"
#include "../Graphics/GraphicsInternalType.h"
#include "CurveEditor.h"
#include "DebugUIInternalType.h"
#include "GameView.h"

// ImGUIの初期から描画までの流れを管理するクラス
class DebugUISystem
{
public:
	DebugUISystem() = default;
	~DebugUISystem() = default;

	// コピー代入禁止
	DebugUISystem(const DebugUISystem& _other) = delete;
	DebugUISystem& operator=(const DebugUISystem& _other) = delete;

	// 初期化
	bool Setup(HWND _hwnd);

	// 終了
	void Shutdown();

	// フレームの最初の処理 カーソル固定中はマウスをImGuiへ渡さない
	void BeginFrame(bool _isCursorLocked, Vector2Int _clientSize);
	// 溜めた窓をバックバッファへ描く
	void Render();

	// ウィンドウのメッセージをImGuiへ渡す
	bool HandleMessage(HWND _hwnd, UINT _msg, WPARAM _wp, LPARAM _lp);

	// ImGuiがマウスを使っているか
	bool IsMouseCaptured() const;
	// ImGuiがキーボードを使っているか
	bool IsKeyboardCaptured() const;

	// ゲームの最後の描き先 Gameのwindowを使わない時は空
	D3D12_CPU_DESCRIPTOR_HANDLE GetGameViewRTV() const;
	// GameのWindowへ絵を貼った左上の位置
	Vector2Int GetGameViewPosition() const { return gameView.GetPosition(); }
	// GameのWindowへ絵を貼った大きさ 使わない時は0
	Vector2Int GetGameViewSize() const { return gameView.GetSize(); }

	// ImGuiの見本の窓を出す
	void ShowDemoWindow();

	// Windowを出して中身の関数を呼ぶ _firstSizeは大きさの記録が無い時に使う 0なら中身に合わせる
	void Window(const std::string& _name, const std::function<void()>& _content, const Vector2Int& _firstSize = Vector2Int::Zero);
	// Windowの最初の並びを決める 並びの記録があるWindowが1つでもあれば何もしないので 動かした並びはそのまま残る
	void ArrangeWindows(const std::string& _name, const std::vector<DebugUIWindowArea>& _areas, const Vector2Int& _size);
	// 文字を出す
	void Text(const std::string& _text);
	// 色を付けて文字を出す 値はrgbaの順で0から1
	void Text(const std::string& _text, const Vector4& _color, bool _isWrapped = false);
	// ボタンを出す 押されたフレームだけtrue
	bool Button(const std::string& _name);
	// 押すたびに入と切が変わるボタンを出す 入の間は色が付く 変わったフレームだけtrue
	bool Toggle(const std::string& _name, bool& _value);
	// 押すとメニューが開くボタンを出す 開いている間だけ中身の関数を呼ぶ
	void MenuButton(const std::string& _name, const std::function<void()>& _content);
	// メニューの中にさらに開くメニューを出す
	void Menu(const std::string& _name, const std::function<void()>& _content);
	// メニューの項目を出す 押されたフレームだけtrue
	bool MenuItem(const std::string& _name);
	// 取り消せない操作の前に確かめる窓を出す _isRequestedをtrueにすると開いてfalseに戻る 実行が押されたフレームだけtrue
	bool Confirm(const std::string& _name, const std::string& _message, bool& _isRequested);

	// int型パラメータの値設定
	bool Edit(const std::string& _name, int& _value);
	// float型パラメータの値設定
	bool Edit(const std::string& _name, float& _value);
	// bool型パラメータの値設定
	bool Edit(const std::string& _name, bool& _value);
	// string型パラメータの値設定
	bool Edit(const std::string& _name, std::string& _value);
	// long型のパラメータの値設定
	bool Edit(const std::string& _name, long& _value);
	// double型のパラメータの値設定
	bool Edit(const std::string& _name, double& _value);
	// char型のパラメータの値設定
	bool Edit(const std::string& _name, char& _value);
	// Vector2型のパラメータの値設定
	bool Edit(const std::string& _name, Vector2& _value);
	// Vector3型のパラメータの値設定
	bool Edit(const std::string& _name, Vector3& _value);
	// Vector4型のパラメータの値設定
	bool Edit(const std::string& _name, Vector4& _value);
	// Transformの位置と回転と拡縮を変える欄を出す 回転は度で出す
	bool Edit(const std::string& _name, Transform& _transform);
	// カーブの小さな絵の欄を出す 押すと編集の窓が開く
	bool Edit(const std::string& _name, Curve& _curve);
	// 最小と最大の間に収めて値を変える欄を出す int版
	bool Edit(const std::string& _name, int& _value, int _min, int _max);
	// 最小と最大の間に収めて値を変える欄を出す float版
	bool Edit(const std::string& _name, float& _value, float _min, float _max);
	// 最小と最大の間をつまみで動かす欄を出す 小さい値ほど細かく動く
	bool Slider(const std::string& _name, float& _value, float _min, float _max);
	// 色を変える欄を出す 値はrgbaの順で0から1
	bool EditColor(const std::string& _name, Vector4& _color);
	// 選択肢から1つ選ぶ欄を出す 変わったフレームだけtrue
	bool Select(const std::string& _name, int& _index, const std::vector<std::string>& _items);
	// 画像を見ながら選択肢から1つ選ぶ欄を出す 選んだ画像に重ねると大きく出る 変わったフレームだけtrue
	bool SelectImage(const std::string& _name, int& _index, const std::vector<DebugUIImageItem>& _items);
	// 折りたためる見出しを出して開いている時だけ中身の関数を呼ぶ
	void Tree(const std::string& _name, const std::function<void()>& _content);
	// 選べる行を木の形で出す 押されたフレームだけtrue _menuは右クリックのメニュー _contentは子の行 どちらも空にできる
	bool SelectTree(const std::string& _name, bool _isSelected, const std::function<void()>& _menu, const std::function<void()>& _content);
	// 直前の部品を掴んで動かせるようにする 同じ並びの同じ_groupの物が重ねて放されたフレームだけtrueで _outDroppedに放された物の番号が入る
	bool DragItem(const std::string& _group, int _id, int& _outDropped);
	// 最初から開いている帯の見出しを出して開いている時だけ中身の関数を呼ぶ
	void Foldout(const std::string& _name, const std::function<void()>& _content);
	// 中に出す欄の名前を左に並べる 欄は残りの幅いっぱいに出る
	void LabelLeft(const std::function<void()>& _content);
	// 値の並びを色付きの折れ線で出す 名前は見分けるためだけに使う _offsetは一番古い値の番号
	void PlotLines(const std::string& _name, const float* _values, int _count, int _offset, const Vector4& _color);
	// Windowの残りの場所へ縦横比を保って画像を出す 出せたらtrue
	bool Image(D3D12_GPU_DESCRIPTOR_HANDLE _srv, const Vector2Int& _imageSize);
	// 次の部品を同じ行に並べる
	void SameLine();
	// 区切りの線を出す
	void Separator();
	// 表を出して見えている行だけ中身の関数を呼ぶ 行の高さは全部同じにする 最後の列が残りの幅を使う
	void Table(const std::string& _name, const std::vector<std::string>& _columns, int _rowCount, const std::function<void(int _row)>& _content, float _height = 0.0f, bool _isFollowingBottom = false);
	// 表の次の列へ進む
	void NextColumn();
	// 表の1行を選べるようにする 押されたフレームだけtrue
	bool SelectRow(const std::string& _name, bool _isSelected);

private:
	// 日本語フォントを読み込む
	void LoadFont();
	// Windowを並べる台を出す 並びの記録が無い時はGameを中央に置く
	void ShowDockSpace();
	// 開発画面と全画面のゲームを切り替える
	void ToggleVisible();
	// 部品を出せる状態か
	bool CanShowItem(const std::string& _name) const;
	// 欄の名前を左に出す時は先に出して 欄に渡す名前を返す
	std::string BeginField(const std::string& _name) const;

private:
	GameView gameView{}; // ゲームの絵を貼るWindow
	CurveEditor curveEditor{}; // カーブの欄と編集の窓
	DescriptorHandle backBufferRTV{}; // バックバッファへ色変換なしで描くためのRTV
	bool isInitialized{ false }; // 初期化済みか
	bool isFrameStarted{ false }; // BeginFrameを呼んでまだ描いていないか
	bool isVisible{ true }; // 開発画面を出しているか falseなら全画面のゲーム
	bool isLabelLeft{ false }; // 欄の名前を左に出すか
};
