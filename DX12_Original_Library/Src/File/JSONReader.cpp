#include <format>
#include <system_error>
#include <string>
#include <cstdint>
#include <charconv>
#include <cstdint>
#include "FileInternalConstant.h"
#include "JSONReader.h"

namespace
{
	// コードポイントをUTF-8にして足す
	void AppendUTF8(std::string& _out, std::uint32_t _code)
	{
		// 1byteのASCII文字
		if (_code < 0x80) _out += static_cast<char>(_code);
		// ラテン文字やギリシャ文字などの2byte文字
		else if (_code < 0x800)
		{
			_out += static_cast<char>(0xC0 | (_code >> 6)); // 下位6ビットを捨てて2byte文字の先頭目印付のバイト列と合わせる
			_out += static_cast<char>(0x80 | (_code & 0x3F)); // マスクをかけて下位6bitを切り出して先頭が10のバイト列と合わせる
		}
		// 日本語やハングルなどの3byte文字
		else if (_code < 0x10000)
		{
			_out += static_cast<char>(0xE0 | (_code >> 12)); // 下位12ビットを捨てて3byte文字の先頭目印付のバイト列と合わせる
			_out += static_cast<char>(0x80 | ((_code >> 6) & 0x3F)); // 6ビットを捨ててマスクをかけて下位6bitを切り出して先頭が10のバイト列と合わせる
			_out += static_cast<char>(0x80 | (_code & 0x3F)); // マスクをかけて下位6bitを切り出して先頭が10のバイト列と合わせる
		}
		// 絵文字など番号が 0x10000 以上の 4byte 文字
		else
		{
			_out += static_cast<char>(0xF0 | (_code >> 18)); // 下位18ビットを捨てて4byte文字の先頭目印付のバイト列と合わせる
			_out += static_cast<char>(0x80 | ((_code >> 12) & 0x3F)); // 12ビットを捨ててマスクをかけて下位6bitを切り出して先頭が10のバイト列と合わせる
			_out += static_cast<char>(0x80 | ((_code >> 6) & 0x3F)); // 6ビットを捨ててマスクをかけて下位6bitを切り出して先頭が10のバイト列と合わせる
			_out += static_cast<char>(0x80 | (_code & 0x3F));// マスクをかけて下位6bitを切り出して先頭が10のバイト列と合わせる
		}
	}
}

bool JSONReader::ReadDocument()
{
	// 先頭のBOMは読み飛ばす
	if (text.size() >= 3 && text.substr(0, 3) == "\xEF\xBB\xBF") position = 3;
	SkipSpace();
	if (!ReadValue(-1, std::string_view{}, 0)) return false;
	SkipSpace();
	if (position != text.size()) return Fail("値の後ろに余分な文字があります");
	return true;
}

bool JSONReader::Fail(const char* _reason)
{
	error = std::format("Line : {} {}", line, _reason);
	return false;
}

void JSONReader::SkipSpace()
{
	// 今の位置から解析する文の最期まで回す
	while (position < text.size())
	{
		const char c{ text[position] };
		if (c == '\n') line++;
		// spaceやそれらに該当しないものの時はループを終了
		else if (c != ' ' && c != '\t' && c != '\r') break;
		position++;
	}
}

bool JSONReader::ReadValue(int _parent, std::string_view _key, int _depth)
{
	if (_depth > MAX_DEPTH) return Fail("入れ子が深すぎます");
	if (position >= text.size()) return Fail("値がありません");
	const char c{ text[position] };
	if (c == '{') return ReadObject(_parent, _key, _depth);
	if (c == '[') return ReadArray(_parent, _key, _depth);
	if (c == '"')
	{
		std::string value{};
		if (!ReadString(value)) return false;
		document.AddString(_parent, _key, value);
		return true;
	}
	if (c == '-' || (c >= '0' && c <= '9')) return ReadNumber(_parent, _key);

	if (Match("true"))
	{
		document.AddBool(_parent, _key, true);
		return true;
	}
	if (Match("false"))
	{
		document.AddBool(_parent, _key, false);
		return true;
	}
	if (Match("null"))
	{
		document.AddNull(_parent, _key);
		return true;
	}
	return Fail("値として読めない文字です");
}

bool JSONReader::Match(std::string_view _word)
{
	if (text.substr(position, _word.size()) != _word) return false;
	position += _word.size();
	return true;
}

bool JSONReader::ReadObject(int _parent, std::string_view _key, int _depth)
{
	const int self{ document.AddObject(_parent, _key) };
	position++; // {を飛ばす
	SkipSpace();
	if (position < text.size() && text[position] == '}') // オブジェクトの終わり
	{
		position++;
		return true;
	}

	while (true)
	{
		SkipSpace();
		if (position >= text.size() || text[position] != '"') return Fail("名前の\"がありません");

		std::string key{};
		if (!ReadString(key)) return false;
		SkipSpace();
		if (position >= text.size() || text[position] != ':') return Fail("名前の後ろに:がありません");
		position++;
		SkipSpace();
		if (!ReadValue(self, key, _depth + 1)) return false; // 名前の後ろの値を読む 親は今作ったObject 名前は今読んだkey 深さは1つ深い
		SkipSpace(); // 値の後ろの空白を飛ばして,か}を見られるようにする
		if (position >= text.size()) return Fail("}で閉じられていません");
		if (text[position] == ',') { position++; continue; }
		if (text[position] == '}') { position++; return true; }
		return Fail(",か}がありません");
	}
}

