#pragma once
#include <string>
#include <vector>
#include "../File/FileType.h"
#include "BehaviorTreeInternalType.h"

// JSONから木のデータを組み立てる
namespace BehaviorTreeLoader
{
	// JSONのRootから木を組み立てる
	bool Load(const JSONDocument& _document, const BlackboardLayoutData& _layout, const std::vector<BehaviorAction>& _actions, BehaviorTreeData& _outTree, 
		std::string& _outError);
}
