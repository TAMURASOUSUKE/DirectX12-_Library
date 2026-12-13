#include "../File/FileSystem.h"
#include "File.h"

namespace
{
	FileSystem fileSystem{};
}

bool File::ReadAllText(const char* _filePath, std::string& _outText)
{
	return fileSystem.ReadAllText(_filePath, _outText);
}

bool File::WriteAllText(const char* _filePath, const std::string& _text)
{
	return fileSystem.WriteAllText(_filePath, _text);
}

bool File::ReadAllBytes(const char* _filePath, std::vector<std::uint8_t>& _outBytes)
{
	return fileSystem.ReadAllBytes(_filePath, _outBytes);
}

bool File::WriteAllBytes(const char* _filePath, const std::vector<std::uint8_t>& _bytes)
{
	return fileSystem.WriteAllBytes(_filePath, _bytes);
}

bool File::LoadCSV(const char* _filePath, CSVTable& _outTable)
{
	return fileSystem.LoadCSV(_filePath, _outTable);
}

bool File::LoadJSON(const char* _filePath, JSONDocument& _outDocument)
{
	return fileSystem.LoadJSON(_filePath, _outDocument);
}

bool File::WriteJSON(const char* _filePath, const JSONDocument& _document)
{
	return fileSystem.WriteJSON(_filePath, _document);
}

bool File::WriteEncryptedBytes(const char* _filePath, const std::vector<std::uint8_t>& _plainBytes, const CryptoKey& _key)
{
	return fileSystem.WriteEncryptedBytes(_filePath, _plainBytes, _key);
}

bool File::ReadEncryptedBytes(const char* _filePath, const CryptoKey& _key, std::vector<std::uint8_t>& _outPlainBytes)
{
	return fileSystem.ReadEncryptedBytes(_filePath, _key, _outPlainBytes);
}
