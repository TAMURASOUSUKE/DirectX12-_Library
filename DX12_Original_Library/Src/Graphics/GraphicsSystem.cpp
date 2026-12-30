#include "../Debug/DebugLogs.h"
#include "GraphicsDevice.h"
#include "GraphicsResourceManager.h"
#include "CameraSystem.h"
#include "GraphicsSystem.h"

namespace
{
	using SceneColorTargets = std::array<RTHandle, SCENE_COLOR_TARGET_COUNT>;

	// 作成済みの画像だけを解放待ちへ送る
	void UnloadSceneColorTargets(GraphicsResourceManager& _resourceManager, const SceneColorTargets& _targets)
	{
		for (const RTHandle target : _targets)
		{
			if (target.IsValid()) _resourceManager.Unload(target);
		}
	}

	// 同じ大きさと形式の画像を全て作る 途中で失敗したら作った分を解放する
	bool CreateSceneColorTargets(GraphicsResourceManager& _resourceManager, int _width, int _height, SceneColorTargets& _outTargets)
	{
		for (RTHandle& target : _outTargets)
		{
			target = _resourceManager.CreateRenderTarget(static_cast<UINT>(_width), static_cast<UINT>(_height), SCENE_COLOR_FORMAT);
			// 有効ハンドルでも台帳失敗による異常を考える
			if (!target.IsValid() || !_resourceManager.Lookup(target))
			{
				UnloadSceneColorTargets(_resourceManager, _outTargets);
				_outTargets = {};
				return false;
			}
		}
		return true;
	}
}

bool GraphicsSystem::Setup(GraphicsDevice* _device, GraphicsResourceManager* _resourceManager, CameraSystem* _cameraSystem, int _clientWidth, int _clientHeight, int _virtualWidth, int _virtualHeight)
{
	if (!_device || !_resourceManager || !_cameraSystem)
	{
		DEBUG_LOG_ERROR("GraphicsSystemに渡される参照値に不正な値があります\n");
		return false;
	}
	if (_clientWidth <= 0 || _clientHeight <= 0 || _virtualWidth <= 0 || _virtualHeight <= 0)
	{
		DEBUG_LOG_ERROR("画面サイズもしくは仮想解像度に不正な値があります\n");
		return false;
	}

	// 二重SetupによるSceneRTのリークを防ぐ
	if (device || resourceManager || cameraSystem || sceneColorTargets[0].IsValid())
	{
		DEBUG_LOG_ERROR("GraphicsSystemはすでにSetupされています\n");
		return false;
	}

	// ポインタ、サイズ設定済み、SceneRTHandle作成失敗という中途半端な状態を作らないように一時変数を使って対応
	SceneColorTargets temporaryTargets{};
	if (!CreateSceneColorTargets(*_resourceManager, _clientWidth, _clientHeight, temporaryTargets))
	{
		DEBUG_LOG_ERROR("GraphicsSystem用SceneRTの作成に失敗しました\n");
		return false;
	}

	// SceneRTと同じサイズの深度を作る
	if (!sceneDepth.Setup(_device->GetDevice(), static_cast<UINT>(_clientWidth), static_cast<UINT>(_clientHeight)))
	{
		DEBUG_LOG_ERROR("GraphicsSystem用の深度の作成に失敗しました\n");
		UnloadSceneColorTargets(*_resourceManager, temporaryTargets);
		return false;
	}

	// SceneRTと同じサイズのGBufferを作る
	if (!gbuffer.Setup(_device->GetDevice(), static_cast<UINT>(_clientWidth), static_cast<UINT>(_clientHeight)))
	{
		DEBUG_LOG_ERROR("GraphicsSystem用のGBufferの作成に失敗しました\n");
		sceneDepth.Shutdown();
		UnloadSceneColorTargets(*_resourceManager, temporaryTargets);
		return false;
	}

	// 全処理が成功しているので状態を確定する
	device = _device;
	resourceManager = _resourceManager;
	cameraSystem = _cameraSystem;

	sceneColorTargets = temporaryTargets;
	screenSize = { _clientWidth, _clientHeight };
	virtualSize = { _virtualWidth, _virtualHeight };

	pendingResizeSize = Vector2Int::Zero;
	hasPendingResize = false;
	return true;
}

void GraphicsSystem::Shutdown()
{
	// ResourceManagerがまだ生存している内に返却する
	if (resourceManager) UnloadSceneColorTargets(*resourceManager, sceneColorTargets);

	gbuffer.Shutdown();
	sceneDepth.Shutdown();
	sceneColorTargets = {};
	screenSize = Vector2Int::Zero;
	virtualSize = Vector2Int::Zero;
	pendingResizeSize = Vector2Int::Zero;
	hasPendingResize = false;

	// 所有していない依存先との接続を切る
	cameraSystem = nullptr;
	resourceManager = nullptr;
	device = nullptr;
}

