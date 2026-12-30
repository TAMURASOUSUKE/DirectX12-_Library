#include <algorithm>
#include <cmath>
#include <iterator>
#include <span>
#include <string>
#include "../External/imgui/imgui.h"
#include "../External/imgui/imgui_internal.h"
#include "../Math/Curve/CurvePreset.h"
#include "../Math/Curve/CurveTangent.h"
#include "CurveDrawFunction.h"
#include "CurveEditorInternalConstant.h"
#include "CurveEditor.h"

namespace
{
	// 形のボタン1つ分
	struct PresetButton
	{
		const char* name{ nullptr }; // ボタンの文字
		CurvePresetKind kind{ CurvePresetKind::Linear }; // 入れる形
	};

	constexpr PresetButton PRESET_BUTTONS[]{
		{ "直線", CurvePresetKind::Linear },
		{ "なめらか", CurvePresetKind::Smooth },
		{ "始めが速い", CurvePresetKind::FastStart },
		{ "終わりが速い", CurvePresetKind::FastEnd },
	};
	constexpr const char* KEY_MENU_NAME{ "KeyMenu" }; // キーの上で右を押した時のメニュー
	constexpr const char* EMPTY_MENU_NAME{ "EmptyMenu" }; // 何も無い所で右を押した時のメニュー

	// 名前と数の欄を横に並べて出す 変わったらtrue
	bool DrawNumber(const char* _label, float& _value, float _width, double _range)
	{
		ImGui::PushID(_label);
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(_label);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(_width);
		const bool isChanged{ ImGui::DragFloat("##number", &_value, static_cast<float>(_range * CURVE_NUMBER_SPEED), 0.0f, 0.0f, CURVE_NUMBER_FORMAT) };
		ImGui::PopID();
		return isChanged;
	}

	// 線が全部のキーの上を通っているか Evaluateがまだ書かれていない時に気付くために使う
	bool IsPassingKeys(const Curve& _curve)
	{
		const std::span<const CurveKey> keys{ _curve.GetKeys() };
		return std::all_of(keys.begin(), keys.end(), [&_curve](const CurveKey& _key)
			{
				const double difference{ std::abs(static_cast<double>(_curve.Evaluate(_key.time)) - _key.value) };
				return difference <= CURVE_PASS_TOLERANCE * (std::max)(1.0, std::abs(static_cast<double>(_key.value)));
			});
	}
}

void CurveEditor::BeginFrame()
{
	isFieldShown = false;
}

void CurveEditor::EndFrame()
{
	if (fieldID == 0 || isFieldShown) return;

	// 相手がまだあるか分からないので 本物ではなく写しを見せるだけにする
	if (!DrawWindow(shownCurve, false)) Close();
}

void CurveEditor::Close()
{
	shownCurve.Clear();
	history.Reset(shownCurve);
	shownAddress = nullptr;
	fieldID = 0;
	selectedKey = -1;
	dragKind = CurveDragKind::None;
}

bool CurveEditor::Edit(const std::string& _name, Curve& _curve)
{
	const unsigned int id{ ImGui::GetID(_name.c_str()) };
	if (DrawField(_name, _curve, id == fieldID)) Open(id, _name, _curve);
	if (id != fieldID || isFieldShown) return false;

	isFieldShown = true;
	Follow(_curve);
	const bool isOpen{ DrawWindow(_curve, true) };
	const bool isChanged{ !(_curve == shownCurve) };
	if (isChanged) shownCurve = _curve;
	if (!isOpen) Close();
	return isChanged;
}

bool CurveEditor::DrawField(const std::string& _name, const Curve& _curve, bool _isEditing)
{
	const ImVec2 start{ ImGui::GetCursorScreenPos() };
	const ImVec2 size{ ImGui::CalcItemWidth(), ImGui::GetFrameHeight() };
	const ImVec2 end{ start.x + size.x, start.y + size.y };
	const bool isPressed{ ImGui::InvisibleButton(_name.c_str(), size) };
	const bool isHovered{ ImGui::IsItemHovered() };

	// 見えている時だけ線を計算する
	if (ImGui::IsItemVisible())
	{
		ImDrawList& drawList{ *ImGui::GetWindowDrawList() };
		CurveView preview{};
		preview.SetArea(Vector2{ start.x, start.y }, Vector2{ size.x, size.y });
		preview.Fit(_curve);
		drawList.AddRectFilled(start, end, CurveDrawFunction::ToColor(CURVE_BACK_COLOR));
		drawList.PushClipRect(start, end, true);
		CurveDrawFunction::DrawLine(drawList, preview, _curve, CURVE_PREVIEW_STEP);
		drawList.PopClipRect();
		if (_isEditing || isHovered) drawList.AddRect(start, end, CurveDrawFunction::ToColor(_isEditing ? CURVE_SELECTED_COLOR : CURVE_KEY_COLOR));
	}

	// 他の欄と同じように名前を右に出す ##より後ろは見分けるためだけの文字なので出さない
	const char* labelEnd{ ImGui::FindRenderedTextEnd(_name.c_str()) };
	if (labelEnd != _name.c_str())
	{
		ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(_name.c_str(), labelEnd);
	}
	return isPressed;
}

