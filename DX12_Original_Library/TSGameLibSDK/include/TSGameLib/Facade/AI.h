#pragma once
#include "../Math/TSMath.h"
#include "../File/FileType.h"
#include "../AI/AIType.h"

// 敵などの判断に使うビヘイビアツリーとBlackboardの機能を提供する
namespace AI 
{
	// JSONの文書からBlackboardを作る
	BlackboardHandle CreateBlackboard(const JSONDocument& _document);
	// Blackboardを破棄する
	bool DestroyBlackboard(BlackboardHandle _handle);
	// Blackboardのキーの名前を番号へ変える
	int FindBlackboardKey(BlackboardHandle _handle, const char* _name);
	// Blackboardへ真偽を書く
	bool SetBlackboardBool(BlackboardHandle _handle, int _key, bool _value);
	// Blackboardへ数を書く
	bool SetBlackboardFloat(BlackboardHandle _handle, int _key, float _value);
	// Blackboardへ位置や向きを書く
	bool SetBlackboardVector3(BlackboardHandle _handle, int _key, const Vector3& _value);
	// Blackboardから真偽を読む
	bool GetBlackboardBool(BlackboardHandle _handle, int _key, bool& _outValue);
	// Blackboardから数を読む
	bool GetBlackboardFloat(BlackboardHandle _handle, int _key, float& _outValue);
	// Blackboardから位置や向きを読む
	bool GetBlackboardVector3(BlackboardHandle _handle, int _key, Vector3& _outValue);

	// 行動の関数を名前で登録する
	bool RegisterAction(const char* _name, BehaviorActionFunction _function);
	// JSONの文書から木を作る
	BehaviorTreeHandle CreateBehaviorTree(const JSONDocument& _document);
	// 木を破棄する
	bool DestroyBehaviorTree(BehaviorTreeHandle _handle);
	// 木を実行する個体を作る
	BehaviorAgentHandle CreateAgent(BehaviorTreeHandle _tree, std::uint64_t _userData, BlackboardHandle _sharedBlackboard = {});
	// 個体を破棄する
	bool DestroyAgent(BehaviorAgentHandle _handle);
	// 個体の自分用のBlackboardを返す
	BlackboardHandle GetAgentBlackboard(BehaviorAgentHandle _handle);
	// 個体の木を1回分進める
	bool UpdateAgent(BehaviorAgentHandle _handle, float _deltaTime);

	// 開発用の画面に出す個体の名前と 選ばれた時に付ける印の位置と半径を渡す 動く個体は毎フレーム呼ぶ Releaseでは何もしない
	void SetAgentDebugInfo(BehaviorAgentHandle _handle, const char* _name, const Vector3& _position = {}, float _radius = 0.0f);
}
