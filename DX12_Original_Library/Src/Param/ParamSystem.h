#pragma once
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>
#include "../File/FileSystem.h"
#include "ParamInternalType.h"

class DebugUISystem;

// 値の調整機能の実体 個体の登録と画面と保存を受け持つ
class ParamSystem
{
public:
	// 個体を登録して種類のファイルの値を入れる
	void Register(const ParamClassTable& _table, void* _owner, const std::string& _kindName);
	// 個体の登録を外す
	void Unregister(const void* _owner);
	// 調整用のWindowを出す
	void Draw(DebugUISystem& _debugUI);
	// 個体の値の欄だけを開いているWindowへ出す 変わったらtrue 専用の欄で出す値の名前は_hiddenNamesへ渡す
	bool DrawValues(DebugUISystem& _debugUI, void* _owner, std::initializer_list<std::string_view> _hiddenNames = {});
	// 個体の値がファイルから入ったかを返す
	ParamFileState GetFileState(const void* _owner);
	// 個体の今の値を種類のファイルへ保存する
	bool Save(void* _owner);
	// 個体の値を同じ種類の全部の個体へ写す
	void CopyToSameKind(const void* _owner);
	// 個体の値をコードに書いた最初の値へ戻す
	void ResetToInitial(void* _owner);
	// 一定の間隔でファイルの更新時刻を見て変わっていたら読み直す
	void Update(float _deltaTime);

private:
	// 個体が入っているまとまりを探す 無ければnullptr
	ParamGroup* FindGroup(const void* _owner);
	// まとまりのファイルを読んで中身を持つ
	void LoadFile(ParamGroup& _group);
	// 個体1つ分の欄を出す
	void DrawOwner(DebugUISystem& _debugUI, const ParamGroup& _group, void* _owner);
	// 値1つ分の欄を出す 並びは折りたたみの中に全部出す 変わったらtrue
	bool DrawEntry(DebugUISystem& _debugUI, const ParamEntry& _entry, void* _owner);

private:
	std::vector<ParamGroup> groups{}; // 種類ごとのまとまり
	FileSystem fileSystem{}; // JSONの読み書きに使う
	std::string filter{}; // 絞り込みの文字
	float reloadTimer{ 0.0f }; // 前に更新時刻を見てからの時間
	void (*pendingPress)(void* _owner) { nullptr }; // 押されたボタンの関数 Windowを出し終えてから呼ぶ
	void* pendingOwner{ nullptr }; // 押されたボタンの個体
};