void CurveEditor::Open(unsigned int _fieldID, const std::string& _name, const Curve& _curve)
{
	fieldID = _fieldID;
	title.assign(_name.c_str(), ImGui::FindRenderedTextEnd(_name.c_str()));
	if (title.empty()) title = _name.substr((std::min)(_name.find_first_not_of('#'), _name.size())); // 名前を別の場所に出している欄は##の後ろを見出しに使う
	shownAddress = nullptr; // 次のFollowで必ず新しい相手に合わせる
	Follow(_curve);
	isFitRequested = true;
	isFocusRequested = true;

	// 初めて出す時に欄を隠さないように 欄のあるWindowの右へ置く 右に入らない時は左へ置く
	const ImGuiViewport& viewport{ *ImGui::GetMainViewport() };
	const ImVec2 parentPosition{ ImGui::GetWindowPos() };
	const float right{ parentPosition.x + ImGui::GetWindowWidth() };
	const bool isRightFree{ right + CURVE_WINDOW_WIDTH <= viewport.WorkPos.x + viewport.WorkSize.x };
	windowPosition.x = isRightFree ? right : (std::max)(viewport.WorkPos.x, parentPosition.x - CURVE_WINDOW_WIDTH);
	windowPosition.y = parentPosition.y;
}

void CurveEditor::Follow(const Curve& _curve)
{
	if (&_curve == shownAddress && _curve == shownCurve) return;

	// 番号も前の形も古い中身の物なので 新しい中身に使わないように捨てる
	shownAddress = &_curve;
	shownCurve = _curve;
	history.Reset(_curve);
	Select(_curve, -1);
	dragKind = CurveDragKind::None;
}

