#include <array>
#include <format>
#include <string>
#include <vector>
#include "../../DebugUI/DebugUISystem.h"
#include "../../Graphics/GraphicsInternalConstant.h"
#include "../../Graphics/GraphicsResourceManager.h"
#include "../../Param/ParamSystem.h"
#include "../Layer/VFXLayerRegistry.h"
#include "../VFXEffect.h"
#include "../VFXEffectSystem.h"
#include "VFXEditorInternalConstant.h"
#include "VFXInspectorWindow.h"

// DebugとProfileだけで動かす ReleaseではVFXEditorが呼ばない
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)

namespace
{
	const Vector4 WARNING_COLOR{ VFX_WARNING_COLOR[0], VFX_WARNING_COLOR[1], VFX_WARNING_COLOR[2], VFX_WARNING_COLOR[3] }; // 注意の文字の色
	const Vector4 NOTE_COLOR{ VFX_NOTE_COLOR[0], VFX_NOTE_COLOR[1], VFX_NOTE_COLOR[2], VFX_NOTE_COLOR[3] }; // 補足の文字の色
	const Vector4 ERROR_COLOR{ VFX_ERROR_COLOR[0], VFX_ERROR_COLOR[1], VFX_ERROR_COLOR[2], VFX_ERROR_COLOR[3] }; // 出ない理由の文字の色

	// 層が出ない理由を文にする
	const char* GetProblemText(VFXLayerProblem _problem)
	{
		switch (_problem)
		{
		case VFXLayerProblem::UnknownKind:
			return "この種類はありません 種類を選び直してください";
		case VFXLayerProblem::UnknownMaterial:
			return "このMaterialは登録されていません Materialを選び直してください";
		case VFXLayerProblem::RegisterFailed:
			return "枠を用意できません 枠の上限か 粒子のPipelineの付いたMaterialかを確かめてください";
		default:
			return "";
		}
	}

	// Materialに付いている最初の画像を 選ぶ欄へ渡す形にする 画像が無いMaterialは名前だけになる
	DebugUIImageItem MakeImageItem(const VFXMaterialEntry& _entry)
	{
		DebugUIImageItem item{};
		item.name = _entry.name;
		GraphicsResourceManager& resourceManager{ GraphicsResourceManager::Instance() };
		const MaterialData* material{ resourceManager.Lookup(_entry.material) };
		if (!material) return item;

		for (const MaterialResourceSlot& slot : material->resourceSlots)
		{
			if (!slot.texture.IsValid()) continue;
			const TextureData* texture{ resourceManager.Lookup(slot.texture) };
			// Computeが書き込む画像は 画面を描く時に読める状態とは限らないので出さない
			if (!texture || texture->uavHandle.IsValid()) continue;
			item.srv = texture->srvHandle.gpu;
			item.size = Vector2Int{ texture->width, texture->height };
			return item;
		}
		return item;
	}
}

void VFXInspectorWindow::Draw(DebugUISystem& _debugUI, VFXEffectSystem& _effectSystem, ParamSystem& _paramSystem, const VFXSelection& _selection)
{
	_debugUI.Window(VFX_INSPECTOR_WINDOW_NAME, [&]()
		{
			VFXEffect* effect{ _effectSystem.Lookup(_selection.effect) };
			if (!effect)
			{
				_debugUI.Text("Hierarchyで演出か層を選んでください");
				return;
			}
			_debugUI.Text(std::format("使っている枠 {} / {}", _effectSystem.GetUsedSlotCount(), MAX_VFX_PLAY_SLOT_COUNT));
			const int index{ effect->FindLayer(_selection.layerID) };
			_debugUI.LabelLeft([&]()
				{
					if (index < 0) DrawEffect(_debugUI, _paramSystem, *effect);
					else DrawLayer(_debugUI, _effectSystem, _paramSystem, *effect, effect->GetLayer(index));
				});
		});
}

void VFXInspectorWindow::DrawEffect(DebugUISystem& _debugUI, ParamSystem& _paramSystem, VFXEffect& _effect)
{
	_debugUI.Foldout("演出", [&]()
		{
			_debugUI.Text(std::format("{} 層 {} / {}", _effect.GetName(), _effect.GetLayerCount(), MAX_VFX_LAYER_COUNT));
			if (_paramSystem.DrawValues(_debugUI, &_effect.GetParam(), { "layerIDs", "nextLayerID" })) _effect.SetModified();
		});
	_debugUI.Foldout("負荷", [&]() { DrawEffectCost(_debugUI, _effect); });
}

void VFXInspectorWindow::DrawLayer(DebugUISystem& _debugUI, const VFXEffectSystem& _effectSystem, ParamSystem& _paramSystem, VFXEffect& _effect, VFXEffectLayer& _layer)
{
	if (_layer.GetProblem() != VFXLayerProblem::None) _debugUI.Text(GetProblemText(_layer.GetProblem()), ERROR_COLOR, true);

	_debugUI.Foldout("共通", [&]()
		{
			DrawKind(_debugUI, _effect, _layer);
			DrawMaterial(_debugUI, _effectSystem, _effect, _layer);
			if (_paramSystem.DrawValues(_debugUI, &_layer.GetParam(), { "kind", "material", "instanceOverride" })) _effect.SetModified();
		});
	_debugUI.Foldout("枠の数", [&]() { DrawInstanceCount(_debugUI, _effect, _layer); });
	_debugUI.Foldout("負荷", [&]() { DrawLayerCost(_debugUI, _layer); });

	VFXLayer* body{ _layer.GetBody() };
	if (!body) return;
	_debugUI.Foldout(_layer.GetParam().kind, [&]()
		{
			if (_paramSystem.DrawValues(_debugUI, body->GetParam())) _effect.SetModified();
		});
}

