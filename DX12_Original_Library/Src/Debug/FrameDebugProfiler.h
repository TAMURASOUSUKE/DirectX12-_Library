#pragma once
#include <string>
#include <vector>
#include "DebugInternalType.h"
#include "FrameDebugSystem.h"

class DebugUISystem;

// 登録済みのMetricの履歴を持ち開発用の画面へ出すクラス
class FrameDebugProfiler
{
public:
	explicit FrameDebugProfiler(const FrameDebugSystem& _system) : system{ _system } {}
	~FrameDebugProfiler() = default;

	FrameDebugProfiler(const FrameDebugProfiler& _other) = delete;
	FrameDebugProfiler& operator=(const FrameDebugProfiler& _other) = delete;

	// 完成したフレームの値を履歴へ足す FrameDebugSystemのEndFrameの後に呼ぶ
	void Record();
	// ProfilerのWindowを出す
	void Draw(DebugUISystem& _debugUI);

private:
	// Metric1つ分の行を文字と折れ線を同じ色にして出す
	void DrawMetric(DebugUISystem& _debugUI, const DebugMetricDescriptor& _descriptor, const DebugMetricHistory& _history, const Vector4& _color);

private:
	std::vector<DebugMetricHistory> histories{}; // Metricの登録順と同じ添字の履歴
	const FrameDebugSystem& system; // 計測の定義と値の読み取り元
	std::string rowText{}; // 行の文字 毎フレームの確保を避けるために使い回す
	bool isPaused{ false }; // 記録を止めているか
};
