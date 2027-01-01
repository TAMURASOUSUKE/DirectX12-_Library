#pragma once
#include "../../Core/Handle/VFXMeshKindHandle.h"
#include "../../Graphics/GraphicsType.h"
#include "VFXTrailLayerParam.h"
#include "VFXSlotLayer.h"

// 動いた跡を帯で出す種類
class VFXTrailLayer : public VFXSlotLayer
{
public:
	// 再生枠の管理を受け取る
	explicit VFXTrailLayer(VFXPlaySystem& _playSystem) : VFXSlotLayer{ _playSystem } {}
	~VFXTrailLayer() override = default;

	// 種類の値の表を返す
	const ParamClassTable& GetParamTable() const override { return Param::Detail::Table<VFXTrailLayerParam>(); }
	// 種類の値の先頭のアドレスを返す
	void* GetParam() override { return &param; }
	// 覚えておく点の数を返す
	std::uint32_t GetBufferElementCount() const override;
	// 今の値を届ける
	void Apply(const VFXLayerSetting& _setting) override;
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	// 帯の種類の負荷を返す
	VFXCost MeasureCost() override;
#endif

protected:
	// 帯の種類を登録する
	bool RegisterKind(const VFXLayerSetting& _setting) override;
	// 帯の種類の登録を外す
	void UnregisterKind() override;
	// 帯の再生を始める
	VFXHandle PlayKind(const Transform& _transform) override;
	// 今の位置の左右の点を足す
	void OnUpdate(VFXHandle _handle, VFXLayerFrame& _frame) override;

private:
	// 今の値からVFXPlaySystemへ渡す設定を作る
	VFXMeshDesc MakeDesc(const VFXLayerSetting& _setting) const;

private:
	VFXTrailLayerParam param{}; // 帯の値
	VFXMeshKindHandle kind{}; // 登録した種類
};