bool CurveEditor::DrawWindow(Curve& _curve, bool _canEdit)
{
	ImGui::SetNextWindowPos(ImVec2(windowPosition.x, windowPosition.y), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSize(ImVec2(CURVE_WINDOW_WIDTH, CURVE_WINDOW_HEIGHT), ImGuiCond_FirstUseEver);
	if (isFocusRequested) ImGui::SetNextWindowFocus();
	isFocusRequested = false;

	// ホイールは拡大に使うので窓を動かさない
	bool isOpen{ true };
	const std::string name{ "カーブ : " + title + CURVE_WINDOW_ID };
	if (ImGui::Begin(name.c_str(), &isOpen, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
	{
		ImGui::BeginDisabled(!_canEdit);
		DrawToolbar(_curve);
		DrawKeyFields(_curve);
		DrawCanvas(_curve, _canEdit);
		if (_canEdit) UpdateShortcut(_curve);
		ImGui::EndDisabled();

		// 引いている途中や打っている途中は溜めず 手を離した時の形だけを1つ溜める
		if (_canEdit && !ImGui::IsAnyItemActive()) history.Record(_curve);
	}
	ImGui::End(); // Beginの結果に関係なく必ず閉じる
	return isOpen;
}

void CurveEditor::DrawToolbar(Curve& _curve)
{
	if (ImGui::Button("全体を映す")) isFitRequested = true;
	ImGui::SameLine();

	ImGui::BeginDisabled(!history.CanUndo());
	if (ImGui::Button("元に戻す")) Restore(_curve, false);
	ImGui::EndDisabled();
	ImGui::SameLine();
	ImGui::BeginDisabled(!history.CanRedo());
	if (ImGui::Button("やり直す")) Restore(_curve, true);
	ImGui::EndDisabled();

	ImGui::SameLine();
	ImGui::TextUnformatted("形");
	for (const PresetButton& button : PRESET_BUTTONS)
	{
		ImGui::SameLine();
		if (ImGui::Button(button.name)) ApplyPreset(_curve, button.kind);
	}
}

void CurveEditor::DrawKeyFields(Curve& _curve)
{
	if (!_curve.IsValidIndex(selectedKey))
	{
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted("追加 ダブルクリック / メニュー 右クリック / 拡大 ホイール / 移動 中ボタンかAlt+左 / 全体 F");
		return;
	}

	// 残りの幅を4つの欄で分ける
	constexpr const char* labels[]{ "時間", "値", "左の傾き", "右の傾き" };
	const ImGuiStyle& style{ ImGui::GetStyle() };
	float width{ ImGui::GetContentRegionAvail().x };
	for (const char* label : labels)
	{
		width -= ImGui::CalcTextSize(label).x + style.ItemSpacing.x * 2.0f;
	}
	width = (std::max)(CURVE_NUMBER_MIN_WIDTH, width / static_cast<float>(std::size(labels)));

	CurveKey key{ _curve.GetKey(selectedKey) };
	const double timeLength{ view.GetTimeRange().GetLength() };
	const double valueLength{ view.GetValueRange().GetLength() };
	bool isChanged{ DrawNumber(labels[0], key.time, width, timeLength) };
	ImGui::SameLine();
	isChanged |= DrawNumber(labels[1], key.value, width, valueLength);
	ImGui::SameLine();
	const bool isInChanged{ DrawNumber(labels[2], key.inTangent, width, valueLength / timeLength) };
	ImGui::SameLine();
	const bool isOutChanged{ DrawNumber(labels[3], key.outTangent, width, valueLength / timeLength) };

	// 打っている途中に使えない数になった時はSetKeyが断るので 前の値のまま残る
	if (isInChanged || isOutChanged) isTangentBroken = true;
	if (!isChanged && !isInChanged && !isOutChanged) return;
	const int index{ _curve.SetKey(selectedKey, key) };
	if (index >= 0) selectedKey = index;
}

void CurveEditor::DrawCanvas(Curve& _curve, bool _canEdit)
{
	const ImVec2 available{ ImGui::GetContentRegionAvail() };
	const ImVec2 start{ ImGui::GetCursorScreenPos() };
	const ImVec2 size{ (std::max)(CURVE_CANVAS_MIN_SIZE, available.x), (std::max)(CURVE_CANVAS_MIN_SIZE, available.y) };
	const ImVec2 end{ start.x + size.x, start.y + size.y };
	view.SetArea(Vector2{ start.x, start.y }, Vector2{ size.x, size.y });
	if (isFitRequested && dragKind == CurveDragKind::None)
	{
		view.Fit(_curve);
		isFitRequested = false;
	}

	ImGui::InvisibleButton("canvas", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
	if (_canEdit)
	{
		UpdateMouse(_curve);
		DrawMenu(_curve);
	}

	// マウスの操作を入れ終えた形を描く 1フレーム遅れて見えない
	ImDrawList& drawList{ *ImGui::GetWindowDrawList() };
	drawList.PushClipRect(start, end, true);
	drawList.AddRectFilled(start, end, CurveDrawFunction::ToColor(CURVE_BACK_COLOR));
	CurveDrawFunction::DrawGrid(drawList, view);
	CurveDrawFunction::DrawLine(drawList, view, _curve, CURVE_LINE_STEP);
	CurveDrawFunction::DrawKeys(drawList, view, _curve, selectedKey);

	const unsigned int noticeColor{ CurveDrawFunction::ToColor(CURVE_NOTICE_COLOR) };
	const ImVec2 noticePosition{ start.x + CURVE_HANDLE_LENGTH, start.y + CURVE_LABEL_MARGIN };
	if (!_canEdit) drawList.AddText(noticePosition, noticeColor, "相手の欄が画面に出ていないので見るだけです 欄を出すと続きを編集できます");
	else if (!IsPassingKeys(_curve)) drawList.AddText(noticePosition, noticeColor, "線がキーを通っていません Curve::Evaluateがまだ書かれていません");
	drawList.PopClipRect();
}

void CurveEditor::UpdateMouse(Curve& _curve)
{
	const ImGuiIO& io{ ImGui::GetIO() };
	const Vector2 mouse{ io.MousePos.x, io.MousePos.y };

	if (ImGui::IsItemHovered() && io.MouseWheel != 0.0f)
	{
		// 奥へ回すと狭い範囲を映す Ctrlは横だけ Shiftは縦だけ
		const float scale{ std::pow(CURVE_ZOOM_STEP, -io.MouseWheel) };
		view.Zoom(mouse, io.KeyShift ? 1.0f : scale, io.KeyCtrl ? 1.0f : scale);
	}

	if (ImGui::IsItemClicked(ImGuiMouseButton_Middle) || (ImGui::IsItemClicked(ImGuiMouseButton_Left) && io.KeyAlt)) dragKind = CurveDragKind::View;
	else if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
	{
		CurveHit hit{ FindHit(_curve, mouse) };
		if (hit.kind == CurveDragKind::None && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
		{
			// 押した所に足して そのまま引いて動かせるようにする
			hit.keyIndex = _curve.AddKey(CurveKey{ view.ToTime(mouse.x), view.ToValue(mouse.y) });
			if (hit.keyIndex >= 0) hit.kind = CurveDragKind::Key;
			CurveTangent::Apply(_curve, hit.keyIndex, CurveTangentKind::Smooth, CurveTangentSide::Both);
		}
		if (hit.kind == CurveDragKind::None || hit.kind == CurveDragKind::Key) Select(_curve, hit.keyIndex);
		dragKind = hit.kind;
		if (dragKind == CurveDragKind::Key)
		{
			const CurveKey& key{ _curve.GetKey(selectedKey) };
			const Vector2 center{ view.ToScreen(key.time, key.value) };
			dragOffset = Vector2{ center.x - mouse.x, center.y - mouse.y };
		}
	}
	else if (ImGui::IsItemClicked(ImGuiMouseButton_Right) && dragKind == CurveDragKind::None)
	{
		const CurveHit hit{ FindHit(_curve, mouse) };
		menuPosition = mouse;
		if (hit.kind != CurveDragKind::None) Select(_curve, hit.keyIndex);
		ImGui::OpenPopup(hit.kind == CurveDragKind::None ? EMPTY_MENU_NAME : KEY_MENU_NAME);
	}
	UpdateDrag(_curve);
}

void CurveEditor::UpdateDrag(Curve& _curve)
{
	// 手を離した時や窓が隠れた時は放す
	if (!ImGui::IsItemActive()) dragKind = CurveDragKind::None;
	if (dragKind == CurveDragKind::None) return;

	const ImGuiIO& io{ ImGui::GetIO() };
	if (dragKind == CurveDragKind::View)
	{
		view.Pan(Vector2{ io.MouseDelta.x, io.MouseDelta.y });
		return;
	}
	if (!_curve.IsValidIndex(selectedKey) || !ImGui::IsMouseDragging(ImGuiMouseButton_Left, CURVE_DRAG_THRESHOLD)) return;

	CurveKey key{ _curve.GetKey(selectedKey) };
	if (dragKind == CurveDragKind::Key)
	{
		// 他のキーを越えたら順番が入れ替わるだけで 他のキーは動かず消えない
		key.time = view.ToTime(io.MousePos.x + dragOffset.x);
		key.value = view.ToValue(io.MousePos.y + dragOffset.y);
	}
	else
	{
		// 取っ手は自分の側から出さない 反対側へ引いた時は一番急な傾きで止める
		const bool isOut{ dragKind == CurveDragKind::OutTangent };
		const Vector2 center{ view.ToScreen(key.time, key.value) };
		const float x{ io.MousePos.x - center.x };
		const float limitedX{ isOut ? (std::max)(x, CURVE_HANDLE_MIN_WIDTH) : (std::min)(x, -CURVE_HANDLE_MIN_WIDTH) };
		const float tangent{ view.ToTangent(Vector2{ limitedX, io.MousePos.y - center.y }) };
		if (isOut || !isTangentBroken) key.outTangent = tangent;
		if (!isOut || !isTangentBroken) key.inTangent = tangent;
	}
	const int index{ _curve.SetKey(selectedKey, key) };
	if (index >= 0) selectedKey = index; // 順番が変わっても同じキーをつかみ続ける
}

void CurveEditor::DrawMenu(Curve& _curve)
{
	if (ImGui::BeginPopup(EMPTY_MENU_NAME))
	{
		if (ImGui::MenuItem("ここにキーを追加"))
		{
			const int index{ _curve.AddKey(CurveKey{ view.ToTime(menuPosition.x), view.ToValue(menuPosition.y) }) };
			CurveTangent::Apply(_curve, index, CurveTangentKind::Smooth, CurveTangentSide::Both);
			Select(_curve, index);
		}
		if (ImGui::MenuItem("全体を映す", "F")) isFitRequested = true;
		ImGui::EndPopup();
	}

	if (!ImGui::BeginPopup(KEY_MENU_NAME)) return;
	if (!_curve.IsValidIndex(selectedKey)) ImGui::CloseCurrentPopup(); // 開いている間に中身が入れ替わった
	else
	{
		if (ImGui::MenuItem("キーを削除", "Delete")) RemoveSelectedKey(_curve);
		ImGui::Separator();
		if (ImGui::MenuItem("なめらか")) ApplyTangent(_curve, CurveTangentKind::Smooth, CurveTangentSide::Both);
		if (ImGui::MenuItem("平ら")) ApplyTangent(_curve, CurveTangentKind::Flat, CurveTangentSide::Both);
		if (ImGui::MenuItem("直線")) ApplyTangent(_curve, CurveTangentKind::Linear, CurveTangentSide::Both);
		ImGui::Separator();
		if (ImGui::MenuItem("左右を別々に動かす", nullptr, isTangentBroken)) isTangentBroken = !isTangentBroken;
		if (ImGui::MenuItem("左だけ平ら")) ApplyTangent(_curve, CurveTangentKind::Flat, CurveTangentSide::In);
		if (ImGui::MenuItem("左だけ直線")) ApplyTangent(_curve, CurveTangentKind::Linear, CurveTangentSide::In);
		if (ImGui::MenuItem("右だけ平ら")) ApplyTangent(_curve, CurveTangentKind::Flat, CurveTangentSide::Out);
		if (ImGui::MenuItem("右だけ直線")) ApplyTangent(_curve, CurveTangentKind::Linear, CurveTangentSide::Out);
	}
	ImGui::EndPopup();
}

void CurveEditor::UpdateShortcut(Curve& _curve)
{
	const ImGuiIO& io{ ImGui::GetIO() };
	if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) return;
	ImGui::SetNextFrameWantCaptureKeyboard(true); // カーブの窓を触っている間はゲームのキー操作にしない

	// 数を打っている時と何かをつかんでいる時は受けない
	if (io.WantTextInput || dragKind != CurveDragKind::None) return;
	if (ImGui::IsKeyPressed(ImGuiKey_Delete, false)) RemoveSelectedKey(_curve);
	if (!io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F, false)) isFitRequested = true;
	if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z)) Restore(_curve, io.KeyShift);
	if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y)) Restore(_curve, true);
}

