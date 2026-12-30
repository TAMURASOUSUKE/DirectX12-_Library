#pragma once
#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include "ShaderReloadInternalType.h"

class DebugUISystem;

// HLSLが書き換えられた事に気付いて 動かしたままコンパイルし直してPSOを入れ替える
// コンパイルは時間がかかるので別スレッドで行い PSOの作り直しと入れ替えはフレームの最初にまとめて行う
// 何のPSOかは知らない 作り直し方はPSOを作った側が関数で渡す
class ShaderReloadSystem
{
public:
	ShaderReloadSystem() = default;
	// 動いているコンパイルの終わりを待つ
	~ShaderReloadSystem();

	// コピー代入禁止
	ShaderReloadSystem(const ShaderReloadSystem& _other) = delete;
	ShaderReloadSystem& operator=(const ShaderReloadSystem& _other) = delete;

	// 別スレッドの終わりを待って 覚えている物を全部手放す Deviceの解放より前に呼ぶ
	void Shutdown();

	// 読み込んだShaderのファイルを見張る
	void RegisterShader(ShaderHandle _shader, const std::wstring& _filePath, const std::wstring& _target, const ShaderCompileResult& _compiled);
	// Shaderから作ったPSOと その作り直し方を覚える
	void RegisterPipeline(const std::vector<ShaderHandle>& _shaders, const ComPtr<ID3D12PipelineState>& _pipelineState, const ShaderPipelineBuilder& _build);
	// 書き換えを調べて コンパイルと入れ替えを進める フレームの最初に描画を登録するより前に呼ぶ
	void Update();
	// 見張っているShaderの状態と失敗した理由のWindowを出す
	void Draw(DebugUISystem& _debugUI);

	// 見張っているShaderを登録した順に全部返す
	const std::vector<ShaderReloadEntry>& GetEntries() const { return entries; }

private:
	// ファイルを見張る並びへ足して番号を返す もうあればその番号を返す
	int WatchFile(const std::wstring& _filePath);
	// 見張っているファイルを1つだけ調べる 書き換えられていたら使っているShaderを待ちにする
	void CheckNextFile();
	// 書き終わるのを待ってからコンパイルする状態にする
	void Wait(ShaderReloadEntry& _entry);
	// 待ち終わったShaderを1つ選んで別スレッドでコンパイルを始める まだ待っているShaderがあればtrue
	bool StartCompile();
	// 別スレッドの結果を受け取る
	void FinishCompile();
	// コンパイルできたShaderを使うPSOを全部作り直して入れ替える
	void ApplyShaders();
	// PSOを1つ作り直す 作り直す必要が無い時と作れない時はnullptr
	ComPtr<ID3D12PipelineState> Rebuild(const ShaderReloadPipeline& _pipeline);
	// 前のShaderのまま続ける事にして理由を残す
	void Fail(ShaderReloadEntry& _entry, const std::string& _error);
	// ハンドルから見張っているShaderを探す 無ければnullptr
	ShaderReloadEntry* Find(ShaderHandle _shader);

private:
	std::vector<ShaderReloadEntry> entries{}; // 見張っているShader 登録した順
	std::vector<ShaderReloadPipeline> pipelines{}; // 作り直せるPSO
	std::vector<ShaderWatchFile> files{}; // 見張っているファイル 同じファイルを使うShaderどうしで分け合う
	std::unique_ptr<ShaderCompileJob> job{}; // 別スレッドで行っているコンパイル 無ければnullptr
	std::size_t nextFileIndex{ 0 }; // 次に調べるファイルの番号
};
