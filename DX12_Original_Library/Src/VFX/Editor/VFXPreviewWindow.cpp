#include <cmath>
#include <format>
#include <iterator>
#include "../../DebugUI/DebugUISystem.h"
#include "../VFXEffect.h"
#include "../VFXEffectSystem.h"
#include "VFXEditorInternalConstant.h"
#include "VFXPreviewWindow.h"

// DebugとProfileだけで動かす ReleaseではVFXEditorが呼ばない
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)

namespace
{
	constexpr const char* TRAIL_KIND_NAME{ "Trail" }; // VFXLayerRegistry.cppに並べた帯の名前
	constexpr float CIRCLE_TILT{ 90.0f }; // 見本を動かす円を立てる角度 度 寝かせたままだと前から見た時に帯の面が見えない
	const Vector4 WARNING_COLOR{ VFX_WARNING_COLOR[0], VFX_WARNING_COLOR[1], VFX_WARNING_COLOR[2], VFX_WARNING_COLOR[3] }; // 注意の文字の色

	// 見本の後ろの明るさの表 1行足すと選べる物が増える
	constexpr VFXPreviewBackground BACKGROUNDS[]
	{
		{ "ゲームの画面", 0.0f, false },
		{ "暗い", 0.02f, true },
		{ "中間", 0.18f, true }, // 明るさの真ん中の基準に使われる灰色
		{ "明るい", 0.5f, true }, // Bloomの最初の設定でにじみ始める手前 背景だけで光らないようにする
	};

	// 出す設定の帯の層があるか
	bool HasTrail(VFXEffect* _effect)
	{
		if (!_effect) return false;
		for (int i{ 0 }; i < _effect->GetLayerCount(); i++)
		{
			const VFXLayerParam& param{ _effect->GetLayer(i).GetParam() };
			if (param.isEnabled && param.kind == TRAIL_KIND_NAME) return true;
		}
		return false;
	}
}

void VFXPreviewWindow::Draw(DebugUISystem& _debugUI, const VFXSelection& _selection, VFXEditCommand& _outCommand)
{
	_debugUI.Window(VFX_PREVIEW_WINDOW_NAME, [&]()
		{
			DrawPlayback(_debugUI, _selection, _outCommand);
			DrawSpeedAndBackground(_debugUI);
			if (isCrowded) _debugUI.Text("ゲームがこの演出を同時再生数まで出しているので 見本を出せません", WARNING_COLOR, true);
			if (isTrailStill) _debugUI.Text("帯は動かないと見えません 円の上を動かす を入れてください", WARNING_COLOR, true);
		});
}

void VFXPreviewWindow::Update(VFXEffectSystem& _effectSystem, VFXEffectHandle _selected, float _deltaTime)
{
	isTrailStill = !isMoving && HasTrail(_effectSystem.Lookup(_selected));

	VFXEffectPlayer& player{ _effectSystem.GetPlayer() };
	if (isStopRequested)
	{
		player.Stop(playing, isPaused); // 一時停止の間は余韻も進まないので すぐ消す
		isActive = false;
		isPaused = false;
		isCrowded = false;
	}

	// 何も出ていない時のコマ送りは 最初の1コマから見る
	const bool isStarting{ isPlayRequested || (isStepRequested && !player.IsPlaying(playing)) };
	if (isStarting)
	{
		player.Stop(playing, true);
		angle = 0.0f;
		waitedTime = 0.0f;
		isActive = true;
	}
	const float frameTime{ TakeFrameTime(_deltaTime) };
	isPlayRequested = false;
	isStopRequested = false;
	isStepRequested = false;

	// 見本が終わった 層の並びを変えた時と ゲームのPlayに押し出された時もここへ来る
	float moveTime{ frameTime };
	if (!player.IsPlaying(playing))
	{
		if (!isStarting && !isLooping) isActive = false;
		if (!isActive || !Start(_effectSystem, _selected)) return;
		moveTime = 0.0f; // 最初のコマは動かす前の位置から始める
	}
	player.SetTransform(playing, MakeTransform(moveTime));
	player.SetFrameTime(playing, frameTime);
}

Vector4 VFXPreviewWindow::GetBackground() const
{
	const VFXPreviewBackground& selected{ BACKGROUNDS[background] };
	return Vector4{ selected.brightness, selected.brightness, selected.brightness, selected.isFilled ? 1.0f : 0.0f };
}

