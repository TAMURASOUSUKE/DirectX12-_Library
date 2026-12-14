#pragma once
#include <string>
#include "../File/FileType.h"
#include "BlackboardInternalType.h"

// JSONからBBの並びを読む
namespace BlackboardLoader 
{
	// JSONのObjectを名前と初期値の並びとして読む
	bool Load(const JSONDocument& _document, int _object, BlackboardLayoutData& _outLayout, std::string& _outError);
}
