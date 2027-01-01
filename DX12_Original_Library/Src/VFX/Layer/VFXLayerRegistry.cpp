#include "VFXParticleLayer.h"
#include "VFXQuadLayer.h"
#include "VFXTrailLayer.h"
#include "VFXLayerRegistry.h"

namespace
{
	// 種類のクラスを1つ作る
	template <typename LayerType> std::unique_ptr<VFXLayer> MakeLayer(VFXPlaySystem& _playSystem)
	{
		return std::make_unique<LayerType>(_playSystem);
	}

	// 種類を足す時はここへ1行足す 名前はJSONに残るので後から変えない
	// 種類のcppの中で自動で登録する形にはしない 静的ライブラリでは誰も触らないcppがリンクされず 登録ごと消える
	constexpr VFXLayerKind KINDS[]
	{
		{ "Quad", &MakeLayer<VFXQuadLayer> },
		{ "Particle", &MakeLayer<VFXParticleLayer> },
		{ "Trail", &MakeLayer<VFXTrailLayer> },
	};
}

std::span<const VFXLayerKind> VFXLayerRegistry::GetKinds()
{
	return KINDS;
}

std::unique_ptr<VFXLayer> VFXLayerRegistry::Create(const std::string& _name, VFXPlaySystem& _playSystem)
{
	for (const VFXLayerKind& kind : KINDS)
	{
		if (_name == kind.name) return kind.create(_playSystem);
	}
	return nullptr;
}