void VFXPreviewWindow::DrawPlayback(DebugUISystem& _debugUI, const VFXSelection& _selection, VFXEditCommand& _outCommand)
{
	if (_debugUI.Button("再生"))
	{
		isPlayRequested = true;
		isPaused = false;
	}
	_debugUI.SameLine();
	_debugUI.Toggle("一時停止", isPaused);
	_debugUI.SameLine();
	if (_debugUI.Button("1コマ進める"))
	{
		isStepRequested = true;
		isPaused = true; // 動いている間に押した時は そこで止めて1コマ進める
	}
	_debugUI.SameLine();
	if (_debugUI.Button("停止")) isStopRequested = true;
	_debugUI.SameLine();
	_debugUI.Toggle("くり返す", isLooping);
	_debugUI.SameLine();
	_debugUI.Toggle("円の上を動かす", isMoving);
	_debugUI.SameLine();
	_debugUI.MenuButton("位置と動き", [&]()
		{
			_debugUI.Edit("再生する位置", origin);
			_debugUI.Edit("円の半径", radius, 0.0f, 100.0f);
			_debugUI.Edit("1秒に回る角度", turnSpeed, -3600.0f, 3600.0f);
		});
	_debugUI.SameLine();
	if (_debugUI.Button("保存")) _outCommand = VFXEditCommand{ VFXEditCommandKind::SaveEffect, _selection.effect };
}

void VFXPreviewWindow::DrawSpeedAndBackground(DebugUISystem& _debugUI)
{
	// 名前が変わっても同じ部品として扱われるように ###の後ろを決まった名前にする
	_debugUI.MenuButton(std::format("背景 : {}###Background", BACKGROUNDS[background].name), [&]()
		{
			for (std::size_t i{ 0 }; i < std::size(BACKGROUNDS); i++)
			{
				if (_debugUI.MenuItem(BACKGROUNDS[i].name)) background = static_cast<int>(i);
			}
		});
	for (float value : VFX_PREVIEW_SPEEDS)
	{
		_debugUI.SameLine();
		if (_debugUI.Button(std::format("{} 倍", value))) speed = value;
	}
	_debugUI.SameLine();
	_debugUI.Edit("速さ", speed, VFX_PREVIEW_SPEED_MIN, VFX_PREVIEW_SPEED_MAX);
}

bool VFXPreviewWindow::Start(VFXEffectSystem& _effectSystem, VFXEffectHandle _selected)
{
	VFXEffect* effect{ _effectSystem.Lookup(_selected) };
	isCrowded = effect && !_effectSystem.GetPlayer().HasRoom(*effect); // 見本を出すためにゲームの再生を止めない
	if (!effect || isCrowded) return false;

	playing = _effectSystem.Play(_selected, origin);
	return playing.IsValid(); // 層が1つも無い演出は出せない
}

float VFXPreviewWindow::TakeFrameTime(float _deltaTime)
{
	if (isStepRequested) return VFX_PREVIEW_FRAME_TIME;
	if (isPaused) return 0.0f;
	if (speed >= 1.0f) return _deltaTime;

	// 遅くする時は秒数を縮めずに 1/60秒のコマを間を空けて進める
	// 粒子は1回の更新で決まった数を出し 帯は1回の更新で点を1つ足すので 秒数だけを縮めると粒子が増えて帯が短くなり 普段と違う絵になる
	waitedTime += _deltaTime * speed;
	const float frameCount{ std::floor(waitedTime / VFX_PREVIEW_FRAME_TIME + 0.001f) }; // 足すのは丸めで1コマ少なくならないため
	const float frameTime{ frameCount * VFX_PREVIEW_FRAME_TIME };
	waitedTime -= frameTime;
	return frameTime;
}

Transform VFXPreviewWindow::MakeTransform(float _deltaTime)
{
	if (!isMoving) return origin;

	// 立てた円の上を回る点へ置いて 進む方を向かせる
	angle = std::fmod(angle + turnSpeed * _deltaTime, 360.0f);
	const Quaternion tilt{ Quaternion::FromAxisAngle(Vector3::Right, CIRCLE_TILT * Math::DEG_TO_RAD) };
	const Quaternion rotation{ origin.GetRotation() * tilt * Quaternion::FromAxisAngle(Vector3::Up, angle * Math::DEG_TO_RAD) };
	Transform transform{ origin };
	transform.SetPosition(origin.GetPosition() + rotation.RotateVector(Vector3{ -radius, 0.0f, 0.0f }));
	transform.SetRotation(rotation);
	return transform;
}

#endif