void GraphicsSystem::RequestResize(int _width, int _height)
{
	// 最小化すると0x0が届くためリサイズ要求として扱わない(最小化なのでエラーログは出さない)
	if (_width <= 0 || _height <= 0) return;
	
	// Setup前ならInitializeへ渡される初期サイズを使うため無視する
	if (!device || !resourceManager || !cameraSystem)
	{
		DEBUG_LOG_WARNING("Setup前にサイズ変更が要求されました\n");
		return;
	}

	// 新しい要求が来たら上書きする　ドラッグ中に何回来ても最後のサイズが残る
	pendingResizeSize = { _width, _height };
	hasPendingResize = true;
}

bool GraphicsSystem::ApplyPendingResize()
{
	// 予約がなければ正常終了
	if(!hasPendingResize) return true;

	// Resize中にメンバ状態を書き換えても影響しないようにコピーする
	const Vector2Int requestedSize{ pendingResizeSize };

	// 失敗時に毎フレーム自動再試行しないように先に要求を消費する
	pendingResizeSize = Vector2Int::Zero;
	hasPendingResize = false;

	if (!Resize(requestedSize.x, requestedSize.y))
	{
		DEBUG_LOG_ERROR("GraphicsSystemのリサイズに失敗しました Width : {} Height : {}\n", requestedSize.x, requestedSize.y);
		return false;
	}
	return true;
}

bool GraphicsSystem::Resize(int _width, int _height)
{
	if (!device || !resourceManager || !cameraSystem)
	{
		DEBUG_LOG_ERROR("GraphicsSystemがSetupされていません\n");
		return false;
	}
	if (_width <= 0 || _height <= 0)
	{
		DEBUG_LOG_ERROR("リサイズ先の画面サイズが不正です Width : {} Height : {}\n", _width, _height);
		return false;
	}

	// 同じサイズならGPUリソースを作る必要がないので正常終了
	if (screenSize.x == _width && screenSize.y == _height) return true;

	// 旧SceneRTを残したまま、新しいSceneRTを作成する
	SceneColorTargets temporaryTargets{};
	if (!CreateSceneColorTargets(*resourceManager, _width, _height, temporaryTargets))
	{
		DEBUG_LOG_ERROR("リサイズ用SceneRTの作成に失敗しました\n");
		return false;
	}

	const float prevAspectRatio{ static_cast<float>(screenSize.x) / static_cast<float>(screenSize.y) };  // 旧アスペクト比
	const float newAspectRatio{ static_cast<float>(_width) / static_cast<float>(_height) }; // 新しく作るサイズのアスペクト比

	// Deviceリサイズより先に検証可能なCameraを更新する
	if (!cameraSystem->SetAspectRatio(newAspectRatio)) // アスペクト比を新しくする
	{
		UnloadSceneColorTargets(*resourceManager, temporaryTargets);
		return false;
	}

	// SwapChain・BackBufferを更新(この中でGPUの使用完了を待つ)
	if (!device->Resize(static_cast<UINT>(_width), static_cast<UINT>(_height)))
	{
		DEBUG_LOG_ERROR("GraphicsDeviceのリサイズに失敗しました\n");
		// カメラの比率を戻す
		if (!cameraSystem->SetAspectRatio(prevAspectRatio)) DEBUG_LOG_ERROR("カメラのアスペクト比を元に戻せませんでした\n");
		UnloadSceneColorTargets(*resourceManager, temporaryTargets);
		return false;
	}

	// GPUの使用が終わっているので、同じDescriptorを新しい深度へ書き直せる
	if (!sceneDepth.Resize(static_cast<UINT>(_width), static_cast<UINT>(_height)))
	{
		DEBUG_LOG_ERROR("深度のリサイズに失敗しました\n");
		// カメラの比率を戻す
		if (!cameraSystem->SetAspectRatio(prevAspectRatio)) DEBUG_LOG_ERROR("カメラのアスペクト比を元に戻せませんでした\n");
		UnloadSceneColorTargets(*resourceManager, temporaryTargets);
		return false;
	}

	// GBufferも同じサイズへ作り直す
	if (!gbuffer.Resize(static_cast<UINT>(_width), static_cast<UINT>(_height)))
	{
		DEBUG_LOG_ERROR("GBufferのリサイズに失敗しました\n");
		// カメラの比率を戻す
		if (!cameraSystem->SetAspectRatio(prevAspectRatio)) DEBUG_LOG_ERROR("カメラのアスペクト比を元に戻せませんでした\n");
		UnloadSceneColorTargets(*resourceManager, temporaryTargets);
		return false;
	}

	// ここまで全成功したため、新しい状態を確定する
	const SceneColorTargets prevTargets{ sceneColorTargets };
	sceneColorTargets = temporaryTargets;
	screenSize = { _width, _height };

	// 新しいSceneRTへ切り替えた後で旧SceneRTを解放待ちへ送る
	UnloadSceneColorTargets(*resourceManager, prevTargets);
	return true;
}
