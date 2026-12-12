#pragma once
#include <vector>
#include <cstdint>
#include <string>

// ファイル操作を行うための機能を管理する
class FileSystem
{
public:
	FileSystem() = default;
	~FileSystem() = default;

	FileSystem(const FileSystem& _other) = delete;
	FileSystem& operator=(const FileSystem& _other) = delete;

	// 初期化
	bool Setup();

	// 終了処理
	void Shutdown();

	// UTF-8テキストファイルをすべて読み込む
	bool ReadAllText(const char* _filePath, std::string& _outText);

	// UTF-8テキストファイルを上書き保存する
	bool WriteAllText(const char* _filePath, const std::string& _text);

	// バイナリファイルをすべて読み込む
	bool ReadAllBytes(const char* _filePath, std::vector<std::uint8_t>& _outBytes);

	// バイト列を上書きする
	bool WriteAllBytes(const char* _filePath, const std::vector<std::uint8_t>& _bytes);

private:
	bool isInitialized{ false }; //　初期化されたか
};
