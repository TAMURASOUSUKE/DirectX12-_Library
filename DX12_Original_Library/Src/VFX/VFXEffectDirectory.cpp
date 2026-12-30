#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string_view>
#include <system_error>
#include "../Core/TextEncoding.h"
#include "../Debug/DebugLogs.h"
#include "../Param/ParamInternalConstant.h"
#include "VFXEffectInternalConstant.h"
#include "VFXEffectDirectory.h"

namespace
{
	constexpr std::string_view INVALID_CHARACTERS{ "\\/:*?\"<>|" }; // フォルダの名前に使えない文字

	// 演出のフォルダの場所を作る UTF-8のまま渡すと日本語の名前が別の文字として読まれる
	std::filesystem::path MakePath(const std::string& _name)
	{
		return TextEncoding::ToUtf16(std::string{ PARAM_DIRECTORY } + VFX_EFFECT_DIRECTORY + _name);
	}

	// 演出が書くファイルか Effect.jsonか 層の番号_名前.json
	bool IsEffectFile(const std::filesystem::path& _path)
	{
		if (_path.extension() != PARAM_EXTENSION) return false;
		const std::string stem{ TextEncoding::ToUtf8(_path.stem().wstring()) };
		if (stem == VFX_EFFECT_FILE_NAME) return true;

		const std::size_t digitCount{ stem.find_first_not_of("0123456789") };
		return digitCount != std::string::npos && digitCount > 0 && stem[digitCount] == '_';
	}

	// 本当の場所がVFXのフォルダのすぐ下の 同じ名前のフォルダか リンクや短い別名で他の場所を指す物を消さないために見る
	bool IsInsideRoot(const std::filesystem::path& _directory, const std::string& _name)
	{
		std::error_code error{};
		const std::filesystem::path root{ std::filesystem::canonical(MakePath(""), error) };
		if (error) return false;
		const std::filesystem::path real{ std::filesystem::canonical(_directory, error) };
		if (error) return false;
		return real.parent_path() == root && VFXEffectDirectory::IsSameName(TextEncoding::ToUtf8(real.filename().wstring()), _name);
	}
}

bool VFXEffectDirectory::IsValidName(const std::string& _name)
{
	// 先頭と末尾の空白と末尾の点はWindowsが勝手に落とすので別の名前になる ..は上のフォルダを指す
	if (_name.empty() || _name.front() == ' ' || _name.back() == ' ' || _name.back() == '.') return false;
	for (char character : _name)
	{
		if (static_cast<unsigned char>(character) < 0x20 || INVALID_CHARACTERS.find(character) != std::string_view::npos) return false;
	}
	return true;
}

bool VFXEffectDirectory::IsSameName(const std::string& _left, const std::string& _right)
{
	if (_left.size() != _right.size()) return false;
	for (std::size_t i{ 0 }; i < _left.size(); i++)
	{
		if (std::tolower(static_cast<unsigned char>(_left[i])) != std::tolower(static_cast<unsigned char>(_right[i]))) return false;
	}
	return true;
}

bool VFXEffectDirectory::Exists(const std::string& _name)
{
	std::error_code error{};
	return IsValidName(_name) && std::filesystem::exists(MakePath(_name + "/" + VFX_EFFECT_FILE_NAME + PARAM_EXTENSION), error);
}

std::vector<std::string> VFXEffectDirectory::GetNames()
{
	// VFXのフォルダが無いのは 演出をまだ作っていないだけなので失敗ではない
	std::vector<std::string> names{};
	std::error_code error{};
	std::filesystem::directory_iterator it{ MakePath(""), error };
	while (!error && it != std::filesystem::directory_iterator{})
	{
		const std::string name{ TextEncoding::ToUtf8(it->path().filename().wstring()) };
		if (Exists(name)) names.push_back(name);
		it.increment(error);
	}
	return names;
}

bool VFXEffectDirectory::Delete(const std::string& _name)
{
	if (!IsValidName(_name))
	{
		DEBUG_LOG_ERROR("演出の名前 {} は使えないので消しません\n", _name);
		return false;
	}

	std::error_code error{};
	const std::filesystem::path directory{ MakePath(_name) };
	if (!std::filesystem::exists(directory, error)) return true;
	if (!IsInsideRoot(directory, _name))
	{
		DEBUG_LOG_ERROR("演出 {} の本当の場所がVFXのフォルダの外なので消しません\n", _name);
		return false;
	}

	// 中のフォルダへは入らず 演出が書く名前の普通のファイルだけを消す
	std::vector<std::filesystem::path> files{};
	std::filesystem::directory_iterator it{ directory, error };
	while (!error && it != std::filesystem::directory_iterator{})
	{
		std::error_code entryError{};
		if (it->symlink_status(entryError).type() == std::filesystem::file_type::regular && IsEffectFile(it->path())) files.push_back(it->path());
		it.increment(error);
	}
	if (error) return false;

	for (const std::filesystem::path& file : files)
	{
		if (std::filesystem::remove(file, error)) continue;
		DEBUG_LOG_ERROR("演出 {} のファイルを消せませんでした\n", _name);
		return false;
	}

	// 手で置いた他のファイルが残っていればフォルダは残す
	if (std::filesystem::is_empty(directory, error)) std::filesystem::remove(directory, error);
	return true;
}
