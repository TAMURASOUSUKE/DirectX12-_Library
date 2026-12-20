#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "NavigationInternalType.h"

// 歩ける面をバイト列へ直す 読み戻す
namespace NavMeshSerializer
{
	// 歩ける面をバイト列へ直す
	void Write(const NavMeshBuildData& _data, std::vector<std::uint8_t>& _outBytes);

	// バイト列から歩ける面を読み戻す
	bool Read(const std::vector<std::uint8_t>& _bytes, NavMeshBuildData& _outData, std::string& _outError);
}
