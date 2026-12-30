#pragma once
#include <vector>
#include "../../Core/Handle/VFXHandle.h"
#include "../../Math/TSMath.h"
#include "VFXLayer.h"

class VFXPlaySystem;

// VFXPlaySystemの再生枠を借りる種類の土台 借りた枠の番号の管理だけを持つ
// どの登録の関数を使うかは継いだクラスが書くので ここは種類を知らない
class VFXSlotLayer : public VFXLayer
{
public:
	// 再生枠の管理を受け取る
	explicit VFXSlotLayer(VFXPlaySystem& _playSystem) : playSystem{ _playSystem } {}
	~VFXSlotLayer() override = default;

	// 種類を登録して枠の番号の置き場を用意する
	bool Register(const VFXLayerSetting& _setting) override;
	// 種類の登録を外す
	void Unregister() override;
	// 空いている番号で再生を始める
	int Play(const Transform& _transform) override;
	// 位置と色を届けて1フレーム進める
	bool Update(int _number, VFXLayerFrame& _frame) override;
	// 番号の再生を止める
	bool Stop(int _number, bool _immediate) override;

protected:
	// VFXPlaySystemへ種類を登録する 失敗したらfalse
	virtual bool RegisterKind(const VFXLayerSetting& _setting) = 0;
	// VFXPlaySystemから種類の登録を外す
	virtual void UnregisterKind() = 0;
	// VFXPlaySystemで再生を始める
	virtual VFXHandle PlayKind(const Transform& _transform) = 0;
	// 進める直前に呼ばれる _frameを書き換えると位置と倍率と色が変わる
	virtual void OnUpdate([[maybe_unused]] VFXHandle _handle, [[maybe_unused]] VFXLayerFrame& _frame) {}
	// 止めた後も残りが消えるまで続くか
	virtual bool HasAfterglow() const { return true; }
	// 色のrgbに強さを掛ける
	static Vector4 ScaleColor(const Vector4& _color, float _brightness);

protected:
	VFXPlaySystem& playSystem; // 再生枠の管理 非所有

private:
	std::vector<VFXHandle> handles{}; // 借りている枠 空いている所は無効
};
