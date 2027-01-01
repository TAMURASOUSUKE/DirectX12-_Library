#pragma once
#include <d3d12.h>
#include <string>
#include <vector>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;

// コンパイル1回分の結果
struct ShaderCompileResult
{
	ComPtr<ID3DBlob> blob{}; // コンパイル済みのShader 失敗ならnullptr
	std::string error{}; // 失敗した理由 成功なら空
	std::vector<std::wstring> files{}; // 開こうとしたファイル 自分と#includeの先 見つからなかった物も入る
};
