#include "../Debug/DebugLogs.h"
#include "VFXMaterialTable.h"

bool VFXMaterialTable::Register(const VFXMaterialEntry& _entry)
{
	if (_entry.name.empty() || !_entry.material.IsValid())
	{
		DEBUG_LOG_ERROR("演出のMaterialの名前が空かハンドルが無効です Name : {}\n", _entry.name);
		return false;
	}

	revision++; // 読み込み済みの層は次の更新で作り直す
	for (VFXMaterialEntry& entry : entries)
	{
		if (entry.name != _entry.name) continue;
		entry = _entry;
		return true;
	}
	entries.push_back(_entry);
	return true;
}

void VFXMaterialTable::Clear()
{
	entries.clear();
	revision++;
}

const VFXMaterialEntry* VFXMaterialTable::Find(const std::string& _name) const
{
	for (const VFXMaterialEntry& entry : entries)
	{
		if (entry.name == _name) return &entry;
	}
	return nullptr;
}
