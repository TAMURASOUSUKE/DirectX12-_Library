#pragma once
#include <windows.h>
#include <bcrypt.h>

#pragma comment(lib, "bcrypt.lib")

// 暗号に関するファイルの内部型を定義する

// BCryptOpenAlgorithmProviderで取得したアルゴリズムプロバイダーを自動解放する
struct BCryptAlgorithmGuard
{
	BCryptAlgorithmGuard() = default;

	// 二重解放防止のコピーガード
	BCryptAlgorithmGuard(const BCryptAlgorithmGuard&) = delete;
	BCryptAlgorithmGuard& operator=(const BCryptAlgorithmGuard&) = delete;

	~BCryptAlgorithmGuard()
	{
		if (handle) BCryptCloseAlgorithmProvider(handle, 0);
	}
	BCRYPT_ALG_HANDLE handle{ nullptr };
};

// BCryptGEnerateSymmetricKeyで取得した対象キーハンドルを自動解放できるようにする
struct BCryptKeyGuard
{
	BCryptKeyGuard() = default;

	// 二重解放防止のコピーガード
	BCryptKeyGuard(const BCryptKeyGuard&) = delete;
	BCryptKeyGuard& operator=(const BCryptKeyGuard&) = delete;
	~BCryptKeyGuard()
	{
		if (handle) BCryptDestroyKey(handle);
	}

	BCRYPT_KEY_HANDLE handle{ nullptr };
};
