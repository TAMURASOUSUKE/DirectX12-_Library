#pragma once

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

private:
	bool isInitialized{ false }; //　初期化されたか
};
