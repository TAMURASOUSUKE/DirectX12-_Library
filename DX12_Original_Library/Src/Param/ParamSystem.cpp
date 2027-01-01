#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <iterator>
#include <vector>
#include "../Core/TextEncoding.h"
#include "../Debug/DebugLogs.h"
#include "../DebugUI/DebugUISystem.h"
#include "ParamInternalConstant.h"
#include "ParamSystem.h"

namespace
{
	// UTF-8のパスをUTF-16へ変える そのまま渡すと日本語の名前が別の文字として読まれる
	std::filesystem::path ToPath(const std::string& _filePath)
	{
		return TextEncoding::ToUtf16(_filePath);
	}

	// 数の並びをJSONの配列として足す
	void AddNumbers(JSONDocument& _document, int _parent, std::string_view _key, std::initializer_list<float> _values)
	{
		const int array{ _document.AddArray(_parent, _key) };
		for (float value : _values)
		{
			_document.AddNumber(array, "", value);
		}
	}

	// JSONの配列から数を決まった個数だけ読む 配列でない時と数が足りない時はfalse
	bool ReadNumbers(const JSONDocument& _document, int _array, float* _outValues, int _count)
	{
		if (_array < 0 || _document.values[_array].kind != JSONParamKind::Array) return false;

		int child{ _document.values[_array].firstChild };
		for (int i{ 0 }; i < _count; i++)
		{
			if (child < 0 || _document.values[child].kind != JSONParamKind::Number) return false;
			_outValues[i] = static_cast<float>(_document.values[child].number);
			child = _document.values[child].nextSibling;
		}
		return true;
	}

	// JSONのObjectから名前の数を1つ読む 無い時と数でない時はfalse
	bool ReadMemberNumber(const JSONDocument& _document, int _object, std::string_view _key, float& _outValue)
	{
		const int member{ _document.FindMember(_object, _key) };
		if (member < 0 || _document.values[member].kind != JSONParamKind::Number) return false;
		_outValue = static_cast<float>(_document.values[member].number);
		return true;
	}

	// 値1つをJSONへ足す 型で振り分けるのはここ
	void SaveValue(JSONDocument& _document, int _parent, std::string_view _key, const ParamEntry& _entry, const void* _element)
	{
		switch (_entry.kind)
		{
		case ParamValueKind::Int:
			_document.AddNumber(_parent, _key, *static_cast<const int*>(_element));
			break;
		case ParamValueKind::Long:
			_document.AddNumber(_parent, _key, *static_cast<const long*>(_element));
			break;
		case ParamValueKind::Float:
			_document.AddNumber(_parent, _key, *static_cast<const float*>(_element));
			break;
		case ParamValueKind::Double:
			_document.AddNumber(_parent, _key, *static_cast<const double*>(_element));
			break;
		case ParamValueKind::Bool:
			_document.AddBool(_parent, _key, *static_cast<const bool*>(_element));
			break;
		case ParamValueKind::Char:
			_document.AddString(_parent, _key, std::string_view{ static_cast<const char*>(_element), 1 });
			break;
		case ParamValueKind::String:
			_document.AddString(_parent, _key, *static_cast<const std::string*>(_element));
			break;
		case ParamValueKind::Enum:
			_document.AddNumber(_parent, _key, _entry.readEnum(_element));
			break;
		case ParamValueKind::Vector2:
		{
			const Vector2& value{ *static_cast<const Vector2*>(_element) };
			AddNumbers(_document, _parent, _key, { value.x, value.y });
			break;
		}
		case ParamValueKind::Vector3:
		{
			const Vector3& value{ *static_cast<const Vector3*>(_element) };
			AddNumbers(_document, _parent, _key, { value.x, value.y, value.z });
			break;
		}
		case ParamValueKind::Vector4:
		case ParamValueKind::Color:
		{
			const Vector4& value{ *static_cast<const Vector4*>(_element) };
			AddNumbers(_document, _parent, _key, { value.x, value.y, value.z, value.w });
			break;
		}
		case ParamValueKind::Transform:
		{
			const Transform& transform{ *static_cast<const Transform*>(_element) };
			const Vector3 position{ transform.GetPosition() };
			const Quaternion rotation{ transform.GetRotation() };
			const Vector3 scale{ transform.GetScale() };
			const int object{ _document.AddObject(_parent, _key) };
			AddNumbers(_document, object, "position", { position.x, position.y, position.z });
			AddNumbers(_document, object, "rotation", { rotation.x, rotation.y, rotation.z, rotation.w });
			AddNumbers(_document, object, "scale", { scale.x, scale.y, scale.z });
			break;
		}
		case ParamValueKind::Curve:
		{
			// 手で書き換える時に何の数か分かるように キー1つを名前つきのObjectにする
			const int array{ _document.AddArray(_parent, _key) };
			for (const CurveKey& key : static_cast<const Curve*>(_element)->GetKeys())
			{
				const int object{ _document.AddObject(array, "") };
				_document.AddNumber(object, "time", key.time);
				_document.AddNumber(object, "value", key.value);
				_document.AddNumber(object, "inTangent", key.inTangent);
				_document.AddNumber(object, "outTangent", key.outTangent);
			}
			break;
		}
		default:
			break;
		}
	}

