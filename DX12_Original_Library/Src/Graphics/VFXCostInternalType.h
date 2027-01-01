#pragma once

// VFXの種類1つ分の負荷 時間と回数は最後に読み取れたフレームの値
struct VFXCost
{
	double gpuMilliseconds{ 0.0 }; // 描画とDispatchのGPU時間の合計
	int drawCount{ 0 }; // 描画の回数
	int vertexCount{ 0 }; // 描画へ送った頂点の数 粒子は生きている数ではなく粒子の上限の4倍
	int dispatchCount{ 0 }; // Dispatchの回数
	int slotCount{ 0 }; // 用意してある枠の数
	int playingCount{ 0 }; // そのうち再生中の枠の数
};
