#include <string>
#include "BlackboardLoader.h"

bool BlackboardLoader::Load(const JSONDocument& _document, int _object, BlackboardLayoutData& _outLayout, std::string& _outError)
{

	if (_object < 0 || _object >= static_cast<int>(_document.values.size()) || _document.values[_object].kind != JSONParamKind::Object)
	{
		_outError = "Blackboardの並びがObjectではありません";
		return false;
	}

	// 一時的な並びへ読んで全部成功した時だけ出力へ移す
	BlackboardLayoutData layout{};

	// 名前と初期値の組を順に読む
	for (int child{ _document.values[_object].firstChild }; child >= 0; child = _document.values[child].nextSibling)
	{
		const JSONParam& param{ _document.values[child] };
		// 同じ名前が二つあると番号が決まらないので断る
		for (const std::string& name : layout.keyNames)
		{
			if (name == param.key)
			{
				_outError = "Blackboardに同じ名前が2つあります Key : " + param.key;
				return false;
			}
		}

		BlackboardValue value{};
		if (param.kind == JSONParamKind::Bool) value = param.boolean;
		else if (param.kind == JSONParamKind::Number) value = static_cast<float>(param.number);
		else if (param.kind == JSONParamKind::Array)
		{
			// 数3つのArrayはvector3として読む
			float elements[3]{};
			int count{ 0 };
			for (int element{ param.firstChild }; element >= 0; element = _document.values[element].nextSibling)
			{
				if (count >= 3 || _document.values[element].kind != JSONParamKind::Number)
				{
					count = -1; // 4つ目があるか数でない物が混ざっている
					break;
				}
				elements[count] = static_cast<float>(_document.values[element].number);
				count++;
			}

			if (count != 3)
			{
				_outError = "BlackboardのArrayは数3つでなければなりません Key : " + param.key;
				return false;
			}
			value = Vector3{ elements[0], elements[1], elements[2] };
		}
		else
		{
			_outError = "Blackboardの初期値に使えるのは真偽と数と数3つのArrayだけです Key : " + param.key;
			return false;
		}
		layout.keyNames.push_back(param.key);
		layout.defaultValues.push_back(value);
	}
	_outLayout = layout;
	return true;
}