	// 読んだ数を最小と最大か選択肢の番号に収める 収まっている時はそのまま返す
	double LimitNumber(const ParamEntry& _entry, double _number)
	{
		if (!_entry.hasRange && _entry.items.empty()) return _number;

		// 最小と最大はfloatで持っているのでfloatにそろえて比べる
		const float minValue{ _entry.hasRange ? _entry.minValue : 0.0f };
		const float maxValue{ _entry.hasRange ? _entry.maxValue : static_cast<float>(_entry.items.size() - 1) };
		const float number{ static_cast<float>(_number) };
		if (number >= minValue && number <= maxValue) return _number;

		const float limited{ number < minValue ? minValue : maxValue };
		DEBUG_LOG_WARNING("{} の {} は範囲の外なので {} に直しました\n", _entry.name, _number, limited);
		return limited;
	}

	// JSONの値1つを変数へ入れる 型が合わない時は変数を変えずにfalse
	bool LoadValue(const JSONDocument& _document, int _index, const ParamEntry& _entry, void* _element)
	{
		const JSONParam& param{ _document.values[_index] };
		const bool isNumber{ param.kind == JSONParamKind::Number };
		switch (_entry.kind)
		{
		case ParamValueKind::Int:
			if (isNumber) *static_cast<int*>(_element) = static_cast<int>(LimitNumber(_entry, param.number));
			return isNumber;
		case ParamValueKind::Long:
			if (isNumber) *static_cast<long*>(_element) = static_cast<long>(param.number);
			return isNumber;
		case ParamValueKind::Float:
			if (isNumber) *static_cast<float*>(_element) = static_cast<float>(LimitNumber(_entry, param.number));
			return isNumber;
		case ParamValueKind::Double:
			if (isNumber) *static_cast<double*>(_element) = param.number;
			return isNumber;
		case ParamValueKind::Enum:
			if (isNumber) _entry.writeEnum(_element, static_cast<int>(LimitNumber(_entry, param.number)));
			return isNumber;
		case ParamValueKind::Bool:
			if (param.kind != JSONParamKind::Bool) return false;
			*static_cast<bool*>(_element) = param.boolean;
			return true;
		case ParamValueKind::Char:
			if (param.kind != JSONParamKind::String || param.text.size() != 1) return false;
			*static_cast<char*>(_element) = param.text[0];
			return true;
		case ParamValueKind::String:
			if (param.kind != JSONParamKind::String) return false;
			*static_cast<std::string*>(_element) = param.text;
			return true;
		case ParamValueKind::Vector2:
		{
			float values[2]{};
			if (!ReadNumbers(_document, _index, values, 2)) return false;
			*static_cast<Vector2*>(_element) = Vector2{ values[0], values[1] };
			return true;
		}
		case ParamValueKind::Vector3:
		{
			float values[3]{};
			if (!ReadNumbers(_document, _index, values, 3)) return false;
			*static_cast<Vector3*>(_element) = Vector3{ values[0], values[1], values[2] };
			return true;
		}
		case ParamValueKind::Vector4:
		case ParamValueKind::Color:
		{
			float values[4]{};
			if (!ReadNumbers(_document, _index, values, 4)) return false;
			*static_cast<Vector4*>(_element) = Vector4{ values[0], values[1], values[2], values[3] };
			return true;
		}
		case ParamValueKind::Transform:
		{
			// 3つとも読めた時だけ入れる 途中まで入った半端な状態を作らない
			float position[3]{};
			float rotation[4]{};
			float scale[3]{};
			if (param.kind != JSONParamKind::Object) return false;
			if (!ReadNumbers(_document, _document.FindMember(_index, "position"), position, 3)) return false;
			if (!ReadNumbers(_document, _document.FindMember(_index, "rotation"), rotation, 4)) return false;
			if (!ReadNumbers(_document, _document.FindMember(_index, "scale"), scale, 3)) return false;

			Transform& transform{ *static_cast<Transform*>(_element) };
			transform.SetPosition(Vector3{ position[0], position[1], position[2] });
			transform.SetRotation(Quaternion{ rotation[0], rotation[1], rotation[2], rotation[3] });
			transform.SetScale(Vector3{ scale[0], scale[1], scale[2] });
			return true;
		}
		case ParamValueKind::Curve:
		{
			// キーが全部読めた時だけ入れる 1つでも合わなければ今のカーブを残す
			if (param.kind != JSONParamKind::Array) return false;
			std::vector<CurveKey> keys{};
			for (int child{ param.firstChild }; child >= 0; child = _document.values[child].nextSibling)
			{
				CurveKey key{};
				if (!ReadMemberNumber(_document, child, "time", key.time)) return false;
				if (!ReadMemberNumber(_document, child, "value", key.value)) return false;
				if (!ReadMemberNumber(_document, child, "inTangent", key.inTangent)) return false;
				if (!ReadMemberNumber(_document, child, "outTangent", key.outTangent)) return false;
				keys.push_back(key);
			}
			return static_cast<Curve*>(_element)->SetKeys(keys); // 並べ替えと 有限でない数や同じ時間の検査はカーブが行う
		}
		default:
			return false;
		}
	}

