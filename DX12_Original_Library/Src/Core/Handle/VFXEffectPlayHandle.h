#pragma once
#include "HandlePassKey.h"

// 再生中の演出1回分を外部から識別するハンドル
class VFXEffectPlayHandle
{
public:
	VFXEffectPlayHandle() = default;
	VFXEffectPlayHandle(PassKey _key, int _value) : value{ _value } {}

	// 内部システムだけが生値を取得する
	int GetRaw(PassKey _key) const { return value; }

	bool operator==(VFXEffectPlayHandle _other) const { return value == _other.value; }
	bool operator!=(VFXEffectPlayHandle _other) const { return value != _other.value; }

	bool IsValid() const { return value >= 0; }

private:
	int value{ -1 };
};
