#include <string>
#include "../DebugUI/DebugUISystem.h"
#include "../Core/Handle/HandlePacking.h"
#include "../Debug/DebugLogs.h"
#include "AIInternalConstant.h"
#include "BlackboardLoader.h"
#include "BlackboardSystem.h"

void BlackboardSystem::Setup()
{
	Shutdown();
	slots.reserve(MAX_BLACKBOARD_COUNT);
}

void BlackboardSystem::Shutdown()
{
	slots.clear();
	while (!freeList.empty())
	{
		freeList.pop();
	}
	layouts.clear();
	while (!layoutFreeList.empty())
	{
		layoutFreeList.pop();
	}
}

int BlackboardSystem::RegisterLayout(const BlackboardLayoutData& _layout)
{
	int index{ 0 };
	if (!layoutFreeList.empty())
	{
		index = layoutFreeList.top(); // 空いた席を再利用する
		layoutFreeList.pop();
		layouts[index] = _layout;
	}
	else
	{
		index = static_cast<int>(layouts.size()); // 空きがないなら新しく作る
		layouts.push_back(_layout);
	}
	layouts[index].useCount = 1; // 登録した側が使っている分
	return index;
}

void BlackboardSystem::ReleaseLayout(int _layout)
{
	if (_layout < 0 || _layout >= static_cast<int>(layouts.size())) return;
	if (layouts[_layout].useCount <= 0) return; // すでに空いている数
	layouts[_layout].useCount--;

	// 誰も使っていない並びは席を空ける
	if (layouts[_layout].useCount == 0)
	{
		layouts[_layout] = BlackboardLayoutData{};
		layoutFreeList.push(_layout);
	}
}

const BlackboardLayoutData* BlackboardSystem::LookupLayout(int _layout) const
{
	if (_layout < 0 || _layout >= static_cast<int>(layouts.size())) return nullptr;
	if (layouts[_layout].useCount <= 0) return nullptr; // 空いている席
	return &layouts[_layout];
}

BlackboardHandle BlackboardSystem::Create(int _layout)
{
	if (!LookupLayout(_layout))
	{
		DEBUG_LOG_ERROR("Blackboardの作成に無効な並びが渡されました\n");
		return BlackboardHandle{};
	}

	// 新しく確保できるか再利用できるか
	const bool canRegister{ !freeList.empty() || slots.size() < MAX_BLACKBOARD_COUNT };
	DEBUG_ASSERT(canRegister && "Blackboardの登録上限に達しました\n"); // 致命的なエラーなのでデバッグ時に止める
	if (!canRegister) return BlackboardHandle{};

	BlackboardData blackboard{};
	blackboard.layout = _layout;
	blackboard.values = layouts[_layout].defaultValues; // 並びの初期値を入れておく
	blackboard.changedAt.assign(blackboard.values.size(), 0); // どのキーもまだ書き換えられていない
	layouts[_layout].useCount++; // このBlackboardが並びを使っている分

	int index{ 0 };
	if (!freeList.empty())
	{
		index = freeList.top(); // 破棄された席を再利用する
		freeList.pop();
		slots[index].data = blackboard;
	}
	else
	{
		index = static_cast<int>(slots.size()); // 空きがないなら新しく作る
		slots.push_back({ blackboard, 0 }); // 新しく確保したので世代は0
	}
	return BlackboardHandle{ PassKey{}, Pack(index, static_cast<int>(slots[index].generation)) };
}

BlackboardHandle BlackboardSystem::Create(const JSONDocument& _document)
{
	// 部品に読見込みを任せて理由を受け取ってログを出す
	BlackboardLayoutData layout{};
	std::string error{};
	if(!BlackboardLoader::Load(_document, 0, layout, error))
	{
		DEBUG_LOG_ERROR("Blackboardの読み込みに失敗しました Reason : {}\n", error);
		return BlackboardHandle{};
	}
	const int layoutIndex{ RegisterLayout(layout) };
	const BlackboardHandle handle{ Create(layoutIndex) };
	// 登録した分を返す
	ReleaseLayout(layoutIndex);
	return handle;
}

