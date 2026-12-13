#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include "../File/FileType.h"

// 汎用的な外部ファイル操作機能を提供する(正常に読み込めた空のファイルを区別するために戻り値はbool)
namespace File
{
	// UTF-8テキストファイルをすべて読み込む
	bool ReadAllText(const char* _filePath, std::string& _outText);
	// UTF-8テキストファイルを上書き保存する
	bool WriteAllText(const char* _filePath, const std::string& _text);
	// バイナリファイルをすべて読み込む
	bool ReadAllBytes(const char* _filePath, std::vector<std::uint8_t>& _outBytes);
	// バイト列を上書きする
	bool WriteAllBytes(const char* _filePath, const std::vector<std::uint8_t>& _bytes);
	// CSVをヘッダーと行データに分解して読み込む
	bool LoadCSV(const char* _filePath, CSVTable& _outTable);
	// JSONを読み込み独自の型に分解して読み込む
	bool LoadJSON(const char* _filePath, JSONDocument& _outDocument);
	// JSONに書き込む
	bool WriteJSON(const char* _filePath, const JSONDocument& _document);
	// 平文を暗号化してファイルへ保存する
	bool WriteEncryptedBytes(const char* _filePath, const std::vector<std::uint8_t>& _plainBytes, const CryptoKey& _key);
	// 暗号化ファイルを読み込み認証後に復号する
	bool ReadEncryptedBytes(const char* _filePath, const CryptoKey& _key, std::vector<std::uint8_t>& _outPlainBytes);
}
