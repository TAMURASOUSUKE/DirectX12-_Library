#pragma once
#include <cstdint>
#include "../../Graphics/VFXCostInternalType.h"
#include "../../Param/ParamType.h"
#include "VFXLayerInternalType.h"

// 層の種類1つ分の共通の窓口
// 種類を足す時は このクラスを継いだクラスを1つ作り VFXLayerRegistry.cppの表へ1行足す
class VFXLayer
{
public:
	VFXLayer() = default;
	virtual ~VFXLayer() = default;

	// Paramへアドレスを渡すのでコピー代入禁止
	VFXLayer(const VFXLayer& _other) = delete;
	VFXLayer& operator=(const VFXLayer& _other) = delete;

	// 種類の値の表を返す Paramへの登録と欄と保存に使う
	virtual const ParamClassTable& GetParamTable() const = 0;
	// 種類の値の先頭のアドレスを返す
	virtual void* GetParam() = 0;
	// Bufferの大きさを決める値を返す 変わったら枠を作り直す Bufferが無い種類は0のまま
	virtual std::uint32_t GetBufferElementCount() const { return 0; }

	// 枠を用意する 失敗したら何も残さずfalse
	virtual bool Register(const VFXLayerSetting& _setting) = 0;
	// 枠を返す 再生中の物はその場で終わる
	virtual void Unregister() = 0;
	// 枠を作り直さずに今の値を届ける 再生中の物にも効かせる
	virtual void Apply(const VFXLayerSetting& _setting) = 0;

	// 再生を始めて番号を返す 空いている枠が無ければ-1
	virtual int Play(const Transform& _transform) = 0;
	// 1フレーム進めて描画へ登録する 終わったらfalse _frameは種類が書き換えてよい
	virtual bool Update(int _number, VFXLayerFrame& _frame) = 0;
	// 止める _immediateでなければ余韻を残す 余韻が続くならtrue
	virtual bool Stop(int _number, bool _immediate) = 0;

#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	// 負荷を返す 見ている間は毎フレーム呼ぶ 測れない種類は空のまま
	virtual VFXCost MeasureCost() { return VFXCost{}; }
#endif
};
