#pragma once
#include <cstddef>
#include <vector>
#include "../Math/Curve/Curve.h"

// カーブの編集を元に戻すために前の形を溜めるクラス
class CurveHistory
{
public:
	CurveHistory() = default;
	~CurveHistory() = default;

	// 溜めた物を捨てて今の形から始める
	void Reset(const Curve& _curve);
	// 今の番号の形と違う時だけ足す 戻した後に足すとやり直しの分は消える
	void Record(const Curve& _curve);
	// 1つ前の形を書き込む 無ければfalse
	bool Undo(Curve& _outCurve);
	// 戻す前の形を書き込む 無ければfalse
	bool Redo(Curve& _outCurve);

	// 1つ前の形があるか
	bool CanUndo() const { return current > 0; }
	// 戻す前の形があるか
	bool CanRedo() const { return current + 1 < states.size(); }

private:
	std::vector<Curve> states{}; // 溜めた形 古い順
	std::size_t current{ 0 }; // 今の形の番号
};