	// 個体の値を全部JSONへ書き出す
	void SaveOwner(JSONDocument& _document, const ParamClassTable& _table, void* _owner)
	{
		const int root{ _document.AddObject(-1, "") };
		for (const ParamEntry& entry : _table.entries)
		{
			if (entry.kind == ParamValueKind::Button) continue;
			if (entry.container == ParamContainerKind::Single)
			{
				SaveValue(_document, root, entry.name, entry, entry.element(_owner, 0));
				continue;
			}

			const int array{ _document.AddArray(root, entry.name) };
			const std::size_t count{ entry.count(_owner) };
			for (std::size_t i{ 0 }; i < count; i++)
			{
				SaveValue(_document, array, "", entry, entry.element(_owner, i));
			}
		}
	}

	// 読み込んだファイルの値を個体へ入れる 合わない値は知らせて飛ばし残りを続ける
	void LoadOwner(const ParamGroup& _group, void* _owner)
	{
		const JSONDocument& document{ _group.document };
		if (document.values.empty() || document.values[0].kind != JSONParamKind::Object)
		{
			DEBUG_LOG_WARNING("{} の一番外側がObjectではないので読みません\n", _group.filePath);
			return;
		}

		for (const ParamEntry& entry : _group.table->entries)
		{
			if (entry.kind == ParamValueKind::Button) continue;

			const int member{ document.FindMember(0, entry.name) };
			if (member < 0)
			{
				DEBUG_LOG_WARNING("{} に {} がありません 今の値のまま続けます\n", _group.filePath, entry.name);
				continue;
			}
			if (entry.container == ParamContainerKind::Single)
			{
				if (!LoadValue(document, member, entry, entry.element(_owner, 0))) DEBUG_LOG_WARNING("{} の {} は型が違います 今の値のまま続けます\n", _group.filePath, entry.name);
				continue;
			}
			if (document.values[member].kind != JSONParamKind::Array)
			{
				DEBUG_LOG_WARNING("{} の {} は並びではありません 今の値のまま続けます\n", _group.filePath, entry.name);
				continue;
			}

			// vectorはファイルの数に合わせる 数を変えられない並びは入る分だけ読む
			std::size_t fileCount{ 0 };
			for (int child{ document.values[member].firstChild }; child >= 0; child = document.values[child].nextSibling)
			{
				fileCount++;
			}
			if (entry.resize) entry.resize(_owner, fileCount);
			const std::size_t ownCount{ entry.count(_owner) };
			if (fileCount != ownCount) DEBUG_LOG_WARNING("{} の {} は数が違います 入る分だけ読みます\n", _group.filePath, entry.name);

			int child{ document.values[member].firstChild };
			for (std::size_t i{ 0 }; i < ownCount && child >= 0; i++)
			{
				if (!LoadValue(document, child, entry, entry.element(_owner, i))) DEBUG_LOG_WARNING("{} の {} の {} 番は型が違います 今の値のまま続けます\n", _group.filePath, entry.name, i);
				child = document.values[child].nextSibling;
			}
		}

		// 表に無い名前がファイルに残っていたら知らせる
		for (int child{ document.values[0].firstChild }; child >= 0; child = document.values[child].nextSibling)
		{
			const std::string& key{ document.values[child].key };
			const bool isKnown{ std::any_of(_group.table->entries.begin(), _group.table->entries.end(), [&key](const ParamEntry& _entry) { return _entry.name == key; }) };
			if (!isKnown) DEBUG_LOG_WARNING("{} の {} は今のクラスに無い値です 読まずに続けます\n", _group.filePath, key);
		}
	}
}