void CurveEditor::ApplyPreset(Curve& _curve, CurvePresetKind _kind)
{
	// 1から0へ下がるカーブなども作れるように今の両端を使う 使えない時は0から1
	Vector2 start{ 0.0f, 0.0f };
	Vector2 end{ 1.0f, 1.0f };
	const int count{ _curve.GetKeyCount() };
	if (count >= 2 && _curve.GetKey(0).value != _curve.GetKey(count - 1).value)
	{
		start = Vector2{ _curve.GetKey(0).time, _curve.GetKey(0).value };
		end = Vector2{ _curve.GetKey(count - 1).time, _curve.GetKey(count - 1).value };
	}
	_curve = CurvePreset::Create(_kind, start, end);
	Select(_curve, -1);
	isFitRequested = true;
}

void CurveEditor::ApplyTangent(Curve& _curve, CurveTangentKind _kind, CurveTangentSide _side)
{
	CurveTangent::Apply(_curve, selectedKey, _kind, _side);
	Select(_curve, selectedKey);
	if (_side != CurveTangentSide::Both) isTangentBroken = true;
}

void CurveEditor::RemoveSelectedKey(Curve& _curve)
{
	if (_curve.RemoveKey(selectedKey)) Select(_curve, -1);
}

void CurveEditor::Restore(Curve& _curve, bool _isRedo)
{
	const bool isRestored{ _isRedo ? history.Redo(_curve) : history.Undo(_curve) };
	if (isRestored) Select(_curve, selectedKey);
}

