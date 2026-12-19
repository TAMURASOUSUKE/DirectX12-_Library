#include "../Param/ParamSystem.h"
#include "ParamInternal.h"
#include "Param.h"

namespace
{
	ParamSystem paramSystem{}; // 値の調整機能を持ったクラス
}

ParamSystem& ParamInternal::GetSystem()
{
	return paramSystem;
}

void Param::Detail::RegisterInstance(const ParamClassTable& _table, void* _owner, const std::string& _kindName)
{
	paramSystem.Register(_table, _owner, _kindName);
}

void Param::Unregister(const void* _owner)
{
	paramSystem.Unregister(_owner);
}

// DebugとProfileだけで動かす Releaseでは何もしない
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)

void ParamInternal::BeginFrame(float _deltaTime)
{
	paramSystem.Update(_deltaTime);
}

#else

void ParamInternal::BeginFrame(float)
{}

#endif
