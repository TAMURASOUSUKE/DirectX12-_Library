#pragma once
#include <array>
#include <cstdint>

// ファイル操作に関する定数を定義

	// ファイルの先頭に保存する識別子
constexpr std::array<std::uint8_t, 4> ENCRYPTED_FILE_MAGIC{ 'T', 'S', 'G', 'F' };
// 現在の暗号ファイル形式
constexpr std::uint8_t ENCRYPTED_FILE_VERSION{ 1 };
// 暗号方式を識別する番号
constexpr std::uint8_t ENCRYPTION_AES_256_GCM{ 1 };
// GCMで一般に使用される96bitのNonce
constexpr std::size_t GCM_NONCE_SIZE{ 12 };
// 改ざん検知に使用する128bitのタグ
constexpr std::size_t GCM_TAG_SIZE{ 16 };
// magic, version, algorithm, reserved, datasizeを合わせたサイズ
constexpr std::size_t ENCRYPTED_HEADER_SIZE{ 16 };
// NonceとTagを含めた暗号文本体の開始位置
constexpr std::size_t ENCRYPTED_PAYLOAD_OFFSET{ ENCRYPTED_HEADER_SIZE + GCM_NONCE_SIZE + GCM_TAG_SIZE };
// JSONの入れ子の上限
constexpr int MAX_DEPTH{ 64 };
