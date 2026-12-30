#pragma once
#include <string>
#include <vector>

// 演出のフォルダとファイルを名前で扱う ファイルの中身はParamが読み書きする
namespace VFXEffectDirectory
{
	// フォルダの名前に使える文字だけか
	bool IsValidName(const std::string& _name);
	// Windowsが同じフォルダと見なす名前か 英字の大文字と小文字は区別しない
	bool IsSameName(const std::string& _left, const std::string& _right);
	// 保存されている演出か
	bool Exists(const std::string& _name);
	// 保存されている演出の名前を全部返す
	std::vector<std::string> GetNames();
	// 演出が書いたファイルだけを消して 空になったらフォルダも消す 保存されていなければ何もせずtrue
	bool Delete(const std::string& _name);
}
