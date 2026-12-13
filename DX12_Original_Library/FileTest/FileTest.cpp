#include "../Src/Facade/TSLib.h"

namespace {
	// テスト結果を統一した形式でログへ出す
	bool CheckTest(bool _condition, const char* _testName)
	{
		if (_condition)
		{
			DEBUG_LOG("[PASS] {}\n", _testName);
			return true;
		}

		DEBUG_LOG_ERROR("[FAIL] {}\n", _testName);
		return false;
	}

	// 暗号化ファイル機能をまとめて検証する
	bool RunEncryptedFileTests()
	{
		const char* encryptedPath{ "Res/EncryptedTest.bin" };
		const char* secondEncryptedPath{ "Res/EncryptedTest02.bin" };
		const char* emptyEncryptedPath{ "Res/EncryptedEmptyTest.bin" };

		// テスト用の正しい鍵
		CryptoKey correctKey{};
		for (std::size_t i = 0; i < correctKey.bytes.size(); ++i)
		{
			correctKey.bytes[i] = static_cast<std::uint8_t>(i + 1);
		}

		// 正しい鍵とは異なるテスト用の鍵
		CryptoKey wrongKey{};
		for (std::size_t i = 0; i < wrongKey.bytes.size(); ++i)
		{
			wrongKey.bytes[i] = static_cast<std::uint8_t>(0xFF - i);
		}

		// 0x00や0xFFを含め、文字列だけではないデータを検証する
		const std::vector<std::uint8_t> sourceBytes{
			0x54, 0x53, 0x47, 0x61, 0x6D, 0x65,
			0x4C, 0x69, 0x62, 0x00, 0x80, 0xFF
		};

		bool allPassed{ true };
		// 正しい鍵で暗号化と復号ができるか
		const bool writeSucceeded{ File::WriteEncryptedBytes(encryptedPath, sourceBytes, correctKey) };
		allPassed &= CheckTest(writeSucceeded, "暗号化ファイルを書き込める");

		std::vector<std::uint8_t> decryptedBytes{};

		const bool readSucceeded{ File::ReadEncryptedBytes(encryptedPath, correctKey, decryptedBytes) };
		allPassed &= CheckTest(readSucceeded, "正しい鍵で復号できる");
		allPassed &=CheckTest(decryptedBytes == sourceBytes, "復号後のデータが元データと一致する");

		// 間違った鍵を拒否できるか
		// 失敗時に出力引数が変更されないことも同時に確認する
		const std::vector<std::uint8_t> sentinel{ 0xDE, 0xAD, 0xBE, 0xEF };

		std::vector<std::uint8_t> wrongKeyOutput{ sentinel };

		const bool wrongKeyResult{ File::ReadEncryptedBytes(encryptedPath, wrongKey, wrongKeyOutput) };
		allPassed &= CheckTest(!wrongKeyResult, "間違った鍵による復号を拒否する");
		allPassed &= CheckTest(wrongKeyOutput == sentinel, "復号失敗時に出力データを変更しない");

		// 暗号文の改ざんを検出できるか
		std::vector<std::uint8_t> originalEncryptedFile{};

		const bool encryptedFileReadSucceeded{ File::ReadAllBytes(encryptedPath, originalEncryptedFile) };
		allPassed &= CheckTest(encryptedFileReadSucceeded, "暗号化済みファイルをテスト用に読み込める");

		if (encryptedFileReadSucceeded && !originalEncryptedFile.empty())
		{
			std::vector<std::uint8_t> tamperedFile{ originalEncryptedFile };

			// 最後の1bitだけを反転させる
			// 元データが空でないので、ここは暗号文の領域になる
			tamperedFile.back() ^= 0x01;

			const bool tamperedWriteSucceeded{ File::WriteAllBytes(encryptedPath, tamperedFile) };
			allPassed &= CheckTest(tamperedWriteSucceeded, "改ざんテスト用ファイルを書き込める");

			std::vector<std::uint8_t> tamperedOutput{ sentinel };

			const bool tamperedReadResult{ File::ReadEncryptedBytes(encryptedPath, correctKey, tamperedOutput) };
			allPassed &= CheckTest(!tamperedReadResult, "暗号文の1bit改ざんを検出する");
			allPassed &= CheckTest(tamperedOutput == sentinel, "改ざん検出時に出力データを変更しない");

			// 後続テストのため正常なファイルへ戻す
			const bool restoreSucceeded{ File::WriteAllBytes(encryptedPath, originalEncryptedFile) };
			allPassed &= CheckTest(restoreSucceeded, "改ざん後に元のファイルを復元できる");
		}
		//  同じ平文と鍵でも毎回違う暗号文になるか
		const bool secondWriteSucceeded{ File::WriteEncryptedBytes(secondEncryptedPath, sourceBytes, correctKey) };

		std::vector<std::uint8_t> firstEncryptedBytes{};
		std::vector<std::uint8_t> secondEncryptedBytes{};

		const bool firstFileRead{ File::ReadAllBytes(encryptedPath, firstEncryptedBytes) };
		const bool secondFileRead{ File::ReadAllBytes(secondEncryptedPath, secondEncryptedBytes) };
		allPassed &= CheckTest(secondWriteSucceeded && firstFileRead && secondFileRead, "Nonce確認用の暗号ファイルを用意できる");
		allPassed &= CheckTest(firstEncryptedBytes != secondEncryptedBytes, "同じ平文と鍵でもNonceにより暗号ファイルが異なる");

		// 両方とも同じ平文へ戻ることも確認する
		std::vector<std::uint8_t> secondDecryptedBytes{};
		const bool secondDecryptSucceeded{ File::ReadEncryptedBytes(secondEncryptedPath, correctKey, secondDecryptedBytes) };
		allPassed &= CheckTest(secondDecryptSucceeded && secondDecryptedBytes == sourceBytes, "異なるNonceのファイルも正しく復号できる");

		// 空データも暗号化・復号できるか
		const std::vector<std::uint8_t> emptySource{};
		std::vector<std::uint8_t> emptyOutput{ 0x01 };

		const bool emptyWriteSucceeded{ File::WriteEncryptedBytes(emptyEncryptedPath, emptySource, correctKey) };
		const bool emptyReadSucceeded{ emptyWriteSucceeded && File::ReadEncryptedBytes(emptyEncryptedPath, correctKey, emptyOutput) };
		allPassed &= CheckTest(emptyReadSucceeded, "空データを暗号化して復号できる");
		allPassed &= CheckTest(emptyOutput.empty(), "空データの復号結果が空になる");

		// 最終結果
		if (allPassed)
		{
			DEBUG_LOG("[PASS] 暗号化ファイルテストはすべて成功しました\n");
		}
		else
		{
			DEBUG_LOG_ERROR("[FAIL] 暗号化ファイルテストに失敗しました\n");
		}
		return allPassed;
	}