void VFXInspectorWindow::DrawKind(DebugUISystem& _debugUI, VFXEffect& _effect, VFXEffectLayer& _layer)
{
	// 名前だけを書き換える 種類のクラスの作り直しは更新の中で行う
	std::vector<std::string> names{};
	for (const VFXLayerKind& kind : VFXLayerRegistry::GetKinds())
	{
		names.push_back(kind.name);
	}
	if (SelectName(_debugUI, "種類", _layer.GetParam().kind, names)) _effect.SetModified();
}

void VFXInspectorWindow::DrawMaterial(DebugUISystem& _debugUI, const VFXEffectSystem& _effectSystem, VFXEffect& _effect, VFXEffectLayer& _layer)
{
	int index{ -1 };
	std::vector<DebugUIImageItem> items{};
	for (const VFXMaterialEntry& entry : _effectSystem.GetMaterials().GetEntries())
	{
		if (entry.name == _layer.GetParam().material) index = static_cast<int>(items.size());
		items.push_back(MakeImageItem(entry));
	}
	if (!_debugUI.SelectImage("Material", index, items)) return;
	_layer.GetParam().material = items[index].name;
	_effect.SetModified();
}

void VFXInspectorWindow::DrawInstanceCount(DebugUISystem& _debugUI, VFXEffect& _effect, VFXEffectLayer& _layer)
{
	int& instanceOverride{ _layer.GetParam().instanceOverride };
	const int effectMax{ _effect.GetParam().maxInstances };
	bool isOverridden{ instanceOverride > 0 };
	if (_debugUI.Edit("上書きする", isOverridden))
	{
		instanceOverride = isOverridden ? effectMax : 0;
		_effect.SetModified();
	}
	if (isOverridden && _debugUI.Edit("この層の枠の数", instanceOverride, 1, 64)) _effect.SetModified();

	const int count{ static_cast<int>(VFXEffectLayer::ResolveInstanceCount(effectMax, instanceOverride)) };
	_debugUI.Text(std::format("実際の枠の数 {} ({})", count, isOverridden ? "この層で上書き" : "演出と同じ"));
	if (count < effectMax) _debugUI.Text(std::format("演出の同時再生数 {} より少ないので 重なるとこの層だけ出ません", effectMax), WARNING_COLOR, true);
	if (_layer.GetDroppedCount() > 0) _debugUI.Text(std::format("枠が足りずに出せなかった回数 {}", _layer.GetDroppedCount()), WARNING_COLOR);
}

void VFXInspectorWindow::DrawEffectCost(DebugUISystem& _debugUI, VFXEffect& _effect)
{
	// 最後の行に全部の層の合計を出す
	VFXCost total{};
	std::vector<VFXCost> costs{};
	for (int i{ 0 }; i < _effect.GetLayerCount(); i++)
	{
		VFXLayer* body{ _effect.GetLayer(i).GetBody() };
		const VFXCost cost{ body ? body->MeasureCost() : VFXCost{} };
		costs.push_back(cost);
		total.gpuMilliseconds += cost.gpuMilliseconds;
		total.drawCount += cost.drawCount;
		total.vertexCount += cost.vertexCount;
		total.dispatchCount += cost.dispatchCount;
		total.slotCount += cost.slotCount;
		total.playingCount += cost.playingCount;
	}
	_debugUI.Table("LayerCost", { "層", "GPU ms", "描画", "頂点", "Dispatch", "枠" }, _effect.GetLayerCount() + 1, [&](int _row)
		{
			const bool isTotal{ _row == _effect.GetLayerCount() };
			const VFXCost& cost{ isTotal ? total : costs[_row] };
			const std::array<std::string, 6> texts // 列の見出しと同じ並び
			{
				isTotal ? "合計" : std::format("{} {}", _effect.GetLayer(_row).GetParam().kind, _effect.GetLayer(_row).GetParam().material),
				std::format("{:.3f}", cost.gpuMilliseconds),
				std::to_string(cost.drawCount),
				std::to_string(cost.vertexCount),
				std::to_string(cost.dispatchCount),
				std::format("{} / {}", cost.playingCount, cost.slotCount),
			};
			for (std::size_t i{ 0 }; i < texts.size(); i++)
			{
				if (i > 0) _debugUI.NextColumn();
				_debugUI.Text(texts[i]);
			}
		});
	_debugUI.Text("GPUは描画とDispatchを重ねて動かすので 時間は比べるための目安です 粒子の頂点は生きている数ではなく 粒子の上限の4倍です", NOTE_COLOR, true);
}

void VFXInspectorWindow::DrawLayerCost(DebugUISystem& _debugUI, VFXEffectLayer& _layer)
{
	VFXLayer* body{ _layer.GetBody() };
	const VFXCost cost{ body ? body->MeasureCost() : VFXCost{} };
	_debugUI.Text(std::format("GPU {:.3f} ms", cost.gpuMilliseconds));
	_debugUI.Text(std::format("描画 {} 回  頂点 {}  Dispatch {} 回", cost.drawCount, cost.vertexCount, cost.dispatchCount));
	_debugUI.Text(std::format("再生中の枠 {} / {}", cost.playingCount, cost.slotCount));
}

bool VFXInspectorWindow::SelectName(DebugUISystem& _debugUI, const std::string& _label, std::string& _name, const std::vector<std::string>& _names)
{
	int index{ -1 };
	for (int i{ 0 }; i < static_cast<int>(_names.size()); i++)
	{
		if (_names[i] == _name) index = i;
	}
	if (!_debugUI.Select(_label, index, _names)) return false;
	_name = _names[index];
	return true;
}

#endif
