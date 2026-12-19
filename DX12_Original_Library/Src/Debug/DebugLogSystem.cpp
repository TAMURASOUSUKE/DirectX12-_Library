#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <format>
#include <unordered_map>
#include "../DebugUI/DebugUISystem.h"
#include "DebugLogSystem.h"

// DebugとProfileだけで動かす
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)

namespace
{
	const Vector4 LEVEL_COLORS[DEBUG_LOG_LEVEL_COUNT]{ { 1.0f, 1.0f, 1.0f, 1.0f },{ 1.0f, 0.8f, 0.2f, 1.0f },{ 1.0f, 0.4f, 0.4f, 1.0f } }; // 種類ごとの文字の色
}

namespace
{
	// 大文字と小文字を区別せずに文字が入っているか調べる
	bool Contains(const std::string& _text, const std::string& _word)
	{
		const auto isSame{ [](char _a, char _b) { return std::tolower(static_cast<unsigned char>(_a)) == std::tolower(static_cast<unsigned char>(_b)); } };
		return _word.empty() || std::search(_text.begin(), _text.end(), _word.begin(), _word.end(), isSame) != _text.end();
	}
}

DebugLogSystem& DebugLogSystem::Instance()
{
	// 終了時に消さない 他の静的な変数の片付けの中でログを出されても壊れないようにする
	static DebugLogSystem* instance{ new DebugLogSystem{} };
	return *instance;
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

	// まとめる時に毎回文字を比べなくて済むように 種類と場所と本文をつないだ文字のハッシュを1回だけ作る
	entry.hash = std::hash<std::string>{}(std::format("{}\n{}\n{}\n{}", static_cast<int>(entry.level), entry.category, entry.place, entry.message));
	isDirty = true;
}

void DebugLogSystem::Clear()
{
	entries.clear();
	head = 0;
	selected = {};
	isDirty = true;
}

void DebugLogSystem::Draw(DebugUISystem& _debugUI)
{
	_debugUI.Window(DEBUG_LOG_WINDOW_NAME, [this, &_debugUI]()
		{
			if (isDirty) Collect(); // 溜まった分を先に数えて件数の表示を遅らせない
			if (_debugUI.Button("消去")) Clear();
			_debugUI.SameLine();
			if (_debugUI.Edit("まとめる", isCollapsed)) isDirty = true;
			_debugUI.SameLine();
			_debugUI.Edit("自動で下へ送る", isFollowing);
			for (std::size_t i{ 0 }; i < DEBUG_LOG_LEVEL_COUNT; i++)
			{
				// ###から後ろだけが部品を見分ける名前になるので件数が変わっても同じ部品のまま
				_debugUI.SameLine();
				if (_debugUI.Edit(std::format("{} {}###{}", DEBUG_LOG_LEVEL_NAMES[i], levelCounts[i], DEBUG_LOG_LEVEL_NAMES[i]), isLevelVisible[i])) isDirty = true;
			}
			if (_debugUI.Select("分類", category, categories)) isDirty = true;
			if (_debugUI.Edit("検索", filter)) isDirty = true;
			if (isDirty) Collect(); // 消去や絞り込みの変更をこのフレームの表へ入れる

			const float height{ selected.number != 0 ? -DEBUG_LOG_DETAIL_HEIGHT : -1.0f }; // 負の値は表の下に残す高さ
			_debugUI.Table("ログ", { "番号", "種類", "回数", "分類", "場所", "本文" }, static_cast<int>(groups.size()),
				[this, &_debugUI](int _row) { DrawRow(_debugUI, groups[_row]); }, height, isFollowing);
			if (selected.number != 0) _debugUI.Text(std::format("{}\n{}", selected.place, selected.message), LEVEL_COLORS[static_cast<std::size_t>(selected.level)], true);
		});
}

void DebugLogSystem::Collect()
{
	groups.clear();
	for (std::size_t& levelCount : levelCounts)
	{
		levelCount = 0;
	}

	std::unordered_map<std::size_t, std::size_t> found{}; // ログのハッシュから行の番号を引く表
	for (std::size_t i{ 0 }; i < entries.size(); i++)
	{
		const std::size_t index{ (head + i) % entries.size() }; // 古い順に見る
		const DebugLogEntry& entry{ entries[index] };
		const std::size_t level{ static_cast<std::size_t>(entry.level) };
		levelCounts[level]++;
		if (!isLevelVisible[level]) continue;
		if (category > 0 && entry.category != categories[category]) continue;
		if (!Contains(entry.message, filter) && !Contains(entry.place, filter)) continue;

		if (isCollapsed)
		{
			// 2回目からは行を増やさずに回数だけ足す
			const auto result{ found.try_emplace(entry.hash, groups.size()) };
			if (!result.second)
			{
				groups[result.first->second].latest = index;
				groups[result.first->second].count++;
				continue;
			}
		}
		groups.push_back({ index, 1 });
	}
	isDirty = false;
}

void DebugLogSystem::DrawRow(DebugUISystem& _debugUI, const DebugLogGroup& _group)
{
	const DebugLogEntry& entry{ entries[_group.latest] };
	const std::size_t level{ static_cast<std::size_t>(entry.level) };

	// まとめている間は番号が進んでも同じログを選んだままにする
	const bool isSelected{ selected.number != 0 && (isCollapsed ? entry.hash == selected.hash : entry.number == selected.number) };
	if (_debugUI.SelectRow(std::to_string(entry.number), isSelected)) selected = entry;
	_debugUI.NextColumn();
	_debugUI.Text(DEBUG_LOG_LEVEL_NAMES[level], LEVEL_COLORS[level]);
	_debugUI.NextColumn();
	_debugUI.Text(std::to_string(_group.count));
	_debugUI.NextColumn();
	_debugUI.Text(entry.category);
	_debugUI.NextColumn();
	_debugUI.Text(entry.place);
	_debugUI.NextColumn();

	// 複数行の本文は先頭だけ出して続きがある印を付ける
	const std::size_t lineEnd{ entry.message.find_first_of("\r\n") };
	_debugUI.Text(lineEnd == std::string::npos ? entry.message : entry.message.substr(0, lineEnd) + " ...", LEVEL_COLORS[level]);
}

#endif
