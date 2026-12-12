#pragma once
#include <string_view>
#include <string>
#include "FileType.h"

// ファイルのCSV解析を行う部品
namespace CSVParser
{
	// UTF-8のCSV文字列を表へ変換する 失敗時は理由を返し表は変更しない
	bool Parse(std::string_view _text, CSVTable& _outTable, std::string& _outError);

}