	// JSONの読み書きをまとめて検証する
	bool RunJSONTests()
	{
		const char* jsonPath{ "Res/JSONTest.json" };
		const char* rawJsonPath{ "Res/JSONRawTest.json" };
		const char* brokenJsonPath{ "Res/JSONBrokenTest.json" };
		const char* emptyJsonPath{ "Res/JSONEmptyTest.json" };

		bool allPassed{ true };

		// 6種類の値と入れ子を全部含む文書をコードで組み立てる
		JSONDocument source{};
		const int root{ source.AddObject(-1, "") }; // 一番外側のObject
		source.AddString(root, "name", "翼の敵\n\"Wing\""); // 日本語と改行と"を含む文字列
		source.AddNumber(root, "hp", 120.0);
		source.AddNumber(root, "speed", 0.1); // 2進数で割り切れない小数
		source.AddBool(root, "isBoss", false);
		source.AddNull(root, "target");
		const int skills{ source.AddArray(root, "skills") }; // 名前の無い値の並び
		source.AddString(skills, "", "Dash");
		source.AddNumber(skills, "", -2.5);
		const int nested{ source.AddObject(skills, "") }; // Arrayの中のObject
		source.AddNumber(nested, "range", 1e300); // とても大きい数
		source.AddArray(root, "emptyArray"); // 子の無いArray
		source.AddObject(root, "emptyObject"); // 子の無いObject

		// 書いてから読み直して元と同じになるか
		allPassed &= CheckTest(File::WriteJSON(jsonPath, source), "JSONを書き込める");

		JSONDocument loaded{};
		allPassed &= CheckTest(File::LoadJSON(jsonPath, loaded), "書き込んだJSONを読み込める");
		allPassed &= CheckTest(loaded.values.size() == source.values.size(), "読み直した値の数が元と一致する");

		// 値を1つずつ比べる 種類と名前と中身と親子のつながりが全部同じか
		bool sameValues{ loaded.values.size() == source.values.size() };
		for (std::size_t i{ 0 }; sameValues && i < source.values.size(); ++i)
		{
			const JSONParam& a{ source.values[i] };
			const JSONParam& b{ loaded.values[i] };
			sameValues = a.kind == b.kind && a.key == b.key && a.text == b.text && a.number == b.number && a.boolean == b.boolean
				&& a.firstChild == b.firstChild && a.lastChild == b.lastChild && a.nextSibling == b.nextSibling;
		}
		allPassed &= CheckTest(sameValues, "読み直した全部の値が元と一致する");

		// 名前で値を取り出せるか
		const int hpIndex{ loaded.values.empty() ? -1 : loaded.FindMember(0, "hp") };
		allPassed &= CheckTest(hpIndex >= 0 && loaded.values[hpIndex].kind == JSONParamKind::Number && loaded.values[hpIndex].number == 120.0, "名前で数を取り出せる");
		allPassed &= CheckTest(loaded.values.empty() || loaded.FindMember(0, "notExist") == -1, "無い名前は-1を返す");

		// 手で書いたJSONを読めるか \uの4けたとサロゲートの組がUTF-8になるか
		const std::string rawText{ "{ \"a\" : \"\\u3042\", \"emoji\" : \"\\uD83D\\uDE00\", \"list\" : [ 1, 2.5e1, true, null ] }" };
		File::WriteAllText(rawJsonPath, rawText);
		JSONDocument raw{};
		allPassed &= CheckTest(File::LoadJSON(rawJsonPath, raw), "手で書いたJSONを読み込める");
		const int aIndex{ raw.values.empty() ? -1 : raw.FindMember(0, "a") };
		allPassed &= CheckTest(aIndex >= 0 && raw.values[aIndex].text == "\xE3\x81\x82", "\\u3042がUTF-8のあになる");
		const int emojiIndex{ raw.values.empty() ? -1 : raw.FindMember(0, "emoji") };
		allPassed &= CheckTest(emojiIndex >= 0 && raw.values[emojiIndex].text == "\xF0\x9F\x98\x80", "サロゲートの組がUTF-8の4byteになる");
		const int listIndex{ raw.values.empty() ? -1 : raw.FindMember(0, "list") };
		const int secondIndex{ listIndex >= 0 && raw.values[listIndex].firstChild >= 0 ? raw.values[raw.values[listIndex].firstChild].nextSibling : -1 };
		allPassed &= CheckTest(secondIndex >= 0 && raw.values[secondIndex].number == 25.0, "指数つきの数を読める");

		// 失敗する入力を拒否できるか 失敗時に出力の文書が変わらないことも同時に確認する
		JSONDocument sentinel{};
		sentinel.AddNumber(-1, "", 7.0);

		allPassed &= CheckTest(!File::LoadJSON("Res/JSONNotExist.json", sentinel), "存在しないファイルの読み込みを拒否する");

		File::WriteAllText(brokenJsonPath, "{ \"a\" : }"); // 値が抜けている
		allPassed &= CheckTest(!File::LoadJSON(brokenJsonPath, sentinel), "値が抜けたJSONを拒否する");

		File::WriteAllText(brokenJsonPath, "{ \"a\" : 1, }"); // 最後に余分な,がある
		allPassed &= CheckTest(!File::LoadJSON(brokenJsonPath, sentinel), "末尾に余分な,があるJSONを拒否する");

		File::WriteAllText(brokenJsonPath, "[ 01 ]"); // 0で始まる数はJSONでは誤り
		allPassed &= CheckTest(!File::LoadJSON(brokenJsonPath, sentinel), "0で始まる数を拒否する");

		File::WriteAllText(brokenJsonPath, "{ \"a\" : \"\\uD83D\" }"); // サロゲートの前半だけ
		allPassed &= CheckTest(!File::LoadJSON(brokenJsonPath, sentinel), "サロゲートの前半だけの文字列を拒否する");

		File::WriteAllText(brokenJsonPath, "[ 1 ] 2"); // 値の後ろに余分な文字
		allPassed &= CheckTest(!File::LoadJSON(brokenJsonPath, sentinel), "値の後ろに余分な文字があるJSONを拒否する");

		allPassed &= CheckTest(sentinel.values.size() == 1 && sentinel.values[0].number == 7.0, "読み込み失敗時に出力の文書を変更しない");

		// 書けない文書を拒否できるか
		const JSONDocument emptyDocument{};
		allPassed &= CheckTest(!File::WriteJSON(emptyJsonPath, emptyDocument), "空の文書の書き込みを拒否する");

		if (allPassed)
		{
			DEBUG_LOG("[PASS] JSONテストはすべて成功しました\n");
		}
		else
		{
			DEBUG_LOG_ERROR("[FAIL] JSONテストに失敗しました\n");
		}
		return allPassed;
	}
}

