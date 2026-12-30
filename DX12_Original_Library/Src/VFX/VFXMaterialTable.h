#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "Layer/VFXLayerInternalType.h"

// 名前を付けて登録されたMaterialの台帳
class VFXMaterialTable
{
public:
	VFXMaterialTable() = default;
	~VFXMaterialTable() = default;

	// コピー代入禁止
	VFXMaterialTable(const VFXMaterialTable& _other) = delete;
	VFXMaterialTable& operator=(const VFXMaterialTable& _other) = delete;

	// Materialを登録する 同じ名前なら差し替える
	bool Register(const VFXMaterialEntry& _entry);
	// 登録を全部外す
	void Clear();

	// 名前から探す 無ければnullptr
	const VFXMaterialEntry* Find(const std::string& _name) const;
	// 登録した順に全部返す
	const std::vector<VFXMaterialEntry>& GetEntries() const { return entries; }
	// 登録が変わるたびに進む番号を返す
	std::uint32_t GetRevision() const { return revision; }

private:
	std::vector<VFXMaterialEntry> entries{}; // 登録した順
	std::uint32_t revision{ 0 }; // 登録が変わるたびに進む 層が作り直しに気付くために見る
};
