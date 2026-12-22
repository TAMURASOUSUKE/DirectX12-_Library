#pragma once
#include <cmath>
#include <string_view>
#include "../Src/Facade/TSLib.h"

// アニメーションを名前から探す関数のテスト 対象はPlayer.glb(105本)
struct ClipLookupTest
{
	// Player.glbの中身をglbのJSONから読んで決めた値
	static constexpr int EXPECTED_CLIP_COUNT{ 105 };
	static constexpr int EXPECTED_INTRO_INDEX{ 52 }; // 47_Intro
	static constexpr int EXPECTED_FALL_LOOP_INDEX{ 63 }; // 58_Fall_Loop
	static constexpr std::string_view FIRST_CLIP_NAME{ "00_Idle_Ground" };

	int passedCount{ 0 }; // 合格した確かめの数
	int checkedCount{ 0 }; // 行った確かめの数

	// 1つの確かめの結果を数えてログに出す
	void Check(const bool _isOk, const std::string_view _label)
	{
		checkedCount++;
		if (_isOk) passedCount++;
		DEBUG_LOG("[ClipLookupTest] {} {}\n", _label, _isOk ? "OK" : "NG");
	}

	// 作った直後に1回だけ呼ぶ 失敗の返り値はエラーログも一緒に出るのが正しい動き
	bool Run(AnimInstanceHandle _instance)
	{
		const int clipCount{ Gfx::GetClipCount(_instance) };
		Check(clipCount == EXPECTED_CLIP_COUNT, "数が105");

		// 見つかる名前
		Check(Gfx::GetClipIndex(_instance, "47_Intro") == EXPECTED_INTRO_INDEX, "47_Introが52番");
		Check(Gfx::GetClipIndex(_instance, "58_Fall_Loop") == EXPECTED_FALL_LOOP_INDEX, "58_Fall_Loopが63番");

		// 番号から名前に戻して 探した番号と行き来できるか
		Check(Gfx::GetClipName(_instance, 0) == FIRST_CLIP_NAME, "0番の名前が00_Idle_Ground");
		Check(Gfx::GetClipIndex(_instance, Gfx::GetClipName(_instance, EXPECTED_INTRO_INDEX)) == EXPECTED_INTRO_INDEX, "52番の名前から52番に戻る");

		// 長さは0より大きい
		const float introDuration{ Gfx::GetClipDuration(_instance, EXPECTED_INTRO_INDEX) };
		Check(introDuration > 0.0f && std::isfinite(introDuration), "47_Introの長さが0より大きい");

		// 失敗の返り値
		Check(Gfx::GetClipIndex(_instance, "NoSuchClip") == -1, "無い名前は-1");
		Check(Gfx::GetClipIndex(_instance, "") == -1, "空の名前は-1");
		Check(Gfx::GetClipIndex(_instance, "47_intro") == -1, "大文字小文字が違う名前は-1");
		Check(Gfx::GetClipName(_instance, -1).empty(), "-1番の名前は空");
		Check(Gfx::GetClipName(_instance, clipCount).empty(), "数と同じ番号の名前は空");
		Check(Gfx::GetClipDuration(_instance, clipCount) == 0.0f, "数と同じ番号の長さは0");
		Check(Gfx::GetClipCount(AnimInstanceHandle{}) == 0, "不正なハンドルの数は0");
		Check(Gfx::GetClipIndex(AnimInstanceHandle{}, "47_Intro") == -1, "不正なハンドルの番号は-1");

		DEBUG_LOG("[ClipLookupTest] 合格 {}/{}\n", passedCount, checkedCount);
		return passedCount == checkedCount;
	}
};
