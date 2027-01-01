#pragma once
#include <d3d12.h>
#include <atomic>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <thread>
#include <vector>
#include <wrl/client.h>
#include "../../Core/Handle/ShaderHandle.h"
#include "../ShaderCompileInternalType.h"
using Microsoft::WRL::ComPtr;

// HLSLの読み直しの内部で使う型

// PSOを作り直す関数 コンパイル済みのShaderを登録した時と同じ並びで受け取る 無効なハンドルの所はnullptr
using ShaderPipelineBuilder = std::function<ComPtr<ID3D12PipelineState>(std::span<ID3DBlob* const> _shaders)>;

// 見張っているShaderの状態
enum class ShaderReloadState
{
	Ready, // 今のファイルの中身で動いている
	Waiting, // 書き換えに気付いて 書き終わるのを待っている
	Compiling, // 別スレッドでコンパイルしている
	Compiled, // コンパイルできて PSOの入れ替えを待っている
	Failed, // 失敗したので 前のShaderのまま動いている
};

// 見張っているファイル1つ分
struct ShaderWatchFile
{
	std::filesystem::path path{}; // 比べやすいように整えた場所
	std::filesystem::file_time_type writeTime{}; // 最後に見た時刻 無いファイルは一番小さい値
};

// 見張っているShader1つ分
struct ShaderReloadEntry
{
	ShaderHandle shader{}; // 登録したShader
	std::wstring filePath{}; // HLSLの場所 読み込んだ時の文字のまま使う
	std::wstring target{}; // コンパイルの対象 ps_6_0など
	std::vector<int> fileIndices{}; // 自分と#includeの先のファイルの番号
	ComPtr<ID3DBlob> blob{}; // 今使っているコンパイル済みのShader
	ComPtr<ID3DBlob> nextBlob{}; // 入れ替えを待っているコンパイル済みのShader
	ShaderReloadState state{ ShaderReloadState::Ready }; // 今の状態
	std::string error{}; // 失敗した理由
	int waitFrame{ 0 }; // コンパイルを始めるまでの残りのフレーム数
	int reloadCount{ 0 }; // 入れ替えた回数
};

// 作り直せるPSO1つ分
struct ShaderReloadPipeline
{
	std::vector<ShaderHandle> shaders{}; // 使っているShader buildへ渡す並び
	ComPtr<ID3D12PipelineState> pipelineState{}; // 今使われているPSO 番地が他のPSOに使い回されないように持っておく
	ShaderPipelineBuilder build{}; // 同じ設定で作り直す関数
};

// 別スレッドで行うコンパイル1回分 isFinishedがtrueになるまでメインスレッドはresultを触らない
struct ShaderCompileJob
{
	std::size_t entryIndex{ 0 }; // どのShaderか
	std::wstring filePath{}; // HLSLの場所
	std::wstring target{}; // コンパイルの対象
	ShaderCompileResult result{}; // 結果
	std::atomic<bool> isFinished{ false }; // 結果を書き終えたか
	std::thread thread{}; // コンパイルを行うスレッド
};
