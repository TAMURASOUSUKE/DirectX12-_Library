#pragma once
#include "HandlePassKey.h"

// 読み込んだ演出(層をまとめた物)を外部から識別するハンドル
class VFXEffectHandle
{
public:
	VFXEffectHandle() = default;
	VFXEffectHandle(PassKey _key, int _value) : value{ _value } {}

	// 内部システムだけが生値を取得する
	int GetRaw(PassKey _key) const { return value; }

	bool operator==(VFXEffectHandle _other) const { return value == _other.value; }
	bool operator!=(VFXEffectHandle _other) const { return value != _other.value; }

	bool IsValid() const { return value >= 0; }

private:
	int value{ -1 };
};
