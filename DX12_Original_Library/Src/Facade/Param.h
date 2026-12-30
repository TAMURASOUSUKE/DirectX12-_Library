#pragma once
#include <string>
#include "../Param/ParamMacro.h"

// 値の調整機能をユーザーに提供する 値の宣言はParamMacro.hのTS_CLASSとTS_PARAMなどのマクロで書く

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
