#include <utility>
#include "../AI/BlackboardSystem.h"
#include "../AI/BehaviorTreeSystem.h"
#include "AIInternal.h"
#include "AI.h"

namespace 
{
	BlackboardSystem blackboardSystem{}; // Blackboard管理システム
	BehaviorTreeSystem behaviorTreeSystem{}; // ビヘイビアツリー管理システム
}

void AIInternal::Initialize()
{
	// ビヘイビアツリーがBBを使うのでBBを先に初期化する
	blackboardSystem.Setup();
	behaviorTreeSystem.Setup(&blackboardSystem);
}

void AIInternal::Finish()
{
	// 初期化と逆の順で終了する
	behaviorTreeSystem.Shutdown();
	blackboardSystem.Shutdown();
}

BehaviorTreeSystem& AIInternal::GetBehaviorTreeSystem()
{
	return behaviorTreeSystem;
}

BlackboardHandle AI::CreateBlackboard(const JSONDocument& _document)
{
	return blackboardSystem.Create(_document);
}

bool AI::DestroyBlackboard(BlackboardHandle _handle)
{
	return blackboardSystem.Destroy(_handle);
}

int AI::FindBlackboardKey(BlackboardHandle _handle, const char* _name)
{
	return blackboardSystem.FindKey(_handle, _name);
}

bool AI::SetBlackboardBool(BlackboardHandle _handle, int _key, bool _value)
{
	return blackboardSystem.SetBool(_handle, _key, _value);
}

bool AI::SetBlackboardFloat(BlackboardHandle _handle, int _key, float _value)
{
	return blackboardSystem.SetFloat(_handle, _key, _value);
}

bool AI::SetBlackboardVector3(BlackboardHandle _handle, int _key, const Vector3& _value)
{
	return blackboardSystem.SetVector3(_handle, _key, _value);
}

bool AI::GetBlackboardBool(BlackboardHandle _handle, int _key, bool& _outValue)
{
	return blackboardSystem.GetBool(_handle, _key, _outValue);
}

bool AI::GetBlackboardFloat(BlackboardHandle _handle, int _key, float& _outValue)
{
	return blackboardSystem.GetFloat(_handle, _key, _outValue);
}

bool AI::GetBlackboardVector3(BlackboardHandle _handle, int _key, Vector3& _outValue)
{
	return blackboardSystem.GetVector3(_handle, _key, _outValue);
}

bool AI::RegisterAction(const char* _name, BehaviorActionFunction _function)
{
	return behaviorTreeSystem.RegisterAction(_name, std::move(_function));
}

BehaviorTreeHandle AI::CreateBehaviorTree(const JSONDocument& _document)
{
	return behaviorTreeSystem.CreateTree(_document);
}

bool AI::DestroyBehaviorTree(BehaviorTreeHandle _handle)
{
	return behaviorTreeSystem.DestroyTree(_handle);
}

BehaviorAgentHandle AI::CreateAgent(BehaviorTreeHandle _tree, std::uint64_t _userData, BlackboardHandle _sharedBlackboard)
{
	return behaviorTreeSystem.CreateAgent(_tree, _userData, _sharedBlackboard);
}

bool AI::DestroyAgent(BehaviorAgentHandle _handle)
{
	return behaviorTreeSystem.DestroyAgent(_handle);
}

BlackboardHandle AI::GetAgentBlackboard(BehaviorAgentHandle _handle)
{
	return behaviorTreeSystem.GetBlackboard(_handle);
}

bool AI::UpdateAgent(BehaviorAgentHandle _handle, float _deltaTime)
{
	return behaviorTreeSystem.UpdateAgent(_handle, _deltaTime);
}

void AI::SetAgentDebugInfo(BehaviorAgentHandle _handle, const char* _name, const Vector3& _position, float _radius)
{
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
	behaviorTreeSystem.SetAgentDebugInfo(_handle, _name, _position, _radius);
#endif
}
