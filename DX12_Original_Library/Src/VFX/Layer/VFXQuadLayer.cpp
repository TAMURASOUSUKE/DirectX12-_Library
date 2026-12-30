#include "../../Graphics/VFXPlaySystem.h"
#include "VFXQuadLayer.h"

void VFXQuadLayer::Apply(const VFXLayerSetting& _setting)
{
	playSystem.SetDesc(kind, MakeDesc(_setting));
}

#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
VFXCost VFXQuadLayer::MeasureCost()
{
	return playSystem.MeasureCost(kind);
}
#endif

bool VFXQuadLayer::RegisterKind(const VFXLayerSetting& _setting)
{
	kind = playSystem.RegisterMesh(MakeDesc(_setting));
	return kind.IsValid();
}

void VFXQuadLayer::UnregisterKind()
{
	playSystem.Unregister(kind);
	kind = VFXMeshKindHandle{};
}

VFXHandle VFXQuadLayer::PlayKind(const Transform& _transform)
{
	return playSystem.Play(kind, _transform.GetPosition(), _transform.GetRotation());
}

void VFXQuadLayer::OnUpdate(VFXHandle, VFXLayerFrame& _frame)
{
	_frame.transform.SetScale(_frame.transform.GetScale() * param.sizeCurve.Evaluate(_frame.progress, 1.0f));
	_frame.color.w *= param.alphaCurve.Evaluate(_frame.progress, 1.0f);
}

VFXMeshDesc VFXQuadLayer::MakeDesc(const VFXLayerSetting& _setting) const
{
	VFXMeshDesc desc{};
	desc.material = _setting.material.material;
	desc.shape = VFXMeshShape::Quad;
	desc.billboardMode = param.billboardMode;
	desc.width = param.width;
	desc.height = param.height;
	desc.duration = _setting.duration;
	desc.maxInstances = _setting.instanceCount;
	desc.color = ScaleColor(param.color, param.brightness);
	return desc;
}