void ParamSystem::Register(const ParamClassTable& _table, void* _owner, const std::string& _kindName)
{
	if (!_owner)
	{
		DEBUG_LOG_ERROR("値の調整へ空の個体が渡されました\n");
		return;
	}

	const std::string& kindName{ _kindName.empty() ? _table.className : _kindName };
	if (kindName.empty())
	{
		DEBUG_LOG_ERROR("種類の名前がありません クラスにTS_CLASSを書いてください\n");
		return;
	}

	// 外し忘れた古い登録が残っていると別のクラスの表で触ってしまうので先に外す
	if (FindGroup(_owner))
	{
		DEBUG_LOG_WARNING("{} の個体は登録済みです 前の登録を外して登録し直します\n", kindName);
		Unregister(_owner);
	}

	// 探している種類の名前があるかをグループ配列の中から調べる
	auto group{ std::find_if(groups.begin(), groups.end(), [&kindName](const ParamGroup& _group) { return _group.kindName == kindName; }) };
	if (group == groups.end())
	{
		// 初めての種類なのでまとまりを作ってファイルを1回読む
		ParamGroup newGroup{};
		newGroup.kindName = kindName;
		newGroup.filePath = PARAM_DIRECTORY + kindName + PARAM_EXTENSION;
		newGroup.table = &_table;
		LoadFile(newGroup);
		groups.push_back(std::move(newGroup));
		group = std::prev(groups.end()); // 末尾の要素のイテレータを持たせることで最新の場所を持たせる
	}
	else if (group->table != &_table)
	{
		// 表が違う個体を混ぜると値の位置がずれてメモリを壊す
		DEBUG_LOG_ERROR("{} は別のクラスが使っている種類の名前です 登録しません\n", kindName);
		return;
	}

	group->owners.push_back(_owner);
	if (group->hasDocument) LoadOwner(*group, _owner);
}

void ParamSystem::Unregister(const void* _owner)
{
	ParamGroup* group{ FindGroup(_owner) };
	if (!group) return;

	// 押されたボタンを呼ぶ前に個体が消える時は呼ばない
	if (pendingOwner == _owner)
	{
		pendingPress = nullptr;
		pendingOwner = nullptr;
	}

	// 画面の番号が入れ替わらないように並びを保って消す まとまりは読んだファイルの中身を使い回すために残す
	std::erase(group->owners, _owner);
}

ParamFileState ParamSystem::GetFileState(const void* _owner)
{
	const ParamGroup* group{ FindGroup(_owner) };
	if (!group) return ParamFileState::None;
	if (group->hasDocument) return ParamFileState::Loaded;

	std::error_code error{};
	return std::filesystem::exists(ToPath(group->filePath), error) ? ParamFileState::Broken : ParamFileState::None;
}

ParamGroup* ParamSystem::FindGroup(const void* _owner)
{
	for (ParamGroup& group : groups)
	{
		if (std::find(group.owners.begin(), group.owners.end(), _owner) != group.owners.end()) return &group;
	}
	return nullptr;
}

bool ParamSystem::Save(void* _owner)
{
	ParamGroup* group{ FindGroup(_owner) };
	if (!group) return false;

	JSONDocument document{};
	SaveOwner(document, *group->table, _owner);
	if (!fileSystem.WriteJSON(group->filePath.c_str(), document)) return false;

	// 自分で書いた分を書き換えと見なさないように時刻を覚え直す
	std::error_code error{};
	group->lastWriteTime = std::filesystem::last_write_time(ToPath(group->filePath), error);
	group->document = std::move(document);
	group->hasDocument = true;
	return true;
}

