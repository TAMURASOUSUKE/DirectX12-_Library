#include "CurveEditorInternalConstant.h"
#include "CurveHistory.h"

void CurveHistory::Reset(const Curve& _curve)
{
	states.clear();
	states.push_back(_curve);
	current = 0;
}

void CurveHistory::Record(const Curve& _curve)
{
	if (states.empty())
	{
		Reset(_curve);
		return;
	}
	if (states[current] == _curve) return;

	states.resize(current + 1); // やり直しの分を消す
	states.push_back(_curve);
	if (states.size() > CURVE_HISTORY_CAPACITY) states.erase(states.begin()); // 古い形から捨てる
	current = states.size() - 1;
}

bool CurveHistory::Undo(Curve& _outCurve)
{
	if (!CanUndo()) return false;
	current--;
	_outCurve = states[current];
	return true;
}

bool CurveHistory::Redo(Curve& _outCurve)
{
	if (!CanRedo()) return false;
	current++;
	_outCurve = states[current];
	return true;
}
