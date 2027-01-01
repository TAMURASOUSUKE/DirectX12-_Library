#include <algorithm>
#include <format>
#include <system_error>
#include <utility>
#include "../../Core/TextEncoding.h"
#include "../../Debug/DebugLogs.h"
#include "../../DebugUI/DebugUISystem.h"
#include "../GraphicsResourceManager.h"
#include "../PipelineFactory.h"
#include "ShaderReloadInternalConstant.h"
#include "ShaderReloadSystem.h"

// DebugとProfileだけで動かす Releaseでは実体も作らない
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)

namespace
{
	// 最後に書き換えられた時刻を返す 無いファイルは一番小さい値にして 後から作られた事にも気付けるようにする
	std::filesystem::file_time_type GetWriteTime(const std::filesystem::path& _path)
	{
		std::error_code error{};
		const std::filesystem::file_time_type writeTime{ std::filesystem::last_write_time(_path, error) };
		return error ? (std::filesystem::file_time_type::min)() : writeTime;
	}

	// 状態を画面に出す文にする
	const char* GetStateText(ShaderReloadState _state)
	{
		switch (_state)
		{
		case ShaderReloadState::Waiting:
			return "書き終わりを待っています";
		case ShaderReloadState::Compiling:
			return "コンパイル中";
		case ShaderReloadState::Compiled:
			return "入れ替え待ち";
		case ShaderReloadState::Failed:
			return "失敗 前のShaderのまま";
		default:
			return "最新";
		}
	}
}

ShaderReloadSystem::~ShaderReloadSystem()
{
	if (job) job->thread.join(); // 動いたままのスレッドを残して消えるとプログラムが止まる
}

void ShaderReloadSystem::Shutdown()
{
	if (job) job->thread.join();
	job.reset();
	pipelines.clear();
	entries.clear();
	files.clear();
	nextFileIndex = 0;
}

void ShaderReloadSystem::RegisterShader(ShaderHandle _shader, const std::wstring& _filePath, const std::wstring& _target, const ShaderCompileResult& _compiled)
{
	if (!_shader.IsValid() || !_compiled.blob) return;

	ShaderReloadEntry entry{};
	entry.shader = _shader;
	entry.filePath = _filePath;
	entry.target = _target;
	entry.blob = _compiled.blob;
	for (const std::wstring& file : _compiled.files)
	{
		entry.fileIndices.push_back(WatchFile(file));
	}
	entries.push_back(std::move(entry));
}

void ShaderReloadSystem::RegisterPipeline(const std::vector<ShaderHandle>& _shaders, const ComPtr<ID3D12PipelineState>& _pipelineState, const ShaderPipelineBuilder& _build)
{
	if (!_pipelineState || !_build) return;
	pipelines.push_back(ShaderReloadPipeline{ _shaders, _pipelineState, _build });
}

void ShaderReloadSystem::Update()
{
	CheckNextFile();
	if (job && job->isFinished) FinishCompile();
	if (job) return;

	// 頂点とピクセルが同じ#includeを使う時は両方の結果がそろわないと形が合わないので 全部終わってから入れ替える
	if (!StartCompile() && !job) ApplyShaders();
}

void ShaderReloadSystem::Draw(DebugUISystem& _debugUI)
{
	_debugUI.Window(SHADER_RELOAD_WINDOW_NAME, [this, &_debugUI]()
		{
			// 失敗した理由を一番上に出す
			for (const ShaderReloadEntry& entry : entries)
			{
				if (entry.state == ShaderReloadState::Failed) _debugUI.Text(TextEncoding::ToUtf8(entry.filePath) + "\n" + entry.error, SHADER_RELOAD_ERROR_COLOR, true);
			}
			_debugUI.Table("ShaderList", { "状態", "入れ替えた回数", "ファイル" }, static_cast<int>(entries.size()), [this, &_debugUI](int _row)
				{
					const ShaderReloadEntry& entry{ entries[_row] };
					_debugUI.Text(GetStateText(entry.state));
					_debugUI.NextColumn();
					_debugUI.Text(std::to_string(entry.reloadCount));
					_debugUI.NextColumn();
					_debugUI.Text(std::format("{} ({})", TextEncoding::ToUtf8(entry.filePath), TextEncoding::ToUtf8(entry.target)));
				});
		}, SHADER_RELOAD_WINDOW_SIZE);
}

