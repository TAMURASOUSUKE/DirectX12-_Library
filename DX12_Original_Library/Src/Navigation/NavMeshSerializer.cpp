#include <cstddef>
#include <cstring>
#include <type_traits>
#include <utility>
#include "NavigationInternalConstant.h"
#include "NavMeshSerializer.h"

namespace
{
	static_assert(std::is_trivially_copyable_v<NavMeshFileHeader>, "先頭の情報はそのまま写せる型にしてください");
}

void NavMeshSerializer::Write(const NavMeshBuildData& _data, std::vector<std::uint8_t>& _outBytes)
{
	NavMeshFileHeader header{};
	header.params = _data.params;
	header.agent = _data.agent;
	header.magic = NAV_FILE_MAGIC;
	header.version = NAV_FILE_VERSION;
	header.tileCount = static_cast<std::uint32_t>(_data.tiles.size());

	// 並びは 先頭の情報 続けてタイルごとに大きさと中身
	_outBytes.resize(sizeof(header));
	std::memcpy(_outBytes.data(), &header, sizeof(header));
	for (const std::vector<std::uint8_t>& tile : _data.tiles)
	{
		const std::uint32_t size{ static_cast<std::uint32_t>(tile.size()) };
		const std::uint8_t* sizeBytes{ reinterpret_cast<const std::uint8_t*>(&size) };
		_outBytes.insert(_outBytes.end(), sizeBytes, sizeBytes + sizeof(size));
		_outBytes.insert(_outBytes.end(), tile.begin(), tile.end());
	}
}

bool NavMeshSerializer::Read(const std::vector<std::uint8_t>& _bytes, NavMeshBuildData& _outData, std::string& _outError)
{
	NavMeshFileHeader header{};
	if (_bytes.size() < sizeof(header))
	{
		_outError = "データが短すぎます";
		return false;
	}
	std::memcpy(&header, _bytes.data(), sizeof(header));
	if (header.magic != NAV_FILE_MAGIC || header.version != NAV_FILE_VERSION)
	{
		_outError = "歩ける面のデータではないか保存の形が古いです";
		return false;
	}

	NavMeshBuildData result{};
	result.params = header.params;
	result.agent = header.agent;
	std::size_t offset{ sizeof(header) };
	for (std::uint32_t i{ 0 }; i < header.tileCount; i++)
	{
		// 残りの長さと比べてから読む 足してから比べると大きな数で桁があふれる
		std::uint32_t size{ 0 };
		if (_bytes.size() - offset < sizeof(size))
		{
			_outError = "タイルの大きさが途中で切れています";
			return false;
		}
		std::memcpy(&size, _bytes.data() + offset, sizeof(size));
		offset += sizeof(size);
		if (size < sizeof(dtMeshHeader) || _bytes.size() - offset < size)
		{
			_outError = "タイルの中身が途中で切れています";
			return false;
		}
		result.tiles.emplace_back(_bytes.begin() + offset, _bytes.begin() + offset + size);
		offset += size;
	}
	_outData = std::move(result);
	return true;
}
