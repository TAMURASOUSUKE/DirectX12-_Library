#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "NavAirInternalType.h"

// 飛べる空間をバイト列へ直す 読み戻す
namespace NavAirSerializer
{
	// 飛べる空間をバイト列へ直す
	void Write(const NavAirData& _air, std::vector<std::uint8_t>& _outBytes);

	// バイト列から飛べる空間を読み戻す
	bool Read(const std::vector<std::uint8_t>& _bytes, NavAirData& _outAir, std::string& _outError);
}
