#include <string>
#include "AIInternalConstant.h"
#include "BehaviorTreeLoader.h"

namespace {
	// Objectの中から名前で探して種類があっているときだけ番号を返す
	int FindMemberOfKind(const JSONDocument& _document, int _object, std::string_view _key, JSONParamKind _kind)
	{
		const int index{ _document.FindMember(_object, _key) };
		if (index < 0) return -1;
		if (_document.values[index].kind != _kind) return -1;
		return index;
	}

	// JSONのconditionを読む _isParentSelectorは後ろの兄弟を中断できる置き場所かどうか
	bool ReadCondition(const JSONDocument& _document, int _jsonIndex, bool _isParentSelector, const BlackboardLayoutData& _layout, BehaviorTreeData& _tree,
		BehaviorCondition& _outCondition, std::string& _outError)
	{
		if (_document.values[_jsonIndex].kind != JSONParamKind::Object)
		{
			_outError = "conditionがObjectではありません";
			return false;
		}

		BehaviorCondition condition{};
		// 見るBBは書かなければ自分用
		const int scopeIndex{ _document.FindMember(_jsonIndex, "scope") };
		if (scopeIndex >= 0)
		{
			// 文字列でない時はtextが空なので下の比較のどれにも合わず失敗
			const std::string& scope{ _document.values[scopeIndex].text };
			if (scope == "Own") condition.scope = BehaviorScopeKind::Own;
			else if (scope == "Shared") condition.scope = BehaviorScopeKind::Shared;
			else
			{
				_outError = "conditionのscopeが正しくありません Scope : " + scope;
				return false;
			}
		}
		const int keyIndex{ FindMemberOfKind(_document, _jsonIndex, "key", JSONParamKind::String) };
		if (keyIndex < 0)
		{
			_outError = "conditionにkeyの文字列がありません";
			return false;
		}
		const std::string& keyName{ _document.values[keyIndex].text };
		// 比べ方
		const int compareIndex{ FindMemberOfKind(_document, _jsonIndex, "compare", JSONParamKind::String) };
		if (compareIndex < 0)
		{
			_outError = "conditionにcompareの文字列がありません Key : " + keyName;
			return false;
		}

		const std::string& compare{ _document.values[compareIndex].text };
		if (compare == "==") condition.compare = BehaviorCompareKind::Equal;
		else if (compare == "!=") condition.compare = BehaviorCompareKind::NotEqual;
		else if (compare == "<") condition.compare = BehaviorCompareKind::Less;
		else if (compare == "<=") condition.compare = BehaviorCompareKind::LessEqual;
		else if (compare == ">") condition.compare = BehaviorCompareKind::Greater;
		else if (compare == ">=") condition.compare = BehaviorCompareKind::GreaterEqual;
		else
		{
			_outError = "conditionのcompareが正しくありません Compare : " + compare;
			return false;
		}

		// 比べる相手の値(条件に使えるのは真偽と数だけ)
		const int valueIndex{ _document.FindMember(_jsonIndex, "value") };
		if (valueIndex >= 0 && _document.values[valueIndex].kind == JSONParamKind::Bool) condition.value = _document.values[valueIndex].boolean;
		else if (valueIndex >= 0 && _document.values[valueIndex].kind == JSONParamKind::Number) condition.value = static_cast<float>(_document.values[valueIndex].number);
		else
		{
			_outError = "conditionのvalueは真偽か数でなければなりません Key : " + keyName;
			return false;
		}

		const bool isEquality{ condition.compare == BehaviorCompareKind::Equal || condition.compare == BehaviorCompareKind::NotEqual };
		if (condition.value.index() == BLACKBOARD_BOOL_INDEX && !isEquality)
		{
			_outError = "真偽のキーには==か!=しか使えません Key : " + keyName;
			return false;
		}

		if (condition.scope == BehaviorScopeKind::Own)
		{
			// 自分用のキーは木のJSONのBBにあるので名前をここで番号へ変えて型も確かめる
			for (std::size_t i{ 0 }; i < _layout.keyNames.size(); i++)
			{
				if (_layout.keyNames[i] == keyName) condition.key = static_cast<int>(i);
			}
			if (condition.key < 0)
			{
				_outError = "conditionのkeyがblackboardにありません Key : " + keyName;
				return false;
			}
			if (_layout.defaultValues[condition.key].index() != condition.value.index())
			{
				_outError = "conditionのvalueがキーの型と合っていません Key : " + keyName;
				return false;
			}
		}
		else
		{
			// 群れ用のBBは個体を作るときに渡されるので名前と型だけを木に覚える
			for (std::size_t i{ 0 }; i < _tree.sharedKeys.size(); i++)
			{
				if (_tree.sharedKeys[i].name != keyName) continue;
				if (_tree.sharedKeys[i].valueIndex != condition.value.index())
				{
					_outError = "同じ群れ用のキーを別の型で比べています Key : " + keyName;
					return false;
				}
				condition.key = static_cast<int>(i);
			}
			if (condition.key < 0)
			{
				condition.key = static_cast<int>(_tree.sharedKeys.size());
				_tree.sharedKeys.push_back({ keyName, condition.value.index() });
			}
		}

		// 中断の仕方は書かなければnone
		const int abortIndex{ _document.FindMember(_jsonIndex, "abort") };
		if (abortIndex >= 0)
		{
			// 文字列出ない時はtextが空なので下の比較のどれも合わず失敗
			const std::string& abort{ _document.values[abortIndex].text };
			if (abort == "None") condition.abort = BehaviorAbortKind::None;
			else if (abort == "Self") condition.abort = BehaviorAbortKind::Self;
			else if (abort == "LowerPriority") condition.abort = BehaviorAbortKind::LowerPriority;
			else if (abort == "Both") condition.abort = BehaviorAbortKind::Both;
			else
			{
				_outError = "conditionのabortが正しくありません Abort : " + abort;
				return false;
			}
		}

		// 後ろの兄弟を中断できるのは親がSelectorの時だけ
		const bool isLowerPriorityAbort{ condition.abort == BehaviorAbortKind::LowerPriority || condition.abort == BehaviorAbortKind::Both };
		if (isLowerPriorityAbort && !_isParentSelector)
		{
			_outError = "LowerPriorityとBothは親がSelectorのノードにしか使えません Key : " + keyName;
			return false;
		}
		condition.isEnabled = true;
		_outCondition = condition;
		return true;
	}

