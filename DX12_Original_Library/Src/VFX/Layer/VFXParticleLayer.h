#pragma once
#include "../../Core/Handle/VFXParticleKindHandle.h"
#include "../../Graphics/GraphicsType.h"
#include "VFXParticleLayerParam.h"
#include "VFXSlotLayer.h"

// GPUで動く粒子を出す種類
class VFXParticleLayer : public VFXSlotLayer
{
public:
	// 再生枠の管理を受け取る
	explicit VFXParticleLayer(VFXPlaySystem& _playSystem) : VFXSlotLayer{ _playSystem } {}
	~VFXParticleLayer() override = default;

	// 種類の値の表を返す
	const ParamClassTable& GetParamTable() const override { return Param::Detail::Table<VFXParticleLayerParam>(); }
	// 種類の値の先頭のアドレスを返す
	void* GetParam() override { return &param; }
	// 枠1つあたりの粒子の数を返す
	std::uint32_t GetBufferElementCount() const override;
	// 今の値を届ける
	void Apply(const VFXLayerSetting& _setting) override;
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	// 粒子の種類の負荷を返す
	VFXCost MeasureCost() override;
#endif

protected:
	// 粒子の種類を登録する
	bool RegisterKind(const VFXLayerSetting& _setting) override;
	// 粒子の種類の登録を外す
	void UnregisterKind() override;
	// 粒子の再生を始める
	VFXHandle PlayKind(const Transform& _transform) override;

private:
	// 今の値からVFXPlaySystemへ渡す設定を作る
	VFXParticleDesc MakeDesc(const VFXLayerSetting& _setting) const;

private:
	VFXParticleLayerParam param{}; // 粒子の値
	VFXParticleKindHandle kind{}; // 登録した種類
};
