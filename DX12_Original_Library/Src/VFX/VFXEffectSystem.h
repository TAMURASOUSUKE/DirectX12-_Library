#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "../Component/Transform.h"
#include "../Core/Handle/VFXEffectHandle.h"
#include "../Core/Handle/VFXEffectPlayHandle.h"
#include "VFXEffect.h"
#include "VFXEffectInternalType.h"
#include "VFXEffectPlayer.h"
#include "VFXMaterialTable.h"

class ParamSystem;
class VFXPlaySystem;

// 演出の台帳を管理する 層の中身はVFXEffect 再生の進行はVFXEffectPlayer 編集の画面はVFXEditorが持つ
class VFXEffectSystem
{
public:
	VFXEffectSystem() = default;
	~VFXEffectSystem() = default;

	// コピー代入禁止
	VFXEffectSystem(const VFXEffectSystem& _other) = delete;
	VFXEffectSystem& operator=(const VFXEffectSystem& _other) = delete;

	// 再生枠の管理と値の調整の実体を受け取る
	bool Setup(VFXPlaySystem& _playSystem, ParamSystem& _paramSystem);
	// 全部の演出を破棄する
	void Shutdown();

	// 層から名前で選べるようにMaterialを登録する 同じ名前なら差し替える
	bool RegisterMaterial(const VFXMaterialEntry& _entry);
	// 保存されている演出を全部読み込んで 今ある演出の数を返す
	int LoadAll();
	// 演出を名前で読み込む 読み込み済みなら同じハンドルを返す
	VFXEffectHandle Load(const std::string& _name);
	// 新しい名前で空の演出を作る 使えない名前と使われている名前なら無効ハンドル
	VFXEffectHandle Create(const std::string& _name);
	// 演出を破棄する 再生中の物はその場で終わる ファイルは残る
	bool Unload(VFXEffectHandle _handle);
	// 演出を破棄して保存したファイルも消す 消せなければ演出を残してfalse
	bool Delete(VFXEffectHandle _handle);
	// 演出とMaterialの登録を全部破棄する
	void UnloadAll();

	// 演出を再生する 同時再生数に達していたら この演出の一番古い再生をその場で止めて出す
	VFXEffectPlayHandle Play(VFXEffectHandle _handle, const Transform& _transform);
	// 再生中の演出の進行を返す
	VFXEffectPlayer& GetPlayer() { return player; }
	// 値の変更を枠へ届けて 再生中の演出を全部進める 描画の準備の後で1フレームに1回呼ぶ
	void Update(float _deltaTime, float _unscaledDeltaTime);

	// ハンドルから演出を引く 無効と古いハンドルならnullptr
	VFXEffect* Lookup(VFXEffectHandle _handle);
	// 読み込み済みの演出のハンドルを全部返す
	std::vector<VFXEffectHandle> GetHandles() const;
	// 名前で選べるMaterialを返す
	const VFXMaterialTable& GetMaterials() const { return materials; }
	// 全部の種類が使っている枠の数を返す
	std::size_t GetUsedSlotCount() const;

private:
	// 読み込み済みの演出を名前で探す 大文字と小文字は区別しない 無ければ-1
	int FindEffect(const std::string& _name) const;
	// 台帳の空いている席へ演出を作って番号を返す
	int AllocateSlot(const std::string& _name);
	// 台帳の番号からハンドルを作る
	VFXEffectHandle MakeHandle(int _index) const;
	// 値の変更を枠へ届ける
	void SyncEffects(float _unscaledDeltaTime);

private:
	// 所有しない依存先
	VFXPlaySystem* playSystem{ nullptr }; // 再生枠の管理
	ParamSystem* paramSystem{ nullptr }; // 値の登録と保存

	std::vector<VFXEffectSlot> slots{}; // 演出の台帳
	VFXMaterialTable materials{}; // 名前で選べるMaterial
	VFXEffectPlayer player{}; // 再生の進行
	std::uint32_t syncedRevision{ 0 }; // 最後に層へ届けた時のMaterialの登録の番号
};
