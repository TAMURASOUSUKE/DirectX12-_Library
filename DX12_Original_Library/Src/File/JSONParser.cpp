#include <charconv>
#include <cmath>
#include <format>
#include <utility>
#include "JSONReader.h"
#include "JSONParser.h"

namespace
{
	// 文字列を"で囲みエスケープして足す
	void WriteString(std::string& _out, const std::string& _value)
	{
		_out += '"';
		for (const char c : _value)
		{
			switch (c)
			{
			case '"': _out += "\\\""; break;
			case '\\': _out += "\\\\"; break;
			case '\b': _out += "\\b"; break;
			case '\f': _out += "\\f"; break;
			case '\n': _out += "\\n"; break;
			case '\r': _out += "\\r"; break;
			case '\t': _out += "\\t"; break;
			default:
				// 特殊な制御文字はJSON内に書いてはならないので0埋めした\u ＋ 16進数4桁に変換する
				if (static_cast<unsigned char>(c) < 0x20) _out += std::format("\\u{:04x}", static_cast<unsigned int>(static_cast<unsigned char>(c)));
				else _out += c; // 普通の文字は追加
				break;
			}
		}
		_out += '"';
	}

	// 値を書く
	bool WriteValue(const JSONDocument& _document, int _index, int _depth, std::string& _out, std::string& _error)
	{
		const JSONParam& value{ _document.values[_index] };
		switch (value.kind)
		{
		case JSONParamKind::Null: _out += "null"; return true;
		case JSONParamKind::Bool: _out += value.boolean ? "true" : "false"; return true;
		case JSONParamKind::String: WriteString(_out, value.text); return true;
		case JSONParamKind::Number:
		{
			if (!std::isfinite(value.number))
			{
				_error = "無限大か非数はJSONに書けません";
				return false;
			}

			// 読み直すと同じdoubleに戻る短い形で書く
			char buffer[32]{};
			const std::to_chars_result result{ std::to_chars(buffer, buffer + sizeof(buffer), value.number) };
			_out.append(buffer, result.ptr);
			return true;
		}
		case JSONParamKind::Array:
		case JSONParamKind::Object:
		{
			const bool isObject{ value.kind == JSONParamKind::Object };
			if (value.firstChild < 0)
			{
				_out += isObject ? "{}" : "[]";
				return true;
			}
			_out += isObject ? "{\n" : "[\n";
			for (int child{ value.firstChild }; child >= 0; child = _document.values[child].nextSibling)
			{
				_out.append(static_cast<size_t>(_depth + 1), '\t');
				if (isObject)
				{
					WriteString(_out, _document.values[child].key);
					_out += ": ";
				}
				if (!WriteValue(_document, child, _depth + 1, _out, _error)) return false;
				if (_document.values[child].nextSibling >= 0) _out += ',';
				_out += '\n';
			}
			_out.append(static_cast<size_t>(_depth), '\t');
			_out += isObject ? '}' : ']';
			return true;
		}
		}
		_error = "値の種類が正しくありません";
		return false;
	}
}

bool JSONParser::Parse(std::string_view _text, JSONDocument& _outDocument, std::string& _outError)
{
	// 一時的な文書へ組み立てて成功した時だけ出力へ移す
	JSONDocument temporaryDocument{};
	std::string temporaryError{};
	JSONReader reader{ _text, temporaryDocument, temporaryError };
	if (!reader.ReadDocument())
	{
		_outError = std::move(temporaryError);
		return false;
	}
	_outDocument = std::move(temporaryDocument);
	return true;
}

bool JSONParser::Stringify(const JSONDocument& _document, std::string& _outText, std::string& _outError)
{
	if (_document.values.empty())
	{
		_outError = "文書が空です";
		return false;
	}
	std::string temporaryText{};
	if (!WriteValue(_document, 0, 0, temporaryText, _outError)) return false;
	temporaryText += '\n';
	_outText = std::move(temporaryText);
	return true;
}