bool BlackboardSystem::Destroy(BlackboardHandle _handle)
{
	BlackboardData* blackboard{ Lookup(_handle) };
	if (!blackboard)
	{
		DEBUG_LOG_ERROR("不正なハンドルが渡されました\n");
		return false;
	}
	// 個体が見ているBlackboardを消すと個体が無い値を読むことになるので断る
	if (blackboard->useCount > 0)
	{
		DEBUG_LOG_ERROR("個体が使っているBlackboardの破棄は断ります UseCount : {}\n", blackboard->useCount);
		return false;
	}

	ReleaseLayout(blackboard->layout);
	const int index{ UnpackIndex(_handle.GetRaw(PassKey{})) };
	slots[index].data = BlackboardData{};
	slots[index].generation = NextGeneration(slots[index].generation); // 世代を上げて破棄前のハンドルを使えなくする
	freeList.push(index);
	return true;
}

bool BlackboardSystem::AddUse(BlackboardHandle _handle)
{
	BlackboardData* blackboard{ Lookup(_handle) };
	if (!blackboard) return false;
	blackboard->useCount++;
	return true;
}

bool BlackboardSystem::RemoveUse(BlackboardHandle _handle)
{
	BlackboardData* blackboard{ Lookup(_handle) };
	if (!blackboard) return false;
	if (blackboard->useCount > 0) blackboard->useCount--;
	return true;
}

int BlackboardSystem::FindKey(BlackboardHandle _handle, const char* _name)
{
	const BlackboardData* blackboard{ Lookup(_handle) };
	if (!blackboard || !_name) return -1;
	// 名前の比較はここで1回だけ行い以後は返した番号で配列を引く
	const BlackboardLayoutData& layout{ layouts[blackboard->layout] };
	for (std::size_t i{ 0 }; i < layout.keyNames.size(); i++)
	{
		if (layout.keyNames[i] == _name) return static_cast<int>(i);
	}
	return -1;
}

bool BlackboardSystem::SetBool(BlackboardHandle _handle, int _key, bool _value)
{
	return SetValue(_handle, _key, BlackboardValue{ _value });
}

bool BlackboardSystem::SetFloat(BlackboardHandle _handle, int _key, float _value)
{
	return SetValue(_handle, _key, BlackboardValue{ _value });
}

bool BlackboardSystem::SetVector3(BlackboardHandle _handle, int _key, const Vector3& _value)
{
	return SetValue(_handle, _key, BlackboardValue{ _value });
}

bool BlackboardSystem::GetBool(BlackboardHandle _handle, int _key, bool& _outValue)
{
	const BlackboardValue* value{ LookupValue(_handle, _key) };
	if (!value || value->index() != BLACKBOARD_BOOL_INDEX) return false;
	_outValue = std::get<bool>(*value);
	return true;
}

bool BlackboardSystem::GetFloat(BlackboardHandle _handle, int _key, float& _outValue)
{
	const BlackboardValue* value{ LookupValue(_handle, _key) };
	if (!value || value->index() != BLACKBOARD_FLOAT_INDEX) return false;
	_outValue = std::get<float>(*value);
	return true;
}

bool BlackboardSystem::GetVector3(BlackboardHandle _handle, int _key, Vector3& _outValue)
{
	const BlackboardValue* value{ LookupValue(_handle, _key) };
	if (!value || value->index() != BLACKBOARD_VECTOR3_INDEX) return false;
	_outValue = std::get<Vector3>(*value);
	return true;
}

