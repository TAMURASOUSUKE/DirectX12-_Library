#pragma once
#include <string>
#include <type_traits>
#include "../Param/ParamType.h"

// 値の調整機能をユーザーに提供する

// 値を調整するクラスの先頭に1かいだけ書く引数はクラスの名前
#define TS_CLASS(className) \
	using TSParamOwner = className; \
	static inline const bool tsParamClassRegistered{Param::Detail::SetClassName<TSParamOwner>(#className)};

// 変数と最初の値へ戻す関数を宣言する 下のマクロの中で使う部品 ユーザーは直接書かない
#define TS_PARAM_DECLARE(type, name, ...) \
	std::type_identity_t<type> name{ __VA_ARGS__ }; \
	static void TSParamReset_##name(void* _owner) \
	{ \
		const std::type_identity_t<type> tsParamInitial{ __VA_ARGS__ }; \
		Param::Detail::AssignValue(static_cast<TSParamOwner*>(_owner)->name, tsParamInitial); \
	}

// 調整する変数を宣言する 型 名前 最初の値の順
#define TS_PARAM(type, name, ...) \
	TS_PARAM_DECLARE(type, name, __VA_ARGS__) \
	static inline const bool tsParamRegistered_##name{ Param::Detail::AddEntry<TSParamOwner, std::type_identity_t<type>, &TSParamOwner::name>(#name, &TSParamReset_##name) };

// 最小と最大つきの変数を宣言する 型 名前 最小 最大 最初の値の順 intとfloatだけ
#define TS_PARAM_RANGE(type, name, min, max, ...) \
	TS_PARAM_DECLARE(type, name, __VA_ARGS__) \
	static inline const bool tsParamRegistered_##name{ Param::Detail::AddRangeEntry<TSParamOwner, std::type_identity_t<type>, &TSParamOwner::name>(#name, &TSParamReset_##name, static_cast<float>(min), static_cast<float>(max)) };

// 色として調整するVector4を宣言する 名前 最初の値の順
#define TS_PARAM_COLOR(name, ...) \
	TS_PARAM_DECLARE(Vector4, name, __VA_ARGS__) \
	static inline const bool tsParamRegistered_##name{ Param::Detail::AddColorEntry<TSParamOwner, Vector4, &TSParamOwner::name>(#name, &TSParamReset_##name) };

// 選択肢から選ぶenumを宣言する 型 名前 最初の値 選択肢の名前の順 enumの値は0から順に並べる
#define TS_PARAM_ENUM(type, name, initial, ...) \
	TS_PARAM_DECLARE(type, name, initial) \
	static inline const bool tsParamRegistered_##name{ Param::Detail::AddEnumEntry<TSParamOwner, std::type_identity_t<type>, &TSParamOwner::name>(#name, &TSParamReset_##name, { __VA_ARGS__ }) };

// 押すとメンバ関数を呼ぶボタンを出す 引数は関数の名前
#define TS_BUTTON(function) \
	static void TSParamPress_##function(void* _owner) \
	{ \
		static_cast<TSParamOwner*>(_owner)->function(); \
	} \
	static inline const bool tsParamRegistered_##function{ Param::Detail::AddButton<TSParamOwner>(#function, &TSParamPress_##function) };

// マクロが中で呼ぶ部品 ユーザーが呼ぶ必要はない
namespace Param::Detail
{
	// 個体を登録する
	void RegisterInstance(const ParamClassTable& _table, void* _owner, const std::string& _kindName);
}

namespace Param
{
	// 個体を登録して種類のファイルの値を入れる 種類の名前を省くとクラス名を使う 同じ名前の個体が同じ種類になる
	template <typename Owner> void Register(Owner* _owner, const std::string& _kindName = {})
	{
		Detail::RegisterInstance(Detail::Table<Owner>(), _owner, _kindName);
	}

	// 登録を外す 個体を消す前やプールへ戻す時に呼ぶ
	void Unregister(const void* _owner);
}