void ParamSystem::CopyToSameKind(const void* _owner)
{
	ParamGroup* group{ FindGroup(_owner) };
	if (!group) return;

	for (void* other : group->owners)
	{
		if (other == _owner) continue;
		for (const ParamEntry& entry : group->table->entries)
		{
			if (entry.copy) entry.copy(other, _owner);
		}
	}
}

void ParamSystem::ResetToInitial(void* _owner)
{
	ParamGroup* group{ FindGroup(_owner) };
	if (!group) return;

	for (const ParamEntry& entry : group->table->entries)
	{
		if (entry.reset) entry.reset(_owner);
	}
}

void ParamSystem::LoadFile(ParamGroup& _group)
{
	// 無いファイルを読むとエラーのログが出るので先に調べる 最初の保存の前は無いのが普通
	std::error_code error{};
	_group.hasDocument = false;
	if (!std::filesystem::exists(ToPath(_group.filePath), error)) return;

	_group.lastWriteTime = std::filesystem::last_write_time(ToPath(_group.filePath), error);
	_group.hasDocument = fileSystem.LoadJSON(_group.filePath.c_str(), _group.document);
}

void ParamSystem::Update(float _deltaTime)
{
	reloadTimer += _deltaTime;
	if (reloadTimer < PARAM_RELOAD_INTERVAL) return;
	reloadTimer = 0.0f;

	for (ParamGroup& group : groups)
	{
		std::error_code error{};
		const std::filesystem::file_time_type writeTime{ std::filesystem::last_write_time(ToPath(group.filePath), error) };
		if (error || writeTime == group.lastWriteTime) continue;

		// 書き換えられていたら読み直して同じ種類の全部の個体へ入れる
		LoadFile(group);
		if (!group.hasDocument) continue;
		for (void* owner : group.owners)
		{
			LoadOwner(group, owner);
		}
	}
}

// DebugとProfileだけで動かす Releaseでは何もしない
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)

namespace
{
	// 値1つの欄を出す 型で振り分けるのはここ
	bool DrawValue(DebugUISystem& _debugUI, const std::string& _label, const ParamEntry& _entry, void* _element)
	{
		switch (_entry.kind)
		{
		case ParamValueKind::Int:
			if (_entry.hasRange) return _debugUI.Edit(_label, *static_cast<int*>(_element), static_cast<int>(_entry.minValue), static_cast<int>(_entry.maxValue));
			return _debugUI.Edit(_label, *static_cast<int*>(_element));
		case ParamValueKind::Float:
			if (_entry.hasRange) return _debugUI.Edit(_label, *static_cast<float*>(_element), _entry.minValue, _entry.maxValue);
			return _debugUI.Edit(_label, *static_cast<float*>(_element));
		case ParamValueKind::Long:
			return _debugUI.Edit(_label, *static_cast<long*>(_element));
		case ParamValueKind::Double:
			return _debugUI.Edit(_label, *static_cast<double*>(_element));
		case ParamValueKind::Bool:
			return _debugUI.Edit(_label, *static_cast<bool*>(_element));
		case ParamValueKind::Char:
			return _debugUI.Edit(_label, *static_cast<char*>(_element));
		case ParamValueKind::String:
			return _debugUI.Edit(_label, *static_cast<std::string*>(_element));
		case ParamValueKind::Vector2:
			return _debugUI.Edit(_label, *static_cast<Vector2*>(_element));
		case ParamValueKind::Vector3:
			return _debugUI.Edit(_label, *static_cast<Vector3*>(_element));
		case ParamValueKind::Vector4:
			return _debugUI.Edit(_label, *static_cast<Vector4*>(_element));
		case ParamValueKind::Color:
			return _debugUI.EditColor(_label, *static_cast<Vector4*>(_element));
		case ParamValueKind::Transform:
			return _debugUI.Edit(_label, *static_cast<Transform*>(_element));
		case ParamValueKind::Curve:
			return _debugUI.Edit(_label, *static_cast<Curve*>(_element));
		case ParamValueKind::Enum:
		{
			// 選択肢の名前がある時は選ぶ欄 無い時は数の欄で出す
			int index{ _entry.readEnum(_element) };
			const bool isChanged{ _entry.items.empty() ? _debugUI.Edit(_label, index) : _debugUI.Select(_label, index, _entry.items) };
			if (isChanged) _entry.writeEnum(_element, index);
			return isChanged;
		}
		default:
			return false;
		}
	}
}

