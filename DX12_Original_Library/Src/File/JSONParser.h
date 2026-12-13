#pragma once
#include <string>
#include <string_view>
#include "FileType.h"

// ファイルのJSON解析を行う部品
namespace JSONParser 
{
	// UTF-8のJSON文字列をJSONDocumentへ変換する 失敗時は理由を返してDocumentは変更しない
	bool Parse(std::string_view _text, JSONDocument& _outDocument, std::string& _outError);

	// JSONDocumentをUTF-8のJSON文字列へ変換する 失敗時は理由を返してDocumentは変更しない
	bool Stringify(const JSONDocument& _document, std::string& _outText, std::string& _outError);
}
