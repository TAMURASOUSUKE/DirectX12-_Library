#include <algorithm>
#include "../../Graphics/VFXMeshSystem.h"
#include "../../Graphics/VFXPlaySystem.h"
#include "VFXTrailLayer.h"

std::uint32_t VFXTrailLayer::GetBufferElementCount() const
{
	return static_cast<std::uint32_t>((std::max)(2, param.pointCount)); // 2点無いと帯にならない
}

void VFXTrailLayer::Apply(const VFXLayerSetting& _setting)
{
	playSystem.SetDesc(kind, MakeDesc(_setting));
}

#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
VFXCost VFXTrailLayer::MeasureCost()
{
	return playSystem.MeasureCost(kind);
}
#endif

bool VFXTrailLayer::RegisterKind(const VFXLayerSetting& _setting)
{
	kind = playSystem.RegisterMesh(MakeDesc(_setting));
	return kind.IsValid();
}

void VFXTrailLayer::UnregisterKind()
{
	playSystem.Unregister(kind);
	kind = VFXMeshKindHandle{};
}

VFXHandle VFXTrailLayer::PlayKind(const Transform& _transform)
{
	return playSystem.Play(kind, _transform.GetPosition(), _transform.GetRotation());
}

void VFXTrailLayer::OnUpdate(VFXHandle _handle, VFXLayerFrame& _frame)
{
	if (_frame.deltaTime <= 0.0f) return; // 止まっている間に同じ点で埋めると古い点が押し出される

	Vector3 left{};
	Vector3 right{};
	VFXMeshSystem::ComputeTrailPoint(_frame.transform, param.width, left, right);
	playSystem.SetTrailPoint(_handle, left, right); // 受け付けが終わった後はfalseになるが そのまま消えるのを待つ
}

VFXMeshDesc VFXTrailLayer::MakeDesc(const VFXLayerSetting& _setting) const
{
	VFXMeshDesc desc{};
	desc.material = _setting.material.material;
	desc.shape = VFXMeshShape::Trail;
	desc.duration = _setting.duration;
	desc.maxInstances = _setting.instanceCount;
	desc.trailPointCount = GetBufferElementCount();
	desc.trailPointLife = (std::max)(0.01f, param.pointLife); // 0では割れない
	desc.color = ScaleColor(param.color, param.brightness);
	return desc;
}