void ParamSystem::Draw(DebugUISystem& _debugUI)
{
	_debugUI.Window(PARAM_WINDOW_NAME, [this, &_debugUI]()
	{
		_debugUI.Edit("絞り込み", filter);
		for (const ParamGroup& group : groups)
		{
			if (group.owners.empty()) continue;

			// 種類ごとに折りたたみ その中に個体ごとの折りたたみを出す
			_debugUI.Tree(group.kindName, [this, &_debugUI, &group]()
			{
				for (std::size_t i{ 0 }; i < group.owners.size(); i++)
				{
					void* owner{ group.owners[i] };
					_debugUI.Tree("[" + std::to_string(i) + "]", [this, &_debugUI, &group, owner]() { DrawOwner(_debugUI, group, owner); });
				}
			});
		}
	});

	// ボタンの関数は個体の登録を変えるかもしれないのでWindowを出し終えてから呼ぶ
	if (pendingPress) pendingPress(pendingOwner);
	pendingPress = nullptr;
	pendingOwner = nullptr;
}

void ParamSystem::DrawOwner(DebugUISystem& _debugUI, const ParamGroup& _group, void* _owner)
{
	if (_debugUI.Button("保存")) Save(_owner);
	_debugUI.SameLine();
	if (_debugUI.Button("同じ種類へ写す")) CopyToSameKind(_owner);
	_debugUI.SameLine();
	if (_debugUI.Button("最初の値へ戻す")) ResetToInitial(_owner);
	_debugUI.Separator();

	for (const ParamEntry& entry : _group.table->entries)
	{
		// 絞り込みが空の時は全部の名前に当たる
		if (entry.name.find(filter) == std::string::npos) continue;
		DrawEntry(_debugUI, entry, _owner);
	}
}

bool ParamSystem::DrawValues(DebugUISystem& _debugUI, void* _owner, std::initializer_list<std::string_view> _hiddenNames)
{
	const ParamGroup* group{ FindGroup(_owner) };
	if (!group) return false;

	bool isChanged{ false };
	for (const ParamEntry& entry : group->table->entries)
	{
		if (std::find(_hiddenNames.begin(), _hiddenNames.end(), entry.name) != _hiddenNames.end()) continue;
		if (DrawEntry(_debugUI, entry, _owner)) isChanged = true;
	}
	return isChanged;
}

bool ParamSystem::DrawEntry(DebugUISystem& _debugUI, const ParamEntry& _entry, void* _owner)
{
	if (_entry.kind == ParamValueKind::Button)
	{
		// ここでは覚えるだけ 呼ぶのはWindowを出し終えてから
		if (_debugUI.Button(_entry.name))
		{
			pendingPress = _entry.press;
			pendingOwner = _owner;
		}
		return false;
	}
	if (_entry.container == ParamContainerKind::Single) return DrawValue(_debugUI, _entry.name, _entry, _entry.element(_owner, 0));

	bool isChanged{ false };
	_debugUI.Tree(_entry.name, [&_debugUI, &_entry, &isChanged, _owner]()
		{
			if (_entry.resize)
			{
				if (_debugUI.Button("追加"))
				{
					_entry.resize(_owner, _entry.count(_owner) + 1);
					isChanged = true;
				}
				_debugUI.SameLine();
				if (_debugUI.Button("末尾を削除") && _entry.count(_owner) > 0)
				{
					_entry.resize(_owner, _entry.count(_owner) - 1);
					isChanged = true;
				}
			}

			// 数を変えた後の数で出す
			const std::size_t count{ _entry.count(_owner) };
			for (std::size_t i{ 0 }; i < count; i++)
			{
				if (DrawValue(_debugUI, "[" + std::to_string(i) + "]", _entry, _entry.element(_owner, i))) isChanged = true;
			}
		});
	return isChanged;
}

#else

void ParamSystem::Draw(DebugUISystem&)
{}

void ParamSystem::DrawOwner(DebugUISystem&, const ParamGroup&, void*)
{}

bool ParamSystem::DrawValues(DebugUISystem&, void*, std::initializer_list<std::string_view>)
{
	return false;
}

bool ParamSystem::DrawEntry(DebugUISystem&, const ParamEntry&, void*)
{
	return false;
}

#endif