	// JSONのノード1つを読んで木の配列へ足す 子も続けて読む 戻り値は足したノードの番号で失敗は-1
	int BuildNode(const JSONDocument& _document, int _jsonIndex, int _parent, int _depth, const BlackboardLayoutData& _layout,
		const std::vector<BehaviorAction>& _actions, BehaviorTreeData& _tree, std::string& _outError)
	{
		if (_depth >= MAX_BEHAVIOR_DEPTH)
		{
			_outError = "木の入れ子が深すぎます";
			return -1;
		}
		if (_document.values[_jsonIndex].kind != JSONParamKind::Object)
		{
			_outError = "ノードがObjectではありません";
			return -1;
		}

		// typeの文字列からノードの種類を決める
		const int typeIndex{ FindMemberOfKind(_document, _jsonIndex, "type", JSONParamKind::String) };
		if (typeIndex < 0)
		{
			_outError = "ノードにtypeの文字列がありません";
			return -1;
		}
		const std::string& type{ _document.values[typeIndex].text };

		BehaviorNode node{};
		node.parent = _parent;
		if (type == "Selector") node.kind = BehaviorNodeKind::Selector;
		else if (type == "Sequence") node.kind = BehaviorNodeKind::Sequence;
		else if (type == "Action") node.kind = BehaviorNodeKind::Action;
		else
		{
			_outError = "ノードのtypeが正しくありません Type : " + type;
			return -1;
		}

		// 条件はついているときだけ読む
		const int conditionIndex{ _document.FindMember(_jsonIndex, "condition") };
		if (conditionIndex >= 0)
		{
			const bool isParentSelector{ _parent >= 0 && _tree.nodes[_parent].kind == BehaviorNodeKind::Selector };
			if (!ReadCondition(_document, conditionIndex, isParentSelector, _layout, _tree, node.condition, _outError)) return -1; // ログはoutErrorが引き受ける
		}

		if (node.kind == BehaviorNodeKind::Action)
		{
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
			// 名前は開発用の画面で見分けるためだけに使うので書かなくてもよい
			const int displayNameIndex{ FindMemberOfKind(_document, _jsonIndex, "name", JSONParamKind::String) };
			if (displayNameIndex >= 0) node.name = _document.values[displayNameIndex].text;
#endif

			// 名前から登録済みの行動を探して番号で持つ
			const int nameIndex{ FindMemberOfKind(_document, _jsonIndex, "name", JSONParamKind::String) };
			if (nameIndex < 0)
			{
				_outError = "Actionにnameの文字列がありません";
				return -1;
			}
			const std::string& name{ _document.values[nameIndex].text };
			for (std::size_t i{ 0 }; i < _actions.size(); i++)
			{
				if (_actions[i].name == name) node.action = static_cast<int>(i);
			}
			// 名前の打ち間違いは実行時ではなく読み込みで止める
			if (node.action < 0)
			{
				_outError = "登録されていない行動です Name : " + name;
				return -1;
			}
			_tree.nodes.push_back(node);
			return static_cast<int>(_tree.nodes.size()) - 1;
		}

		// SelectorとSequenceは子の並びを持つ
		const int childrenIndex{ FindMemberOfKind(_document, _jsonIndex, "children", JSONParamKind::Array) };
		if (childrenIndex < 0)
		{
			_outError = "SelectorかSequenceにchildrenのArrayがありません";
			return -1;
		}

		// 自分を先に置いてから子を置く
		const int selfIndex{ static_cast<int>(_tree.nodes.size()) };
		_tree.nodes.push_back(node);

		int previousChild{ -1 }; // 直前に置いた子
		for (int child{ _document.values[childrenIndex].firstChild }; child >= 0; child = _document.values[child].nextSibling)
		{
			const int childNode{ BuildNode(_document, child, selfIndex, _depth + 1, _layout, _actions, _tree, _outError) };
			if (childNode < 0) return -1;
			// 最初の子は親のfirstChildへ二番目からは前の子のnextSiblingへつなぐ　子を置くと配列が伸びて場所を変えないように番号で引く
			if (previousChild < 0) _tree.nodes[selfIndex].firstChild = childNode;
			else _tree.nodes[previousChild].nextSibling = childNode;
			previousChild = childNode;
		}
		return selfIndex;
	}
}

bool BehaviorTreeLoader::Load(const JSONDocument& _document, const BlackboardLayoutData& _layout, const std::vector<BehaviorAction>& _actions, BehaviorTreeData& _outTree,
	std::string& _outError)
{
	// 一番外側はrootを持つObject
	if (_document.values.empty() || _document.values[0].kind != JSONParamKind::Object)
	{
		_outError = "木のJSONの一番外側がObjectではありません";
		return false;
	}

	const int rootIndex{ FindMemberOfKind(_document, 0, "root", JSONParamKind::Object) };
	if (rootIndex < 0)
	{
		_outError = "木のJSONにrootのObjectがありません";
		return false;
	}

	// 一時的にな木へ組み立てて全部成功した時だけ出力へ移す
	BehaviorTreeData tree{};
	if (BuildNode(_document, rootIndex, -1, 0, _layout, _actions, tree, _outError) < 0) return false;
	_outTree = tree;
	return true;
}