int ShaderReloadSystem::WatchFile(const std::wstring& _filePath)
{
	// DXCは先頭に.\を付けて渡してくるので 同じファイルが2つに数えられないように整える
	std::filesystem::path path{ std::filesystem::path{ _filePath }.lexically_normal() };
	path.make_preferred();
	for (std::size_t i{ 0 }; i < files.size(); i++)
	{
		if (files[i].path == path) return static_cast<int>(i);
	}
	files.push_back(ShaderWatchFile{ path, GetWriteTime(path) });
	return static_cast<int>(files.size()) - 1;
}

void ShaderReloadSystem::CheckNextFile()
{
	if (files.empty()) return;

	// 時刻を調べるのはOSへの問い合わせで重いので 1フレームに1つずつ順番に見る
	nextFileIndex = (nextFileIndex + 1) % files.size();
	ShaderWatchFile& file{ files[nextFileIndex] };
	const std::filesystem::file_time_type writeTime{ GetWriteTime(file.path) };
	if (writeTime == file.writeTime) return;

	file.writeTime = writeTime;
	for (ShaderReloadEntry& entry : entries)
	{
		if (std::find(entry.fileIndices.begin(), entry.fileIndices.end(), static_cast<int>(nextFileIndex)) != entry.fileIndices.end()) Wait(entry);
	}

	// 頂点とピクセルの受け渡しが合わずに失敗した時は 片方だけを直すこともあるので 組になっている失敗したShaderも一緒にやり直す
	for (const ShaderReloadPipeline& pipeline : pipelines)
	{
		const bool isWaiting{ std::any_of(pipeline.shaders.begin(), pipeline.shaders.end(), [this](ShaderHandle _shader)
			{
				const ShaderReloadEntry* entry{ Find(_shader) };
				return entry && entry->state == ShaderReloadState::Waiting;
			}) };
		if (!isWaiting) continue;
		for (ShaderHandle shader : pipeline.shaders)
		{
			ShaderReloadEntry* entry{ Find(shader) };
			if (entry && entry->state == ShaderReloadState::Failed) Wait(*entry);
		}
	}
}

void ShaderReloadSystem::Wait(ShaderReloadEntry& _entry)
{
	_entry.state = ShaderReloadState::Waiting; // コンパイル中だった時は古い中身の結果なので 受け取る時に捨てる
	_entry.waitFrame = SHADER_RELOAD_WAIT_FRAME;
	_entry.nextBlob.Reset();
}

bool ShaderReloadSystem::StartCompile()
{
	bool isWaiting{ false };
	for (std::size_t i{ 0 }; i < entries.size(); i++)
	{
		ShaderReloadEntry& entry{ entries[i] };
		if (entry.state != ShaderReloadState::Waiting) continue;
		isWaiting = true;
		if (entry.waitFrame > 0) entry.waitFrame--;
		if (entry.waitFrame > 0 || job) continue;

		// 結果の置き場は動かないのでスレッドへはポインタだけを渡す
		job = std::make_unique<ShaderCompileJob>();
		job->entryIndex = i;
		job->filePath = entry.filePath;
		job->target = entry.target;
		entry.state = ShaderReloadState::Compiling;
		ShaderCompileJob* const target{ job.get() };
		job->thread = std::thread{ [target]()
			{
				target->result = PipelineFactory::Compile(target->filePath.c_str(), L"main", target->target.c_str());
				target->isFinished = true; // これより後はメインスレッドが結果を読む
			} };
	}
	return isWaiting;
}

void ShaderReloadSystem::FinishCompile()
{
	job->thread.join(); // 結果は書き終わっているので待たない
	const std::unique_ptr<ShaderCompileJob> finished{ std::move(job) };
	ShaderReloadEntry& entry{ entries[finished->entryIndex] };
	if (entry.state != ShaderReloadState::Compiling) return; // コンパイルの間にもう一度書き換えられた

	// #includeを書き足した時のために見張る相手を足す 失敗した時は途中までしか分からないので 前の相手も残す
	for (const std::wstring& file : finished->result.files)
	{
		const int fileIndex{ WatchFile(file) };
		if (std::find(entry.fileIndices.begin(), entry.fileIndices.end(), fileIndex) == entry.fileIndices.end()) entry.fileIndices.push_back(fileIndex);
	}

	if (!finished->result.blob)
	{
		Fail(entry, finished->result.error);
		return;
	}
	entry.nextBlob = finished->result.blob;
	entry.state = ShaderReloadState::Compiled;
}

