#pragma once
#include <cstdint>
#include <array>
#include <string>
#include <string_view>
#include <vector>

// ファイル操作の際にユーザーに公開する型

// JSONの中に入っている値の種類
enum class JSONParamKind
{
	Null,  // 値がない
	Bool, // 真偽
	Number, // 数値
	String, // 文字列
	Array, // 名前の無い値を並べたもの
	Object, // 名前と値の組をまとめたもの
};

// 汎用的なCSVファイルの読み込みを行った表データ
struct CSVTable
{
	std::vector<std::string> headers{}; // 先頭行にかかれた列名
	std::vector<std::vector<std::string>> rows{}; // 二行目以降のデータ

	// 指定した列名が何列目かを調べる(見つからないなら-1)
	int FindColumn(const char* _columnName) const;
};

// AES-256で使用する256bit = 32byteのカギ
struct CryptoKey
{
	std::array<std::uint8_t, 32> bytes{};
};

// JSONの値1つ
struct JSONParam
{
	JSONParamKind kind{ JSONParamKind::Null }; // 値の種類
	bool boolean{ false }; // Boolの時の値
	double number{ 0.0 }; // Numberの時の値
	std::string text{}; // Stringの時の値
	std::string key{}; // 親がObjectの時の名前
	int firstChild{ -1 }; // 最初の子の番号(いないなら-1)
	int lastChild{ -1 }; // 最後の子の番号(末尾へ足す時に使う)
	int nextSibling{ -1 }; // 次の兄弟の番号(いないなら-1)
};

// JSONの文書 全部の値を1本の配列に並べる
struct JSONDocument
{
	std::vector<JSONParam> values{}; // 0番が一番外側の値

	// 親の末尾へnullを足して番号を返す(親が-1なら一番外側に置く 失敗は-1)
	int AddNull(int _parent, std::string_view _key);
	// 親の末尾へ真偽値を足して番号を返す
	int AddBool(int _parent, std::string_view _key, bool _value);
	// 親の末尾へ数を足して番号を返す
	int AddNumber(int _parent, std::string_view _key, double _value);
	// 親の末尾へ文字列を足して番号を返す
	int AddString(int _parent, std::string_view _key, std::string_view _value);
	// 親の末尾へ空の配列を足して番号を返す
	int AddArray(int _parent, std::string_view _key);
	// 親の末尾へ空のObjectを足して番号を返す
	int AddObject(int _parent, std::string_view _key);
	// Objectの中から名前で探す(見つからないなら-1)
	int FindMember(int _object, std::string_view _key) const;

private:
	// 値を1つ置いて親とつなぐ
	int Append(int _parent, std::string_view _key, JSONParam&& _value);

};
