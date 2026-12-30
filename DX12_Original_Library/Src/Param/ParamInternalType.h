#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include "../File/FileType.h"
#include "ParamType.h"

// 値の調整機能の内部で使う型

// 個体の値がファイルから入ったか
enum class ParamFileState
{
	None, // ファイルが無い コードに書いた最初の値のまま
	Loaded, // ファイルの値が入っている
	Broken, // ファイルはあるが読めなかった 保存すると手で書いた中身が消える
};

// 同じ種類の個体のまとまり ファイル1つに対応する
struct ParamGroup
{
	std::string kindName{}; // 種類の名前
	std::string filePath{}; // 値を保存するファイルの場所
	const ParamClassTable* table{ nullptr }; // 値の名前と位置の表
	std::vector<void*> owners{}; // 登録されている個体の先頭の住所
	JSONDocument document{}; // 読み込んだファイルの中身 登録のたびに読み直さないために持つ
	std::filesystem::file_time_type lastWriteTime{}; // 最後に見たファイルの更新時刻
	bool hasDocument{ false }; // ファイルを読めているか
};
