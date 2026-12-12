#pragma once
#include <cstdint>
#include <array>
#include <string>
#include <vector>

// ファイル操作の際にユーザーに公開する型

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