void CurveEditor::Select(const Curve& _curve, int _index)
{
	selectedKey = _curve.IsValidIndex(_index) ? _index : -1;
	isTangentBroken = selectedKey >= 0 && _curve.GetKey(selectedKey).inTangent != _curve.GetKey(selectedKey).outTangent;
}

CurveHit CurveEditor::FindHit(const Curve& _curve, const Vector2& _position) const
{
	// 取っ手は選んだキーにだけ出ているので先に調べる
	for (const CurveDragKind side : { CurveDragKind::InTangent, CurveDragKind::OutTangent })
	{
		if (!CurveDrawFunction::HasHandle(_curve, selectedKey, side)) continue;
		if (Vector2::Distance(view.ToHandle(_curve.GetKey(selectedKey), side), _position) <= CURVE_HIT_RADIUS) return CurveHit{ side, selectedKey };
	}

	// 重なっている時は一番近いキーを選ぶ
	CurveHit hit{};
	float nearest{ CURVE_HIT_RADIUS };
	for (int i{ 0 }; i < _curve.GetKeyCount(); i++)
	{
		const CurveKey& key{ _curve.GetKey(i) };
		const float distance{ Vector2::Distance(view.ToScreen(key.time, key.value), _position) };
		if (distance > nearest) continue;
		nearest = distance;
		hit = CurveHit{ CurveDragKind::Key, i };
	}
	return hit;
}
