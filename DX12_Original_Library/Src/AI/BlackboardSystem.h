#pragma once
#include <stack>
#include <vector>
#include <string>
#include "../Core/Handle/BlackboardHandle.h"
#include "../File/FileType.h"
#include "BlackboardInternalType.h"

class DebugUISystem;

// Blackboardの生成・読み書き・破棄を管理する
class BlackboardSystem
{
public:
	BlackboardSystem() = default;
	~BlackboardSystem() = default;

	BlackboardSystem(const BlackboardSystem& _other) = delete;
	BlackboardSystem& operator=(const BlackboardSystem& _other) = delete;

	// 台帳の初期化
	void Setup();

	// 台帳と全部のBlackboardを破棄する
	void Shutdown();

	// 並びを登録して番号を返す
	int RegisterLayout(const BlackboardLayoutData& _layout);

	// 並びを使い終えたことを伝える
	void ReleaseLayout(int _layout);

	// 登録済みの並びを取り出す
	const BlackboardLayoutData* LookupLayout(int _layout) const;

	// 登録済みの並びからBlackboardを作る
	BlackboardHandle Create(int _layout);

	// JSONの文書からBlackboardを作る
	BlackboardHandle Create(const JSONDocument& _document);

	// Blackboardを破棄する
	bool Destroy(BlackboardHandle _handle);

	// 個体が使い始めたことを数える
	bool AddUse(BlackboardHandle _handle);

	// 個体が使い終えたことを数える
	bool RemoveUse(BlackboardHandle _handle);

	// キーの名前を番号へ変える
	int FindKey(BlackboardHandle _handle, const char* _name);

	// 真偽を書く
	bool SetBool(BlackboardHandle _handle, int _key, bool _value);

	// 数を書く
	bool SetFloat(BlackboardHandle _handle, int _key, float _value);

	// 位置や向きを書く
	bool SetVector3(BlackboardHandle _handle, int _key, const Vector3& _value);

	// 真偽を読む
	bool GetBool(BlackboardHandle _handle, int _key, bool& _outValue);

	// 数を読む
	bool GetFloat(BlackboardHandle _handle, int _key, float& _outValue);

	// 位置や向きを読む
	bool GetVector3(BlackboardHandle _handle, int _key, Vector3& _outValue);

	// 世代付きハンドルからBlackboardのデータを取り出す
	BlackboardData* Lookup(BlackboardHandle _handle);

	// キーの名前と値の表を出す 開いているWindowの中で呼ぶ
	void Draw(DebugUISystem& _debugUI, const std::string& _name, BlackboardHandle _handle);

private:
	// キーの値を取り出す
	BlackboardValue* LookupValue(BlackboardHandle _handle, int _key);

	// 値を書く共通の処理
	bool SetValue(BlackboardHandle _handle, int _key, const BlackboardValue& _value);

private:
	std::vector<BlackboardSlot> slots{}; // Blackboardの台帳
	std::stack<int> freeList{}; // 破棄されて空いたBlackboardの席
	std::vector<BlackboardLayoutData> layouts{}; // 並びの台帳
	std::stack<int> layoutFreeList{}; // 使われなくなって空いた並びの席
};
