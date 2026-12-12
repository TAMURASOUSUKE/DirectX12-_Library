#include <vector>
#include <string>
#include <string_view>
#include <format>
#include <vector>
#include "FileInternalType.h"
#include "CSVParser.h"

namespace
{
	// UTF-8文字列をCSVの行と列へ分解する
	bool ParseCSVText(std::string_view _text, std::vector<std::vector<std::string>>& _outRecords, std::size_t& _outErrorLine)
	{
		// 解析途中で失敗しても出力を壊さないように一時領域を使う
		std::vector<std::vector<std::string>> records{};
		std::vector<std::string> currentRow{};
		std::string currentField{};

		CSVFieldState state{ CSVFieldState::Unquoted };
		std::size_t currentLine{ 1 };

		// 空行と「空文字列を持つ行」を区別するためのフラグ
		bool recordTouched{ false };

		// 現在のfieldを現在行へと追加する
		auto finishField = [&]()
			{
				currentRow.push_back(std::move(currentField));
				currentField.clear();
				state = CSVFieldState::Unquoted;
			};

		// 現在行をレコードとして追加する
		auto finishRecord = [&]()
			{
				finishField();
				// 完全な空行は無視「,,」のような行はrecordTouchedがtrueなので残る
				if (recordTouched) records.push_back(std::move(currentRow));
				currentRow.clear();
				recordTouched = false;
			};

		for (std::size_t i = 0; i < _text.size(); i++)
		{
			const char currentChar{ _text[i] };

			switch (state)
			{
			case CSVFieldState::Unquoted:
				if (currentChar == '"')
				{
					// 通常文字を読んだ後から引用符を開始する形式は不正とする
					if (!currentField.empty())
					{
						_outErrorLine = currentLine;
						return false;
					}
					state = CSVFieldState::Quoted;
					recordTouched = true;
				}
				else if (currentChar == ',')
				{
					// カンマで現在の列を確定する
					finishField();
					recordTouched = true;
				}
				else if (currentChar == '\r' || currentChar == '\n')
				{
					// CRLFは2文字で1改行なので、LF側も同時に読み飛ばす
					if (currentChar == '\r' && i + 1 < _text.size() && _text[i + 1] == '\n') i++;

					finishRecord();
					currentLine++;
				}
				else
				{
					currentField.push_back(currentChar);
					recordTouched = true;
				}
				break;

			case CSVFieldState::Quoted:
				if (currentChar == '"')
				{
					// 引用符内の""は、文字としての"を表す
					if (i + 1 < _text.size() && _text[i + 1] == '"')
					{
						currentField.push_back('"');
						i++;
					}
					else
					{
						// 単独の引用符ならフィールドを閉じる
						state = CSVFieldState::QuoteClosed;
					}
				}
				else
				{
					// 引用符内ではカンマや改行もデータとして保持する
					currentField.push_back(currentChar);

					if (currentChar == '\n') currentLine++;
					else if (currentChar == '\r' && (i + 1 >= _text.size() || _text[i + 1] != '\n')) currentLine++;
				}
				break;

			case CSVFieldState::QuoteClosed:
				if (currentChar == ',')
				{
					finishField();
				}
				else if (currentChar == '\r' || currentChar == '\n')
				{
					if (currentChar == '\r' && i + 1 < _text.size() && _text[i + 1] == '\n') i++;

					finishRecord();
					currentLine++;
				}
				else
				{
					// 閉じる引用符の後にはカンマ・改行・EOFだけを許可する
					_outErrorLine = currentLine;
					return false;
				}
				break;
			}
		}
		// 引用符を閉じずにファイル末尾へ到達した
		if (state == CSVFieldState::Quoted)
		{
			_outErrorLine = currentLine;
			return false;
		}

		// ファイル末尾に改行がなくても、最後の行を登録する
		if (recordTouched || !currentRow.empty() || !currentField.empty() || state == CSVFieldState::QuoteClosed) finishRecord();

		// 全処理に成功してから出力へ渡す
		_outRecords = std::move(records);
		_outErrorLine = 0;
		return true;
	}
}

bool CSVParser::Parse(std::string_view _text, CSVTable& _outTable, std::string& _outError)
{
	// パーサーのヘルパーを使って文字列を行と列へ分解
	std::vector<std::vector<std::string>> records{};
	std::size_t errorLine{ 0 };
	if (!ParseCSVText(_text, records, errorLine))
	{
		_outError = std::format("CSVの構文が不正ですLine : {}", errorLine);
		return false;
	}

	// このライブラリでは先頭行をヘッダーとして扱うので有効な行が1行もなければCSVとして読み込まない
	if (records.empty())
	{
		_outError = "CSVにヘッダーがありません";
		return false;
	}

	// 途中で失敗してもoutTabelが変更されないように一時領域を使う
	CSVTable temporaryTable{};
	// 先頭レコードをヘッダーとして移動する
	temporaryTable.headers = std::move(records.front());

	// ヘッダー名検索
	for (std::size_t i = 0; i < temporaryTable.headers.size(); i++)
	{
		if (temporaryTable.headers[i].empty())
		{
			_outError = std::format("CSVのヘッダー名が空です Column : {}", i);
			return false;
		}

		// 同じ列名が複数あるとFindColumnで特定できないため区別する
		for (std::size_t j = 0; j < i; j++)
		{
			if (temporaryTable.headers[i] == temporaryTable.headers[j])
			{
				_outError = std::format("CSVに重複したヘッダーがあります Header : {}", temporaryTable.headers[i]);
				return false;
			}
		}
	}

	// 2レコード目以降をデータ行として登録する
	for (std::size_t recordIndex = 1; recordIndex < records.size(); recordIndex++)
	{
		// 各行の列数はヘッダーの列数と一致する必要がある
		if (records[recordIndex].size() != temporaryTable.headers.size())
		{
			_outError = std::format("CSVの列数がヘッダーと一致しません Record : {} Expected : {} Actual : {}", recordIndex + 1, temporaryTable.headers.size(), records[recordIndex].size());
			return false;
		}
		temporaryTable.rows.push_back(std::move(records[recordIndex]));
	}

	// 読み込みとすべての検査に成功してから入れる
	_outTable = std::move(temporaryTable);
	return true;
}
