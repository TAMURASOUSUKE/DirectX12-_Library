#include <utility>
#include "FileType.h"

int CSVTable::FindColumn(const char* _columnName) const
{
	// nullptrやから文字列はれつめいとして扱えない
	if (!_columnName || _columnName[0] == '\0') return -1;
	
	// ヘッダーを先頭から探す
	for (std::size_t i = 0; i < headers.size(); i++)
	{
		// 列名は大文字小文字を区別して完全一致で対応
		if (headers[i] == _columnName)
		{
			return static_cast<int>(i);
		}
	}
	return -1;
}


int JSONDocument::AddNull(int _parent, std::string_view _key)
{
	JSONParam value{};
	value.kind = JSONParamKind::Null;
	return Append(_parent, _key, std::move(value));
}

int JSONDocument::AddBool(int _parent, std::string_view _key, bool _value)
{
	JSONParam value{};
	value.kind = JSONParamKind::Bool;
	value.boolean = _value;
	return Append(_parent, _key, std::move(value));
}

int JSONDocument::AddNumber(int _parent, std::string_view _key, double _value)
{
	JSONParam value{};
	value.kind = JSONParamKind::Number;
	value.number = _value;
	return Append(_parent, _key, std::move(value));
}

int JSONDocument::AddString(int _parent, std::string_view _key, std::string_view _value)
{
	JSONParam value{};
	value.kind = JSONParamKind::String;
	value.text = _value;
	return Append(_parent, _key, std::move(value));
}

int JSONDocument::AddArray(int _parent, std::string_view _key)
{
	JSONParam value{};
	value.kind = JSONParamKind::Array;
	return Append(_parent, _key, std::move(value));
}

int JSONDocument::AddObject(int _parent, std::string_view _key)
{
	JSONParam value{};
	value.kind = JSONParamKind::Object;
	return Append(_parent, _key, std::move(value));
}

int JSONDocument::FindMember(int _object, std::string_view _key) const
{
	// サイズチェック番号チェック
	if (_object < 0 || _object >= static_cast<int>(values.size())) return -1;
	if (values[_object].kind != JSONParamKind::Object) return -1; // オブジェクトの中から探すのでそうでなければ失敗

	// 全て探索
	for (int child{ values[_object].firstChild }; child >= 0; child = values[child].nextSibling)
	{
		if (values[child].key == _key) return child;
	}
	return -1;
}

int JSONDocument::Append(int _parent, std::string_view _key, JSONParam&& _value)
{
	// 親が-1なら一番外側の値としておく
	if (_parent == -1)
	{
		if (!values.empty()) return -1; // すでにあるなら失敗
		values.push_back(std::move(_value));
		return 0; // 親になるので0を返す
	}

	// 範囲チェック
	if (_parent < 0 || _parent >= static_cast<int>(values.size())) return -1;

	const JSONParamKind parentKind{ values[_parent].kind }; // 親の種類を取り出す

	// 中に値を入れられるのはこの二つだけなので検査する
	if (parentKind != JSONParamKind::Array && parentKind != JSONParamKind::Object) return -1;
	if (parentKind == JSONParamKind::Object) _value.key = _key;

	const int index{ static_cast<int>(values.size()) };
	values.push_back(std::move(_value));

	// push_backの後は参照が無効になる可能性があるので番号で取り出す
	JSONParam& parent{ values[_parent] };
	if (parent.lastChild < 0) parent.firstChild = index;
	else values[parent.lastChild].nextSibling = index;
	parent.lastChild = index;
	return index;
}
