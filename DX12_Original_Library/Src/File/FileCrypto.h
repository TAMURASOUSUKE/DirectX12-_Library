#pragma once
#include <vector>
#include <cstdint>
#include <string>
#include "FileType.h"

// ファイルの暗号化復号化を行う
namespace FileCrypto
{
	// 平文を暗号ファイル形式のバイト列へ変換する 失敗時は理由を返して出力に出さない
	bool Encrypt(const std::vector<std::uint8_t>& _plainBytes, const CryptoKey& _key, std::vector<std::uint8_t>& _outEncryptedBytes, std::string& _errorText);

	// 暗号ファイル形式のバイト列を認証して平文へ返す 失敗時は理由を返して出力に出さない
	bool Decrypt(const std::vector<std::uint8_t>& _encryptedBytes, const CryptoKey& _key, std::vector<uint8_t>& _outPlainBytes, std::string& _errorText);
}
