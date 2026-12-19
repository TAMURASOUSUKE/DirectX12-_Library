#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>
#include <iterator>
#include "../DebugUI/DebugUISystem.h"
#include "DebugInternalConstant.h"
#include "FrameDebugOverlay.h"
#include "FrameDebugProfiler.h"

// DebugとProfileだけで動かす Releaseでは何もしない
#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)

namespace {
	// 毎フレームstringを作らないように先に作っておく
	const std::string PAUSE_NAME{ "一時停止" };
	const std::string RESET_NAME{ "最大をリセット" };
	const std::string HEADER_TEXT{ "名前                               今         平均         最大" }; // 下の行の桁に合わせる

	const std::string GPU_PREFIX{ "GPU " }; // パスのGPU時間の名前の先頭に付く文字

	// 行の色 上から順に使い最後まで行ったら最初へ戻る
	const Vector4 ROW_COLORS[]
	{
		{ 0.34f, 0.71f, 0.91f, 1.0f }, // 水色
		{ 0.90f, 0.62f, 0.00f, 1.0f }, // 橙
		{ 0.20f, 0.80f, 0.58f, 1.0f }, // 緑
		{ 0.95f, 0.60f, 0.78f, 1.0f }, // 桃
		{ 0.94f, 0.89f, 0.26f, 1.0f }, // 黄
		{ 0.62f, 0.62f, 1.00f, 1.0f }, // 紫
		{ 0.95f, 0.45f, 0.25f, 1.0f }, // 朱
	};
}

void FrameDebugProfiler::Record()
{
	const auto& values{ system.GetReadFrame().metrics };
	histories.resize(values.size()); // Metricが増えた時だけ確保が起きる
	if (isPaused) return;

	for (std::size_t i{ 0 }; i < values.size(); i++)
	{
		// 提出されなかったフレームは飛ばす 数でない値は平均を壊すので入れない
		if (!values[i].written || !std::isfinite(values[i].value)) continue;

		DebugMetricHistory& history{ histories[i] };
		history.latest = values[i].value;
		history.maximum = history.count == 0 ? history.latest : (std::max)(history.maximum, history.latest);
		history.values[history.nextIndex] = static_cast<float>(history.latest);
		history.nextIndex = (history.nextIndex + 1) % DEBUG_PROFILER_HISTORY_COUNT;
		history.count = (std::min)(history.count + 1, DEBUG_PROFILER_HISTORY_COUNT);
	}
}

void FrameDebugProfiler::Draw(DebugUISystem& _debugUI)
{
	_debugUI.Window(DEBUG_PROFILER_WINDOW_NAME, [this, &_debugUI]()
		{
			_debugUI.Edit(PAUSE_NAME, isPaused);
			_debugUI.SameLine();
			if (_debugUI.Button(RESET_NAME))
			{
				for (DebugMetricHistory& history : histories)
				{
					history.maximum = history.latest;
				}
			}

			for (const DebugChannelData& channel : system.GetChannels())
			{
				if (!channel.enabled) continue;

				_debugUI.Tree(channel.name, [this, &_debugUI, &channel]()
					{
						_debugUI.Text(HEADER_TEXT);
						const auto& descriptors{ system.GetMetricDescriptors() };
						std::string previousName{}; // 1つ上に出した行の名前
						std::size_t colorIndex{ 0 }; // 今の行の色の番号

						// 前のRecordより後に登録されたMetricは履歴がまだ無いので次のフレームから出す
						for (std::size_t i{ 0 }; i < histories.size(); i++)
						{
							if (system.FindChannel(descriptors[i].channelID) != &channel) continue;

							// パスの描画回数とGPU時間は続けて並ぶので同じ色にする それ以外は次の色へ進む
							const std::string& name{ descriptors[i].name };
							const bool isSamePass{ name.starts_with(GPU_PREFIX) && name.compare(GPU_PREFIX.size(), std::string::npos, previousName) == 0 };
							if (!previousName.empty() && !isSamePass) colorIndex = (colorIndex + 1) % std::size(ROW_COLORS);
							previousName = name;
							DrawMetric(_debugUI, descriptors[i], histories[i], ROW_COLORS[colorIndex]);
						}
					});
			}
		});
}

void FrameDebugProfiler::DrawMetric(DebugUISystem& _debugUI, const DebugMetricDescriptor& _descriptor, const DebugMetricHistory& _history, const Vector4& _color)

{
	char latestText[64]{ "--" };
	char averageText[64]{ "--" };
	char maximumText[64]{ "--" };
	if (_history.count > 0)
	{
		const double sum{ std::accumulate(_history.values.begin(), _history.values.begin() + _history.count, 0.0) };
		DebugMetricFormat::FormatMetricValue(latestText, sizeof(latestText), _descriptor.unit, _history.latest);
		DebugMetricFormat::FormatMetricValue(averageText, sizeof(averageText), _descriptor.unit, sum / static_cast<double>(_history.count));
		DebugMetricFormat::FormatMetricValue(maximumText, sizeof(maximumText), _descriptor.unit, _history.maximum);
	}

	// フォントが等幅なので文字数を揃えると桁が揃う
	char row[256]{};
	std::snprintf(row, sizeof(row), "%-24s %12s %12s %12s", _descriptor.name.c_str(), latestText, averageText, maximumText);
	rowText = row;
	_debugUI.Text(rowText, _color);
	_debugUI.SameLine();

	// いっぱいになった後は次に書く場所が一番古い値になる
	const std::size_t oldestIndex{ _history.count < DEBUG_PROFILER_HISTORY_COUNT ? 0 : _history.nextIndex };
	_debugUI.PlotLines(_descriptor.name, _history.values.data(), static_cast<int>(_history.count), static_cast<int>(oldestIndex), _color);
}

#else

void FrameDebugProfiler::Record()
{}

void FrameDebugProfiler::Draw(DebugUISystem&)
{}

#endif
