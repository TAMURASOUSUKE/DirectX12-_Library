#pragma once
#include <string_view>
#include <string>
#include <cstddef>
#include <cstdint>
#include "FileType.h"

// JSONの1回の解析の間だけ位置と行番号を持つ
class JSONReader
{
public:
	JSONReader(std::string_view _text, JSONDocument& _document, std::string& _error) : text{ _text }, document{ _document }, error{ _error } {}
	~JSONReader() = default;

	// 文書全体を読む
	bool ReadDocument();

private:
	// 失敗理由をエラーに入れる
	bool Fail(const char* _reason);

	// spaceを飛ばして位置を動かす
	void SkipSpace();

	// 値を読む
	bool ReadValue(int _parent, std::string_view _key, int _depth);

	// 決まった単語と一致したら読み進める
	bool Match(std::string_view _word);

	// Objectの種類を読む
	bool ReadObject(int _parent, std::string_view _key, int _depth);

	// Arrayの種類を読む
	bool ReadArray(int _parent, std::string_view _key, int _depth);

	// 数値の種類を読む
	bool ReadNumber(int _parent, std::string_view _key);

	// 非ASCIIなどの\uの後ろの16進の4桁で表される文字を読む
	bool ReadHex4(std::uint32_t& _outCode);

	// 文字列を読む
	bool ReadString(std::string& _outValue);

private:
	std::string_view text{}; // 渡されるテキスト
	JSONDocument& document; // ライブラリ独自の型のJSON文書
	std::string& error; // エラー文
	std::size_t position{ 0 }; // 今読んでいる位置
	int line{ 1 }; // 今読んでいる行
};