// エントリーポイント
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
	const Vector2 windowSize{ 1280.0f, 720.0f };

	// 初期化 失敗したら-1を返す
	if (!TSLib::Initialize(L"FileTest", static_cast<int>(windowSize.x), static_cast<int>(windowSize.y)))return -1;
	Time::SetTargetFPS(0);

	// 暗号化ファイル機能のテスト
	RunEncryptedFileTests();

	// JSONの読み書きのテスト
	RunJSONTests();

	// 外部ファイルの読み込み
	// バイナリ
	std::vector<std::uint8_t> bytes{};
	if (File::ReadAllBytes("Res/JapaneseTest.bin", bytes))
	{
		DEBUG_LOG("読込みサイズ : {} byte\n", bytes.size());

		for (const std::uint8_t value : bytes)
		{
			DEBUG_LOG("0x{:02X}\n", value);
		}
	}

	// テキスト
	std::string text{};
	if (File::ReadAllText("Res/日本語テキスト.txt", text))
	{
		DEBUG_LOG("テキスト読込み成功\n{}\n", text);
	}

	// 外部ファイルの書き込み
	const std::vector<std::uint8_t> sourceBytes{ 0x54, 0x53, 0x4C, 0x69, 0x62, 0x00, 0xFF };

	if (!File::WriteAllBytes("Res/日本語書込みテスト.bin", sourceBytes))
	{
		DEBUG_LOG_ERROR("書込みテストに失敗しました\n");
	}

	std::vector<std::uint8_t> loadedBytes{};
	if (File::ReadAllBytes("Res/日本語書込みテスト.bin", loadedBytes))
	{
		if (sourceBytes == loadedBytes)
		{
			DEBUG_LOG("[PASS] 書込み前と読込み後が一致しました\n");
		}
		else
		{
			DEBUG_LOG_ERROR("[FAIL] 書込み前と読込み後が一致しません\n");
		}
	}

	const std::string sourceText{ "TSGameLib 日本語書き込みテスト\nUTF-8で保存されています\n" };
	if (!File::WriteAllText("Res/日本語書込みテスト.txt", sourceText))
	{
		DEBUG_LOG_ERROR("[FAIL] テキストの書込みに失敗しました\n");
	}
	else
	{
		std::string loadedText{};
		if (!File::ReadAllText("Res/日本語書込みテスト.txt", loadedText))
		{
			DEBUG_LOG_ERROR("[FAIL] テキストの読込みに失敗しました\n");
		}
		else if (sourceText == loadedText)
		{
			DEBUG_LOG("[PASS] 書込み前と読込み後のテキストが一致しました\n");
		}
		else
		{
			DEBUG_LOG_ERROR("[FAIL] 書込み前と読込み後のテキストが一致しません\n");
		}
	}

	// Excelを読めるようにするためにBOMを付ける
	const std::string csvText{
	"\xEF\xBB\xBF"
	"Month,StageName,Description\r\n"
	"1,錦帯橋,\"春,桜の季節\"\r\n"
	"2,錦川,\"\"\"鵜飼\"\"の季節\"\r\n"
	"3,紅葉谷,\"1行目\n2行目\"\r\n"
	};

	File::WriteAllText("Res/StageTest.csv", csvText);

	CSVTable table{};

	if (File::LoadCSV("Res/StageTest.csv", table))
	{
		const int monthColumn{ table.FindColumn("Month") };
		const int nameColumn{ table.FindColumn("StageName") };
		const int descriptionColumn{ table.FindColumn("Description") };

		for (const auto& row : table.rows)
		{
			DEBUG_LOG("Month={} Stage={} Description={}\n", row[monthColumn], row[nameColumn], row[descriptionColumn]);
		}
	}
	else
	{
		DEBUG_LOG_ERROR("[FAIL] CSVの読込みに失敗しました\n");
	}

	// ゲームループ
	while (TSLib::ProcessMessage() && !Input::IsKeyPushed(KeyCode::Button::ESC))
	{
		TSLib::BeginFrame(); // フレーム開始処理

		Gfx::ClearScreen(); // 画面クリア(黒)

		TSLib::EndFrame(); // フレーム終了処理
	}

	TSLib::Finish(); // 終了
	return 0;
}