BlackboardData* BlackboardSystem::Lookup(BlackboardHandle _handle)
{
	if (!_handle.IsValid())
	{
		DEBUG_LOG_ERROR("渡されたハンドルが不正です\n");
		return nullptr;
	}

	int packed{ _handle.GetRaw(PassKey{}) };
	int index{ UnpackIndex(packed) };
	if (index < 0 || index >= static_cast<int>(slots.size()))
	{
		DEBUG_LOG_ERROR("ハンドルに範囲外のサイズが渡されました\n");
		return nullptr; // 範囲チェック
	}

	BlackboardSlot& slot{ slots[index] };
	// 世代チェック
	if (UnpackGen(packed) != static_cast<int>(slot.generation))
	{
		DEBUG_LOG_WARNING("世代が異なります\n");
		return nullptr; // 世代チェック
	}
	return &slot.data; // 実体を返す
}

#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
void BlackboardSystem::Draw(DebugUISystem& _debugUI, const std::string& _name, BlackboardHandle _handle)
{
	const BlackboardData* blackboard{ Lookup(_handle) };
	if (!blackboard) return;

	const BlackboardLayoutData& layout{ layouts[blackboard->layout] };
	_debugUI.Text(_name);
	_debugUI.Table(_name, { "キー", "値" }, static_cast<int>(blackboard->values.size()), [&](int _row)
		{
			_debugUI.Text(layout.keyNames[_row]);
			_debugUI.NextColumn();

			// 写しを変えてSetValueを通す 直接書くと書き換えの回数が進まず条件の中断が動かない 型を足した時にEditが無ければここでコンパイルが止まる
			BlackboardValue value{ blackboard->values[_row] };
			const bool isChanged{ std::visit([&](auto& _current) { return _debugUI.Edit("##値", _current); }, value) };
			if (isChanged) SetValue(_handle, _row, value);
		});
}
#endif

BlackboardValue* BlackboardSystem::LookupValue(BlackboardHandle _handle, int _key)
{
	BlackboardData* blackboard{ Lookup(_handle) };
	if (!blackboard) return nullptr;
	if (_key < 0 || _key >= static_cast<int>(blackboard->values.size()))
	{
		DEBUG_LOG_ERROR("Blackboardのキーが範囲外です Key : {}\n", _key);
		return nullptr;
	}
	return &blackboard->values[_key];
}

bool BlackboardSystem::SetValue(BlackboardHandle _handle, int _key, const BlackboardValue& _value)
{
	BlackboardData* blackboard{ Lookup(_handle) };
	if (!blackboard) return false;
	if (_key < 0 || _key >= static_cast<int>(blackboard->values.size()))
	{
		DEBUG_LOG_ERROR("Blackboardのキーが範囲外です Key : {}\n", _key);
		return false;
	}
	BlackboardValue& current{ blackboard->values[_key] };
	// キーの型は並びの初期値で決まっていて後から変えられない
	if (current.index() != _value.index())
	{
		DEBUG_LOG_ERROR("Blackboardのキーと型が違う値が渡されました Key : {}\n", _key);
		return false;
	}

	// 前と同じ値なら何もしない
	bool isSame{ false };
	if (current.index() == BLACKBOARD_BOOL_INDEX) isSame = std::get<bool>(current) == std::get<bool>(_value);
	else if (current.index() == BLACKBOARD_FLOAT_INDEX) isSame = std::get<float>(current) == std::get<float>(_value);
	else if (current.index() == BLACKBOARD_VECTOR3_INDEX)
	{
		const Vector3& a{ std::get<Vector3>(current) };
		const Vector3& b{ std::get<Vector3>(_value) };
		isSame = a == b;
	}
	if (isSame) return true;

	current = _value;
	// 書き換えの回数を一つすすめてこのキーが何回目の書き換えで変わったかを覚える 複数の個体が同じBBを見ても消しあわないようにするため見る側は前に見た回数より大きいキーを変わった物として扱う
	blackboard->changeCount++;
	blackboard->changedAt[_key] = blackboard->changeCount;
	return true;
}