void ShaderReloadSystem::ApplyShaders()
{
	const bool isNeeded{ std::any_of(entries.begin(), entries.end(), [](const ShaderReloadEntry& _entry) { return _entry.state == ShaderReloadState::Compiled; }) };
	if (!isNeeded) return;

	// 先に全部作ってから入れ替える 1つでも作れなければ そのShaderは失敗になる
	std::vector<ComPtr<ID3D12PipelineState>> rebuilt{};
	for (const ShaderReloadPipeline& pipeline : pipelines)
	{
		rebuilt.push_back(Rebuild(pipeline));
	}

	for (std::size_t i{ 0 }; i < pipelines.size(); i++)
	{
		if (!rebuilt[i]) continue;
		const bool isFailed{ std::any_of(pipelines[i].shaders.begin(), pipelines[i].shaders.end(), [this](ShaderHandle _shader)
			{
				const ShaderReloadEntry* entry{ Find(_shader) };
				return entry && entry->state == ShaderReloadState::Failed;
			}) };
		if (isFailed) continue;

		const bool isUsed{ GraphicsResourceManager::Instance().ReplacePipelineState(pipelines[i].pipelineState, rebuilt[i]) };
		pipelines[i].pipelineState = isUsed ? rebuilt[i] : nullptr;
	}

	// 使っているMaterialがもう無い物は 次からは作り直さない 消しても番号がずれないように後ろから見る
	for (std::size_t i{ pipelines.size() }; i > 0; i--)
	{
		if (!pipelines[i - 1].pipelineState) pipelines.erase(pipelines.begin() + (i - 1));
	}

	for (ShaderReloadEntry& entry : entries)
	{
		if (entry.state != ShaderReloadState::Compiled) continue;
		GraphicsResourceManager::Instance().ReplaceShaderBlob(entry.blob, entry.nextBlob); // この後に作るMaterialも新しい方を使う
		entry.blob = std::move(entry.nextBlob);
		entry.state = ShaderReloadState::Ready;
		entry.error.clear();
		entry.reloadCount++;
		DEBUG_LOG("{} を入れ替えました\n", TextEncoding::ToUtf8(entry.filePath));
	}
}

ComPtr<ID3D12PipelineState> ShaderReloadSystem::Rebuild(const ShaderReloadPipeline& _pipeline)
{
	bool isTarget{ false };
	std::vector<ID3DBlob*> shaders{};
	for (ShaderHandle handle : _pipeline.shaders)
	{
		const ShaderReloadEntry* entry{ Find(handle) };
		if (entry && entry->state == ShaderReloadState::Failed) return nullptr; // 片方だけ新しくすると形が合わないかもしれない
		const bool isCompiled{ entry && entry->state == ShaderReloadState::Compiled };
		if (isCompiled) isTarget = true;
		shaders.push_back(!entry ? nullptr : isCompiled ? entry->nextBlob.Get() : entry->blob.Get());
	}
	if (!isTarget) return nullptr;

	ComPtr<ID3D12PipelineState> pipelineState{ _pipeline.build(shaders) };
	if (pipelineState) return pipelineState;
	for (ShaderHandle handle : _pipeline.shaders)
	{
		ShaderReloadEntry* entry{ Find(handle) };
		if (entry && entry->state == ShaderReloadState::Compiled) Fail(*entry, "コンパイルはできましたがPSOを作れません 頂点からピクセルへ渡す値と 使っているresourceの番号を確かめてください");
	}
	return nullptr;
}

void ShaderReloadSystem::Fail(ShaderReloadEntry& _entry, const std::string& _error)
{
	_entry.nextBlob.Reset();
	_entry.state = ShaderReloadState::Failed;
	_entry.error = _error;
	DEBUG_LOG_ERROR("{} を入れ替えられません 前のShaderのまま続けます\n{}\n", TextEncoding::ToUtf8(_entry.filePath), _error);
}

ShaderReloadEntry* ShaderReloadSystem::Find(ShaderHandle _shader)
{
	for (ShaderReloadEntry& entry : entries)
	{
		if (_shader.IsValid() && entry.shader == _shader) return &entry;
	}
	return nullptr;
}

#endif
