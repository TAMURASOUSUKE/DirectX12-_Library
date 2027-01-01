#include "../../Graphics/VFXPlaySystem.h"
#include "VFXSlotLayer.h"

bool VFXSlotLayer::Register(const VFXLayerSetting& _setting)
{
	if (!RegisterKind(_setting)) return false;
	handles.assign(_setting.instanceCount, VFXHandle{}); // 再生中に確保しないようにここで全部用意する
	return true;
}

void VFXSlotLayer::Unregister()
{
	UnregisterKind();
	handles.clear();
}

int VFXSlotLayer::Play(const Transform& _transform)
{
	for (std::size_t i{ 0 }; i < handles.size(); i++)
	{
		if (handles[i].IsValid()) continue;
		handles[i] = PlayKind(_transform);
		return handles[i].IsValid() ? static_cast<int>(i) : -1;
	}
	return -1;
}

bool VFXSlotLayer::Update(int _number, VFXLayerFrame& _frame)
{
	VFXHandle& handle{ handles[_number] };
	OnUpdate(handle, _frame);
	playSystem.SetTransform(handle, _frame.transform.GetPosition(), _frame.transform.GetRotation(), _frame.transform.GetScale());
	playSystem.SetColor(handle, _frame.color);
	if (playSystem.Update(handle, _frame.deltaTime)) return true;
	handle = VFXHandle{};
	return false;
}

bool VFXSlotLayer::Stop(int _number, bool _immediate)
{
	VFXHandle& handle{ handles[_number] };
	playSystem.Stop(handle, _immediate);
	if (!_immediate && HasAfterglow()) return true;
	handle = VFXHandle{};
	return false;
}

Vector4 VFXSlotLayer::ScaleColor(const Vector4& _color, float _brightness)
{
	return Vector4{ _color.x * _brightness, _color.y * _brightness, _color.z * _brightness, _color.w };
}
