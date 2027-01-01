#pragma once
#include "../../Core/Handle/VFXMeshKindHandle.h"
#include "../../Graphics/GraphicsType.h"
#include "VFXQuadLayerParam.h"
#include "VFXSlotLayer.h"

// 板を1枚出す種類
class VFXQuadLayer : public VFXSlotLayer
{
public:
	// 再生枠の管理を受け取る
	explicit VFXQuadLayer(VFXPlaySystem& _playSystem) : VFXSlotLayer{ _playSystem } {}
	~VFXQuadLayer() override = default;

	// 種類の値の表を返す
	const ParamClassTable& GetParamTable() const override { return Param::Detail::Table<VFXQuadLayerParam>(); }
	// 種類の値の先頭のアドレスを返す
	void* GetParam() override { return &param; }
	// 今の値を届ける
	void Apply(const VFXLayerSetting& _setting) override;
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	// 板の種類の負荷を返す
	VFXCost MeasureCost() override;
#endif

protected:
	// 板の種類を登録する
	bool RegisterKind(const VFXLayerSetting& _setting) override;
	// 板の種類の登録を外す
	void UnregisterKind() override;
	// 板の再生を始める
	VFXHandle PlayKind(const Transform& _transform) override;
	// 進み具合で大きさと不透明度を変える
	void OnUpdate(VFXHandle _handle, VFXLayerFrame& _frame) override;
	// 板は止めたらすぐ消える
	bool HasAfterglow() const override { return false; }

private:
	// 今の値からVFXPlaySystemへ渡す設定を作る
	VFXMeshDesc MakeDesc(const VFXLayerSetting& _setting) const;

private:
	VFXQuadLayerParam param{}; // 板の値
	VFXMeshKindHandle kind{}; // 登録した種類
};
