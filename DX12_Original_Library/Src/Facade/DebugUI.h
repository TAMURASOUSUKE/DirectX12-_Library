#pragma once
#include <functional>
#include <vector>
#include <string>
#include "../Component/Transform.h"
#include "../Math/TSMath.h"

// デバッグ用の開発画面をユーザーに提供する
namespace DebugUI 
{
	// 使える部品の見本の窓を出す 出したいフレームに毎回呼ぶ
	void ShowDemoWindow();

	// Windowを出す 中身はラムダ式で渡す 同じ名前なら同じWindowに続けて入る
	void Window(const std::string& _name, const std::function<void()>& _content);
	// 文字を出す
	void Text(const std::string& _text);
	// ボタンを出す 押されたフレームだけtrue
	bool Button(const std::string& _name);

	// 値を変える欄を出す 変わったフレームだけtrue 同じWindowの中では名前を変える
	bool Edit(const std::string& _name, int& _value);
	// 値を変える欄を出す 変わったフレームだけtrue 同じWindowの中では名前を変える
	bool Edit(const std::string& _name, float& _value);
	// 値を変える欄を出す 変わったフレームだけtrue 同じWindowの中では名前を変える
	bool Edit(const std::string& _name, bool& _value);
	// 値を変える欄を出す 変わったフレームだけtrue 同じWindowの中では名前を変える
	bool Edit(const std::string& _name, std::string& _value);
	// 値を変える欄を出す 変わったフレームだけtrue 同じWindowの中では名前を変える
	bool Edit(const std::string& _name, long& _value);
	// 値を変える欄を出す 変わったフレームだけtrue 同じWindowの中では名前を変える
	bool Edit(const std::string& _name, double& _value);
	// 値を変える欄を出す 変わったフレームだけtrue 同じWindowの中では名前を変える
	bool Edit(const std::string& _name, char& _value);
	// 値を変える欄を出す 変わったフレームだけtrue 同じWindowの中では名前を変える
	bool Edit(const std::string& _name, Vector2& _value);
	// 値を変える欄を出す 変わったフレームだけtrue 同じWindowの中では名前を変える
	bool Edit(const std::string& _name, Vector3& _value);
	// 値を変える欄を出す 変わったフレームだけtrue 同じWindowの中では名前を変える
	bool Edit(const std::string& _name, Vector4& _value);
	// Transformの位置と回転と拡縮を変える欄を出す 回転は度で出す
	bool Edit(const std::string& _name, Transform& _transform);
	// カーブの小さな絵の欄を出す 押すと編集の窓が開く 変わったフレームだけtrue
	bool Edit(const std::string& _name, Curve& _curve);
	// 最小と最大の間に収めて値を変える欄を出す int版
	bool Edit(const std::string& _name, int& _value, int _min, int _max);
	// 最小と最大の間に収めて値を変える欄を出す float版
	bool Edit(const std::string& _name, float& _value, float _min, float _max);
	// 色を変える欄を出す 値はrgbaの順で0から1
	bool EditColor(const std::string& _name, Vector4& _color);

	// 選択肢から1つ選ぶ欄を出す 変わったフレームだけtrue
	bool Select(const std::string& _name, int& _index, const std::vector<std::string>& _items);

	// 折りたためる見出しを出して開いている時だけ中身の関数を呼ぶ
	void Tree(const std::string& _name, const std::function<void()>& _content);

	// 次の部品を同じ行に並べる
	void SameLine();

	// 区切りの線を出す
	void Separator();
}
