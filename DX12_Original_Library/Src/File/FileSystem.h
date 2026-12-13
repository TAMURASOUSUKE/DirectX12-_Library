#pragma once
#include <vector>
#include <cstdint>
#include <string>
#include "FileType.h"

// ファイル操作を行うための機能を管理する
class FileSystem
{
public:
	FileSystem() = default;
	~FileSystem() = default;

	FileSystem(const FileSystem& _other) = delete;
	FileSystem& operator=(const FileSystem& _other) = delete;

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
	bool WriteJSON(const char* _filePath, const JSONDocument& _outDocument);

	// 平文を暗号化してファイルへ保存する
	bool WriteEncryptedBytes(const char* _filePath, const std::vector<std::uint8_t>& _plainBytes, const CryptoKey& _key);

	// 暗号化ファイルを読み込み認証後に復号する
	bool ReadEncryptedBytes(const char* _filePath, const CryptoKey& _key, std::vector<std::uint8_t>& _outPlainBytes);

};