bool JSONReader::ReadArray(int _parent, std::string_view _key, int _depth)
{
	const int self{ document.AddArray(_parent, _key) };
	position++; // [を飛ばす
	SkipSpace();
	if (position < text.size() && text[position] == ']') // 終了
	{
		position++;
		return true;
	} 

	while (true)
	{
		SkipSpace();
		if (!ReadValue(self, std::string_view{}, _depth + 1)) return false;
		SkipSpace();
		if (position >= text.size()) return Fail("]で閉じられていません");
		if (text[position] == ',') { ++position; continue; }
		if (text[position] == ']') { ++position; return true; }
		return Fail(",か]がありません");
	}
}

bool JSONReader::ReadNumber(int _parent, std::string_view _key)
{
	// JSONの数の文法に合う範囲を先に求める
	const std::size_t begin{ position };
	std::size_t p{ position };
	// 文字列の範囲内かつ0-9の中か
	auto isDigit{ [this](std::size_t _p) { return _p < text.size() && text[_p] >= '0' && text[_p] <= '9'; } };
	if (p < text.size() && text[p] == '-') p++;
	if (!isDigit(p)) return Fail("数の形が正しくありません");
	if(text[p] == '0') p++;
	else while (isDigit(p)) p++;

	// 小数点チェック
	if (p < text.size() && text[p] == '.')
	{
		p++;
		if (!isDigit(p)) return Fail("小数点の後ろに数字がありません");
		while (isDigit(p)) p++;
	}

	// 指数チェック
	if (p < text.size() && (text[p] == 'e' || text[p] == 'E'))
	{
		p++;
		if (p < text.size() && (text[p] == '+' || text[p] == '-')) p++; // 符号チェック
		if (!isDigit(p)) return Fail("指数の後ろに数字がありません");
		while (isDigit(p)) p++;
	}

	double value{ 0.0 };
	const std::from_chars_result result{ std::from_chars(text.data() + begin, text.data() + p, value) };
	if (result.ec != std::errc{} || result.ptr != text.data() + p) return Fail("数がdoubleの範囲を超えています");
	position = p;
	document.AddNumber(_parent, _key, value);
	return true;
}

bool JSONReader::ReadHex4(std::uint32_t& _outCode)
{
	if (position + 4 > text.size()) return Fail("\\uの後ろが4けたありません");
	std::uint32_t code{ 0 };

	for (int i = 0; i < 4; i++)
	{
		const char c{ text[position + i] };
		std::uint32_t digit{ 0 };

		// ASCIIコード内の番号から連番部分のみを取り出して数値にする
		if (c >= '0' && c <= '9') digit = static_cast<std::uint32_t>(c - '0');
		else if (c >= 'a' && c <= 'f') digit = static_cast<std::uint32_t>(c - 'a' + 10);
		else if (c >= 'A' && c <= 'F') digit = static_cast<std::uint32_t>(c - 'A' + 10);
		else return Fail("\\uの後ろが16進数ではありません");
		code = code * 16 + digit; // 16進数で読んだ時にその値になる数値へ変換
	}

	position += 4;
	_outCode = code;
	return true;
}

bool JSONReader::ReadString(std::string& _outValue)
{
	position++; // 始まりの"
	while (true)
	{
		if (position >= text.size()) return Fail("文字列が\"で閉じられていません");
		const char c{ text[position] };
		if (c == '"')
		{ 
			position++;
			return true;
		}

		if (static_cast<unsigned char>(c) < 0x20) return Fail("文字列の中に制御文字があります");

		if (c != '\\') 
		{ 
			_outValue += c; 
			position++; 
			continue;
		}
		position++;
		if (position >= text.size()) return Fail("\\の後ろに文字がありません");
		const char escaped{ text[position] };
		position++;

		switch (escaped)
		{
		case '"': _outValue += '"'; break;
		case '\\': _outValue += '\\'; break;
		case '/': _outValue += '/'; break;
		case 'b': _outValue += '\b'; break;
		case 'f': _outValue += '\f'; break;
		case 'n': _outValue += '\n'; break;
		case 'r': _outValue += '\r'; break;
		case 't': _outValue += '\t'; break;
		case 'u':
		{
			std::uint32_t code{ 0 };
			if (!ReadHex4(code)) return false;
			// 上位サロゲートなら下位サロゲートと組にする
			if (code >= 0xD800 && code <= 0xDBFF)
			{
				if (text.substr(position, 2) != "\\u") return Fail("サロゲートの組の後半がありません");
				position += 2;
				std::uint32_t low{ 0 };
				if (!ReadHex4(low)) return false;
				if (low < 0xDC00 || low > 0xDFFF) return Fail("サロゲートの組の後半が正しくありません");
				// 組が担当するのは0x10000から上だけなので足す まず上位も下位もビット幅10なので10bit上位を左にずらして下位を足す
				code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
			}
			else if (code >= 0xDC00 && code <= 0xDFFF) return Fail("サロゲートの組の前半がありません");
			AppendUTF8(_outValue, code);
			break;
		}
		default: return Fail("\\の後ろの文字が正しくありません");
		}
	}
}
