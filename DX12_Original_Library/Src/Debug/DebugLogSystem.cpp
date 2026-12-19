#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <format>
#include "DebugLogSystem.h"

// DebugとProfileだけで動かす
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)

DebugLogSystem& DebugLogSystem::Instance()
{
	static DebugLogSystem instance;
	return instance;
}

void DebugLogSystem::Add(DebugLogLevel _level, const char* _file, int _line, const std::string& _message)
{
	std::string file{ _file };
	int line{ _line };

	// シェーダーのエラーは本文の 場所(行,列): error を出した場所として使う
	const std::size_t close{ _message.find("): ") };
	const bool isShader{ close != std::string::npos && (_message.compare(close + 3, 5, "error") == 0 || _message.compare(close + 3, 7, "warning") == 0) };
	const std::size_t open{ isShader ? _message.rfind('(', close) : std::string::npos };
	if (open != std::string::npos && std::isdigit(static_cast<unsigned char>(_message[open + 1])))
	{
		const std::size_t start{ _message.rfind('\n', open) + 1 }; // 改行が無ければnposに1を足して0になる
		file = _message.substr(start, open - start);
		line = std::atoi(_message.c_str() + open + 1);
	}

	// 上限までは足し その後は一番古いログの場所へ上書きする
	if (entries.size() < DEBUG_LOG_CAPACITY) entries.emplace_back();
	else head = (head + 1) % entries.size();
	DebugLogEntry& entry{ entries[(head + entries.size() - 1) % entries.size()] };
	entry.level = _level;
	entry.message = _message.substr(0, _message.find_last_not_of("\r\n") + 1); // 末尾の改行を落とす
	entry.number = ++lastNumber;

	// 場所はファイルの名前だけにして 入っているフォルダの名前を分類にする
	const std::size_t slash{ file.find_last_of("/\\") };
	entry.place = std::format("{}:{}", file.substr(slash + 1), line);
	const std::string folder{ slash == std::string::npos ? "" : file.substr(0, slash) };
	entry.category = folder.empty() ? "その他" : folder.substr(folder.find_last_of("/\\") + 1);
	if (std::find(categories.begin(), categories.end(), entry.category) == categories.end()) categories.push_back(entry.category);
	isDirty = true;
}

void DebugLogSystem::Clear()
{
	entries.clear();
	head = 0;
	isDirty = true;
}

#endif
