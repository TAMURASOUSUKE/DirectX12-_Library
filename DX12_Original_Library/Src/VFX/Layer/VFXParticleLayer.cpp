#include <algorithm>
#include "../../Graphics/VFXPlaySystem.h"
#include "VFXParticleLayer.h"

std::uint32_t VFXParticleLayer::GetBufferElementCount() const
{
	return static_cast<std::uint32_t>((std::max)(1, param.particleCount));
}

void VFXParticleLayer::Apply(const VFXLayerSetting& _setting)
{
	playSystem.SetDesc(kind, MakeDesc(_setting));
}

#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
VFXCost VFXParticleLayer::MeasureCost()
{
	return playSystem.MeasureCost(kind);
}
#endif

bool VFXParticleLayer::RegisterKind(const VFXLayerSetting& _setting)
{
	kind = playSystem.RegisterParticle(MakeDesc(_setting));
	return kind.IsValid();
}

void VFXParticleLayer::UnregisterKind()
{
	playSystem.Unregister(kind);
	kind = VFXParticleKindHandle{};
}

VFXHandle VFXParticleLayer::PlayKind(const Transform& _transform)
{
	return playSystem.Play(kind, _transform.GetPosition());
}

VFXParticleDesc VFXParticleLayer::MakeDesc(const VFXLayerSetting& _setting) const
{
	VFXParticleDesc desc{};
	desc.material = _setting.material.material;
	desc.updatePipeline = _setting.material.updatePipeline;
	desc.resetPipeline = _setting.material.resetPipeline;
	desc.particleCount = GetBufferElementCount();
	desc.maxInstances = _setting.instanceCount;
	desc.duration = _setting.duration;
	desc.emitPerFrame = static_cast<std::uint32_t>((std::max)(0, param.emitPerFrame));

	// 毎フレーム変わる値(発生位置 時間 乱数など)はVFXPlaySystemが入れる
	ParticleUpdateParameter& parameter{ desc.parameter };
	parameter.gravity[0] = param.gravity.x;
	parameter.gravity[1] = param.gravity.y;
	parameter.gravity[2] = param.gravity.z;
	parameter.lifeMin = param.lifeMin;
	parameter.lifeMax = (std::max)(param.lifeMin, param.lifeMax); // 上下が逆でも終わる時刻が早まらないようにする
	parameter.speedMin = param.speedMin;
	parameter.speedMax = param.speedMax;
	parameter.size = param.size;
	parameter.sizeSpread = param.sizeSpread;
	parameter.drag = param.drag;
	parameter.swirl = param.swirl;
	parameter.coneDirection[0] = param.coneDirection.x;
	parameter.coneDirection[1] = param.coneDirection.y;
	parameter.coneDirection[2] = param.coneDirection.z;
	parameter.coneBias = param.coneBias;
	parameter.spawnRadius = param.spawnRadius;
	parameter.groundY = param.groundY;
	parameter.bounce = param.bounce;
	const Vector4 color{ ScaleColor(param.color, param.brightness) };
	parameter.color[0] = color.x;
	parameter.color[1] = color.y;
	parameter.color[2] = color.z;
	parameter.color[3] = color.w;
	return desc;
}
