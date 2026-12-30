#pragma once
#include <d3d12.h>
#include "../Core/Handle/GPUBufferHandle.h"
#include "../Core/Handle/MaterialHandle.h"

// GPUへの命令1つごとの時間を測る時に使う型

// 命令が誰の物かを見分ける印 ハンドルは世代を持つので 消えた物の古い結果が新しい物へ混ざらない
struct GraphicsGPUWorkKey
{
	MaterialHandle material{}; // 描画で使ったMaterial Computeでは空
	GPUBufferHandle buffer{}; // Computeの最初の出力先 描画では空
};

// 命令1つ分の記録と結果
struct GraphicsGPUWorkTiming
{
	GraphicsGPUWorkKey key{}; // 誰の命令か
	UINT vertexCount{ 0 }; // 描画へ送った頂点の数 インスタンスの分も掛けた数 Computeでは0
	double milliseconds{ 0.0 }; // かかった時間
};
