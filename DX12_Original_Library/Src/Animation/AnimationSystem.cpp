#include <utility>
#include <cmath>
#include <algorithm>
#include "../Debug/DebugLogs.h"
#include "../Core/Handle/HandlePacking.h"
#include "../Graphics/GraphicsResourceManager.h" // 今後リファクタリングで分離候補
#include "../Graphics/GraphicsInternalConstant.h"
#include "AnimationSystem.h"

void AnimationSystem::Setup()
{
	Shutdown(); // 再初期化対策
	slots.reserve(MAX_ANIM_INSTANCE_COUNT); // 最大数をあらかじめ作って再確保を避ける
	
	// 姿勢計算中の再確保防止
	localPoseCache.reserve(MAX_BONE_NUM);
	sourcePoseCache.reserve(MAX_BONE_NUM);
	destinationPoseCache.reserve(MAX_BONE_NUM);
	blendedPoseCache.reserve(MAX_BONE_NUM);
}

void AnimationSystem::Shutdown()
{
	slots.clear(); // 内部で持っているAnimInstanceDataのvectorも破棄
	while (!freeList.empty())
	{
		freeList.pop();
	}

	localPoseCache.clear();
	sourcePoseCache.clear();
	destinationPoseCache.clear();
	blendedPoseCache.clear();
}

AnimInstanceHandle AnimationSystem::Create(ModelHandle _modelHandle)
{
	ModelData* model{ GraphicsResourceManager::Instance().Lookup(_modelHandle) };
	if (!model)
	{
		DEBUG_LOG_ERROR("アニメーション個体の作成に無効なModelHandleが渡されました\n");
		return AnimInstanceHandle{};
	}
	// 静的モデルはボーンを持たないので弾く
	if (model->bones.empty())
	{
		DEBUG_LOG_ERROR("ボーンを持たないモデルからアニメーション個体は作成できません\n");
		return AnimInstanceHandle{};
	}
	// スキニング行列の最大数チェック
	if (model->bones.size() > MAX_BONE_NUM)
	{
		DEBUG_LOG_ERROR("モデルのボーン数が上限を超えています BoneCount : {} Max : {}", model->bones.size(), MAX_BONE_NUM);
		return AnimInstanceHandle{};
	}
	// 新しく確保できるかもしくは再利用できるか
	const bool canRegister{ !freeList.empty() || slots.size() < MAX_ANIM_INSTANCE_COUNT };
	DEBUG_ASSERT(canRegister && "アニメーション個体の登録上限に達しました\n"); // 致命的なエラーなのでデバッグ時に止める
	if (!canRegister) return AnimInstanceHandle{};

	AnimInstanceData instance{};
	instance.modelHandle = _modelHandle; // 指定されたモデルハンドルを登録
	// 個体作成後、最初の描画までに行列領域が存在する用に確保する
	instance.globalPoses.resize(model->bones.size(), Mat4x4::Identity);
	instance.skinningMatrices.resize(model->bones.size(), Mat4x4::Identity);

	// 初期姿勢を計算する
	UpdateGlobalPose(instance);

	int index{ 0 };
	if (!freeList.empty())
	{
		index = freeList.top(); // Destroyされたところから持ってくる
		freeList.pop();
		slots[index].data = std::move(instance);
	}
	else
	{
		index = static_cast<int>(slots.size()); // 空きがないなら新しく作る
		slots.push_back({ std::move(instance), 0}); // 新しく確保したので世代は0
	}

	const int packed{ Pack(index, static_cast<int>(slots[index].generation)) };
	return AnimInstanceHandle{ PassKey{}, packed };
}

bool AnimationSystem::Play(AnimInstanceHandle _handle, int _clipIndex, bool _isLoop, float _playbackSpeed)
{
	AnimInstanceData* instance{ Lookup(_handle) };
	if (!instance)
	{
		DEBUG_LOG_ERROR("アニメーション再生に無効なハンドルが渡されました\n");
		return false;
	}
	ModelData* model{ GraphicsResourceManager::Instance().Lookup(instance->modelHandle) };
	if (!model)
	{
		DEBUG_LOG_ERROR("アニメーション個体が参照するモデルは無効です\n");
		return false;
	}
	if (_clipIndex < 0 || static_cast<std::size_t>(_clipIndex) >= model->animations.size())
	{
		DEBUG_LOG_ERROR("アニメーションクリップ番号が範囲外です ClipIndex : {} ClipCount : {}", _clipIndex, model->animations.size());
		return false;
	}
	if (!std::isfinite(_playbackSpeed) || _playbackSpeed == 0.0f)
	{
		DEBUG_LOG_ERROR("再生速度には0以外の有限値を渡してください PlaybackSpeed : {}\n", _playbackSpeed);
		return false;
	}
	// 最初から最後まで再生
	return PlayRange(_handle, _clipIndex, 0.0f, model->animations[_clipIndex].duration, _isLoop, _playbackSpeed);
}

bool AnimationSystem::PlayRange(AnimInstanceHandle _handle, int _clipIndex, float _startTime, float _endTime, bool _isLoop, float _playbackSpeed)
{
	AnimInstanceData* instance{ Lookup(_handle) };
	if (!instance)
	{
		DEBUG_LOG_ERROR("アニメーション再生に無効なハンドルが渡されました\n");
		return false;
	}
	ModelData* model{ GraphicsResourceManager::Instance().Lookup(instance->modelHandle) };
	if (!model)
	{
		DEBUG_LOG_ERROR("アニメーション個体が参照するモデルは無効です\n");
		return false;
	}
	if (_clipIndex < 0 || static_cast<std::size_t>(_clipIndex) >= model->animations.size())
	{
		DEBUG_LOG_ERROR("アニメーションクリップ番号が範囲外です ClipIndex : {} ClipCount : {}", _clipIndex, model->animations.size());
		return false;
	}

	const Animation& animation{ model->animations[_clipIndex] };
	// このフラグで有効値かを見る
	const  bool isValidRange{ std::isfinite(_startTime) && std::isfinite(_endTime) && _startTime >= 0.0f && _startTime < _endTime && _endTime <= animation.duration };

	if (!isValidRange)
	{
		DEBUG_LOG_ERROR("アニメーション再生区間が不正です Start : {} End : {} Duration : {}\n", _startTime, _endTime, animation.duration);
		return false;
	}
	if (!std::isfinite(_playbackSpeed) || _playbackSpeed == 0.0f)
	{
		DEBUG_LOG_ERROR("再生速度には0以外の有限値を渡してください PlaybackSpeed : {}\n", _playbackSpeed);
		return false;
	}

	// 通常再生中は進行中のクロスフェードを解除する
	instance->blend = AnimationBlendState{};

	// 指定区間を入れる
	instance->currentAnim = _clipIndex;
	instance->playbackSpeed = _playbackSpeed;
	instance->playbackStartTime = _startTime;
	instance->playbackEndTime = _endTime;
	instance->currentTime = _playbackSpeed > 0 ? _startTime : _endTime; // 逆再生時は区間末尾から始める
	instance->isPaused = false;
	instance->isLoop = _isLoop;
	instance->isPlaying = true;
	instance->isFinished = false;

	// 指定姿勢へ
	UpdateGlobalPose(*instance);
	return true;
}

bool AnimationSystem::ResumePlay(AnimInstanceHandle _handle)
{
	AnimInstanceData* instance{ Lookup(_handle) };
	if (!instance)
	{
		DEBUG_LOG_ERROR("アニメーション再生に無効なハンドルが渡されました\n");
		return false;
	}
	if (!instance->isPaused)
	{
		DEBUG_LOG_ERROR("一時停止中ではないアニメーションは再開できません\n");
		return false;
	}
	instance->isPaused = false;
	instance->isPlaying = true;
	instance->isFinished = false;
	return true;
}

bool AnimationSystem::Stop(AnimInstanceHandle _handle)
{
	AnimInstanceData* instance{ Lookup(_handle) };
	if (!instance)
	{
		DEBUG_LOG_ERROR("アニメーション再生に無効なハンドルが渡されました\n");
		return false;
	}
	
	instance->isPlaying = false;
	instance->isFinished = false;
	instance->isPaused = false;
	// 逆再生かどうかによって戻す位置を決める
	instance->currentTime = instance->playbackSpeed > 0.0f ? instance->playbackStartTime : instance->playbackEndTime;
	
	// 停止中はクロスフェードも終了する
	instance->blend = AnimationBlendState{};

	// 指定姿勢へ
	UpdateGlobalPose(*instance);
	return true;
}

bool AnimationSystem::Pause(AnimInstanceHandle _handle)
{
	AnimInstanceData* instance{ Lookup(_handle) };
	if (!instance)
	{
		DEBUG_LOG_ERROR("アニメーション再生に無効なハンドルが渡されました\n");
		return false;
	}
	if (!instance->isPlaying)
	{
		DEBUG_LOG_ERROR("再生中でないアニメーションは一時停止できません\n");
		return false;
	}
	instance->isPaused = true;
	instance->isPlaying = false;
	return true;
}

bool AnimationSystem::Update(AnimInstanceHandle _handle, float _deltaTime)
{
	AnimInstanceData* instance{ Lookup(_handle) };
	if (!instance)
	{
		DEBUG_LOG_ERROR("アニメーションに無効なハンドルが渡されました\n");
		return false;
	}
	// nan,無限大,負数は受け入れない
	if (!std::isfinite(_deltaTime) || _deltaTime < 0.0f)
	{
		DEBUG_LOG_ERROR("DeltaTimeには0以上の有限値を指定してください DeltaTime : {}\n", _deltaTime);
		return false;
	}

	// 遷移先が先に終了してもブレンド中ならブレンド時間は進める
	if (instance->isFinished && !instance->blend.isActive) return true; 
	if (!instance->isPlaying && !instance->isFinished) return true;
	if (_deltaTime == 0.0f) return true; // 時間が進まないなら計算もしない

	ModelData* model{ GraphicsResourceManager::Instance().Lookup(instance->modelHandle) };
	if (!model)
	{
		DEBUG_LOG_ERROR("アニメーション個体が参照するモデルが無効です\n");
		instance->isPlaying = false;
		return false;
	}
	if (instance->currentAnim < 0 || static_cast<std::size_t>(instance->currentAnim) >= model->animations.size())
	{
		DEBUG_LOG_ERROR("再生中のアニメーションクリップ番号が範囲外です\n");
		instance->isPlaying = false;
		return false;
	}

	const Animation& animation{ model->animations[instance->currentAnim] }; // 指定アニメーションを取り出す

	// 長さが0では計算をしない
	if (animation.duration <= 0.0f)
	{
		DEBUG_LOG_ERROR("再生中のアニメーションクリップの長さが0以下です\n");
		instance->currentTime = 0.0f;
		instance->isPlaying = false;
		instance->isFinished = true;
		UpdateGlobalPose(*instance);
		return true;
	}

	const float rangeDuration{ instance->playbackEndTime - instance->playbackStartTime };
	if (rangeDuration <= 0.0f)
	{
		DEBUG_LOG_ERROR("保存されているアニメーション区間が不正です\n");
		instance->isPlaying = false;
		return false;
	}

	// 速度を考慮して加算
	const float previousTime{ instance->currentTime }; // Root Motionの差分を取るために進める前の時刻を覚える
	 instance->currentTime += _deltaTime * instance->playbackSpeed;

	if (instance->isLoop)
	{
		float offset{ std::fmod(instance->currentTime - instance->playbackStartTime, rangeDuration) };
		// 逆再生で負のあまりになった場合区間の長さを足して0以上に戻す
		if (offset < 0.0f) offset += rangeDuration;

		instance->currentTime = instance->playbackStartTime + offset;
	}
	else if (instance->currentTime >= instance->playbackEndTime && instance->playbackSpeed > 0.0f)
	{
		// 順再生非ループは最終時間で固定される
		instance->currentTime = instance->playbackEndTime;
		instance->isPaused = false;
		instance->isPlaying = false;
		instance->isFinished = true;
	}
	else if (instance->currentTime <= instance->playbackStartTime && instance->playbackSpeed < 0.0f)
	{
		// 逆再生非ループは先頭時間で固定
		instance->currentTime = instance->playbackStartTime;
		instance->isPaused = false;
		instance->isPlaying = false;
		instance->isFinished = true;
	}

	// Root Motion 進んだ時間ぶんのBoneの水平移動をモデル空間へ直してためる クロスフェード中は遷移先と遷移元の移動量を混ぜ具合で按分する
	const bool hasRootMotion{ instance->rootMotionBone >= 0 && static_cast<std::size_t>(instance->rootMotionBone) < model->bones.size() };
	const float destinationWeight{ instance->blend.isActive ? std::clamp(instance->blend.elapsedTime / instance->blend.duration, 0.0f, 1.0f) : 1.0f };
	if (hasRootMotion)
	{
		const Vector3 delta{ ComputeRootMotionDelta(animation, model->bones, instance->rootMotionBone, previousTime, instance->currentTime, instance->playbackStartTime, instance->playbackEndTime, instance->isLoop, instance->playbackSpeed, instance->isRootMotionVertical) };
		instance->rootMotionDelta += model->skeletonRoot.TransformDirection(delta) * destinationWeight;
	}

	// ブレンドが有効な場合
	if (instance->blend.isActive)
	{
		AnimationBlendState& blend{ instance->blend };

		// 遷移元が保存した姿勢(1つの止まった姿勢)のときは再生時刻が無いので 遷移元クリップの時刻は進めない
		if (!blend.isFromSnapshot)
		{
			if (blend.sourceAnim < 0 || static_cast<std::size_t>(blend.sourceAnim) >= model->animations.size())
			{
				DEBUG_LOG_ERROR("遷移元のアニメーションクリップ番号が範囲外です\n");
				blend.isActive = false;
				return false;
			}
			const float sourceRangeDuration{ blend.sourceEndTime - blend.sourceStartTime };
			if (!std::isfinite(sourceRangeDuration) || sourceRangeDuration <= 0.0f)
			{
				DEBUG_LOG_ERROR("遷移元の再生区間が不正です\n");
				blend.isActive = false;
				return false;
			}

			const float previousSourceTime{ blend.sourceTime };
			blend.sourceTime += _deltaTime * blend.sourcePlaybackSpeed;

			// ループ処理
			if (blend.sourceIsLoop)
			{
				float offset{ std::fmod(blend.sourceTime - blend.sourceStartTime, sourceRangeDuration) };
				if (offset < 0.0f) offset += sourceRangeDuration;
				blend.sourceTime = blend.sourceStartTime + offset;
			}
			else if (blend.sourcePlaybackSpeed > 0.0f && blend.sourceTime >= blend.sourceEndTime)
			{
				// 通常再生
				blend.sourceTime = blend.sourceEndTime;
			}
			else if (blend.sourcePlaybackSpeed < 0.0f && blend.sourceTime <= blend.sourceStartTime)
			{
				// 逆再生
				blend.sourceTime = blend.sourceStartTime;
			}

			// 遷移元クリップの移動量は残りの割合ぶんだけ足す
			if (hasRootMotion)
			{
				const Animation& source{ model->animations[blend.sourceAnim] };
				const Vector3 sourceDelta{ ComputeRootMotionDelta(source, model->bones, instance->rootMotionBone, previousSourceTime, blend.sourceTime, blend.sourceStartTime, blend.sourceEndTime, blend.sourceIsLoop, blend.sourcePlaybackSpeed, instance->isRootMotionVertical) };
				instance->rootMotionDelta += model->skeletonRoot.TransformDirection(sourceDelta) * (1.0f - destinationWeight);
			}
		}

		blend.elapsedTime += _deltaTime;
		if (blend.elapsedTime >= blend.duration)
		{
			blend.elapsedTime = blend.duration;
			blend.isActive = false;
		}
	}

	// 更新済みの時刻からボーン姿勢を再計算する
	UpdateGlobalPose(*instance);
	return true;
}

bool AnimationSystem::IsFinished(AnimInstanceHandle _handle)
{
	AnimInstanceData* instance{ Lookup(_handle) };
	if (!instance) return false;
	return instance->isFinished;
}

bool AnimationSystem::SetAnimPlaybackSpeed(AnimInstanceHandle _handle, float _playbackSpeed)
{
	AnimInstanceData* instance{ Lookup(_handle) };
	if (!instance)
	{
		DEBUG_LOG_ERROR("アニメーション再生に無効なハンドルが渡されました\n");
		return false;
	}
	if (!std::isfinite(_playbackSpeed) || _playbackSpeed == 0.0f)
	{
		DEBUG_LOG_ERROR("再生速度には0以外の有限値を渡してください PlaybackSpeed : {}\n", _playbackSpeed);
		return false;
	}
	instance->playbackSpeed = _playbackSpeed;
	return true;
}

bool  AnimationSystem::CrossFade(AnimInstanceHandle _handle, int _clipIndex, float _duration, bool _isLoop, float _playbackSpeed)
{
	AnimInstanceData* instance{ Lookup(_handle) };
	if (!instance)
	{
		DEBUG_LOG_ERROR("LookUpに失敗しました\n");
		return false;
	}
	ModelData* model{ GraphicsResourceManager::Instance().Lookup(instance->modelHandle) };
	if (!model)
	{
		DEBUG_LOG_ERROR("不正なモデルが渡されています\n");
		return false;
	}
	if (instance->currentAnim < 0 || static_cast<std::size_t>(instance->currentAnim) >= model->animations.size())
	{
		DEBUG_LOG_ERROR("再生中のアニメーションクリップ番号が範囲外です\n");
		instance->isPlaying = false;
		return false;
	}
	if (_clipIndex < 0 || static_cast<std::size_t>(_clipIndex) >= model->animations.size())
	{
		DEBUG_LOG_ERROR("遷移先のアニメーションクリップ番号が範囲外です\n");
		return false;
	}

	const Animation& destination{ model->animations[_clipIndex] };
	if (!std::isfinite(destination.duration) || destination.duration <= 0.0f)
	{
		DEBUG_LOG_ERROR("遷移先クリップの長さが不正です\n");
		return false;
	}

	if (!std::isfinite(_duration) || _duration <= 0.0f || !std::isfinite(_playbackSpeed) || _playbackSpeed == 0.0)
	{
		DEBUG_LOG_ERROR("アニメーションの設定値に不正な値が渡されています\n");
		return false;
	}

	// CrossFadeのまでにPlayまたはPlayRangeが行われたかチェック
	const Animation& source{ model->animations[instance->currentAnim] };
	const bool hasValidSourceRange{
	std::isfinite(instance->playbackStartTime) && // スタート時が有効値か
	std::isfinite(instance->playbackEndTime) && // スタート時が有効値か
	instance->playbackStartTime >= 0.0f && // スタート時が0以上か
	instance->playbackStartTime <
		instance->playbackEndTime && // StartよりEndの方が大きいか
	instance->playbackEndTime <= source.duration // 再生終了時刻はアニメーションの長さの範囲内か
	};

	if (!hasValidSourceRange)
	{
		DEBUG_LOG_ERROR("CrossFadeの前にPlayまたはPlayRangeを実行してください\n");
		return false;
	}

	// クロスフェード中の割り込みなら今行っている姿勢を保存してそれを遷移元にする
	const bool isInterrupting{ instance->blend.isActive };
	if (isInterrupting)
	{
		const  std::vector<BoneLocalPose>* currentPose{ ComputeFinalLocalPose(*instance, *model) };
		instance->blendSnapshot = *currentPose;
	}

	// ブレンド設定をローカルに
	AnimationBlendState& blend{ instance->blend };
	blend.sourceAnim = instance->currentAnim;
	blend.sourceTime = instance->currentTime;
	blend.sourceStartTime = instance->playbackStartTime;
	blend.sourceEndTime = instance->playbackEndTime;
	blend.sourceIsLoop = instance->isLoop;

	blend.elapsedTime = 0.0f;
	blend.duration = _duration;
	blend.isFromSnapshot = isInterrupting;
	blend.isActive = true;

	blend.sourcePlaybackSpeed = instance->playbackSpeed;
	instance->currentAnim = _clipIndex;
	instance->playbackStartTime = 0.0f;
	instance->playbackEndTime = destination.duration;
	instance->playbackSpeed = _playbackSpeed;
	instance->currentTime = _playbackSpeed > 0.0f ? 0.0f : destination.duration;

	instance->isPaused = false;
	instance->isLoop = _isLoop;
	instance->isPlaying = true;
	instance->isFinished = false;

	return true;
}

AnimInstanceData* AnimationSystem::Lookup(AnimInstanceHandle _handle)
{
	if (!_handle.IsValid())
	{
		DEBUG_LOG_ERROR("無効なハンドルです\n");
		return nullptr; // 無効なハンドルならnull
	}

	int packed{ _handle.GetRaw(PassKey{}) }; // 生の値(内部ハンドルを取得)
	int index{ UnpackIndex(packed) }; // index部分を取り出す
	// 範囲外チェック
	if (index < 0 || index >= static_cast<int>(slots.size()))
	{
		DEBUG_LOG_ERROR("ハンドルに範囲外のサイズが渡されました\n");
		return nullptr; // 範囲チェック
	}
	AnimInstanceSlot& slot{ slots[index] }; // スロットの指定ハンドル部分を取り出す
	// 世代チェック
	if (UnpackGen(packed) != static_cast<int>(slot.generation))
	{
		DEBUG_LOG_WARNING("世代が異なります\n");
		return nullptr; // 世代チェック
	}
	return &slot.data; // 実体を返す
}

bool AnimationSystem::GetBoneMatrix(AnimInstanceHandle _handle, int _boneIndex, Mat4x4& _outMatrix)
{
	AnimInstanceData* data{ Lookup(_handle) };
	if (!data)
	{
		DEBUG_LOG_ERROR("AnimInstanceDataのlookupに失敗しました\n");
		return false;
	}

	std::size_t boneIndex{ static_cast<std::size_t>(_boneIndex)};
	if (boneIndex >= data->globalPoses.size())
	{
		DEBUG_LOG_ERROR("boneIndexが配列外です\n");
		return false;
	}

	_outMatrix = data->globalPoses[boneIndex];
	return true;
}

bool AnimationSystem::GetSocketMatrix(AnimInstanceHandle _handle, int _socketIndex, Mat4x4& _outMatrix)
{
	AnimInstanceData* data{ Lookup(_handle) };
	if (!data)
	{
		DEBUG_LOG_ERROR("AnimInstanceHandleのLookupに失敗しました\n");
		return false;
	}

	ModelData* modelData{ GraphicsResourceManager::Instance().Lookup(data->modelHandle) };
	if (!modelData)
	{
		DEBUG_LOG_ERROR("AnimData内のModleHandleのLookupに失敗しました\n");
		return false;
	}

	std::size_t socketIndex{ static_cast<std::size_t>(_socketIndex) };
	if (socketIndex >= modelData->sockets.size())
	{
		DEBUG_LOG_ERROR("socketIndexが配列外です\n");
		return false;
	}

	const ModelSocket& socket{ modelData->sockets[socketIndex] };
	std::size_t boneIndex{ static_cast<std::size_t>(socket.boneIndex) };
	if (boneIndex >= data->globalPoses.size())
	{
		DEBUG_LOG_ERROR("Socketが付いているboneIndexが配列外です\n");
		return false;
	}

	// 行ベクトルなので Socketの空間 → Boneの空間 → モデル空間 の順に掛ける
	_outMatrix = socket.localToBone * data->globalPoses[boneIndex];
	return true;
}

bool  AnimationSystem::SetRootMotionBone(AnimInstanceHandle _handle, int _boneIndex)
{
	AnimInstanceData* data{ Lookup(_handle) };
	if (!data)
	{
		DEBUG_LOG_ERROR("AnimInstanceDataのlookupに失敗しました\n");
		return false;
	}
	data->rootMotionBone = _boneIndex;
	data->rootMotionDelta = Vector3::Zero;
	return true;
}

bool  AnimationSystem::ConsumeRootMotion(AnimInstanceHandle _handle, Vector3& _outDelta)
{
	AnimInstanceData* data{ Lookup(_handle) };
	if (!data)
	{
		DEBUG_LOG_ERROR("AnimInstanceDataのlookupに失敗しました\n");
		return false;
	}
	_outDelta = data->rootMotionDelta;
	data->rootMotionDelta = Vector3::Zero;
	return true;
}

bool AnimationSystem::Destroy(AnimInstanceHandle _handle)
{
	// ハンドルの正当性をLookupで検査する
	AnimInstanceData* data{ Lookup(_handle) };
	if (!data)
	{
		DEBUG_LOG_ERROR("不正なハンドルが渡されました\n");
		return false;
	}

	const int index{ UnpackIndex(_handle.GetRaw(PassKey{}))};
	slots[index].data = AnimInstanceData{};
	slots[index].generation = NextGeneration(slots[index].generation); // 世代を上げて破棄前のハンドルを再利用できなくする
	freeList.push(index); // この位置を使えるようにする
	return true;
}

const std::vector<AnimationSystem::BoneLocalPose>* AnimationSystem::ComputeFinalLocalPose(AnimInstanceData& _instance, const ModelData& _model)
{
	const Animation& destination{ _model.animations[_instance.currentAnim] }; // アニメーションを取り出す
	SampleAnimationTRS(destination, _model.bones, _instance.currentTime, destinationPoseCache);

	// Root Motionを取り出すBoneは水平の位置を再生開始時刻の値に固定する
	const bool hasRootMotion{ _instance.rootMotionBone >= 0 && static_cast<std::size_t>(_instance.rootMotionBone) < _model.bones.size() };
	if (hasRootMotion)
	{
		const Vector3 anchor{ SampleBoneTranslation(destination, _model.bones, _instance.rootMotionBone, _instance.playbackStartTime) };
		BoneLocalPose& rootPose{ destinationPoseCache[_instance.rootMotionBone] };
		rootPose.translation.x = anchor.x;
		rootPose.translation.z = anchor.z;
		if (_instance.isRootMotionVertical) rootPose.translation.y = anchor.y;
	}

	AnimationBlendState& blend{ _instance.blend };
	if (!blend.isActive) return &destinationPoseCache;

	// 遷移元の姿勢を決める 割り込み後は保存した姿勢 そうでなければ遷移元クリップから読む
	const std::vector<BoneLocalPose>* sourcePoses{ &sourcePoseCache };
	if (blend.isFromSnapshot)
	{
		if (_instance.blendSnapshot.size() != _model.bones.size())
		{
			DEBUG_LOG_ERROR("クロスフェードの遷移元として保存した姿勢のBone数が合いません\n");
			blend.isActive = false;
			return &destinationPoseCache;
		}
		sourcePoses = &_instance.blendSnapshot;
	}
	else
	{
		const bool hasValidSource{ blend.sourceAnim >= 0 && static_cast<std::size_t>(blend.sourceAnim) < _model.animations.size() }; // 遷移元が範囲内か
		if (!hasValidSource)
		{
			DEBUG_LOG_ERROR("クロスフェードの遷移元が無効です\n");
			blend.isActive = false;
			return &destinationPoseCache;
		}
		const Animation& source{ _model.animations[blend.sourceAnim] };
		SampleAnimationTRS(source, _model.bones, blend.sourceTime, sourcePoseCache);

		if (hasRootMotion)
		{
			const Vector3 anchor{ SampleBoneTranslation(source, _model.bones, _instance.rootMotionBone, blend.sourceStartTime) };
			BoneLocalPose& rootPose{ sourcePoseCache[_instance.rootMotionBone] };
			rootPose.translation.x = anchor.x;
			rootPose.translation.z = anchor.z;
			if (_instance.isRootMotionVertical) rootPose.translation.y = anchor.y;
		}
	}

	const float t{ std::clamp(blend.elapsedTime / blend.duration, 0.0f, 1.0f) }; // 混ぜ具合
	blendedPoseCache.resize(_model.bones.size());
	for (std::size_t i = 0; i < _model.bones.size(); i++)
	{
		const BoneLocalPose& sourcePose{ (*sourcePoses)[i] };
		const BoneLocalPose& destinationPose{ destinationPoseCache[i] };
		BoneLocalPose& blendedPose{ blendedPoseCache[i] };

		// 各ポーズを補間
		blendedPose.translation = Vector3::Lerp(sourcePose.translation, destinationPose.translation, t);
		blendedPose.rotation = Quaternion::Slerp(sourcePose.rotation, destinationPose.rotation, t);
		blendedPose.scale = Vector3::Lerp(sourcePose.scale, destinationPose.scale, t);
	}
	return &blendedPoseCache;
}

void AnimationSystem::UpdateGlobalPose(AnimInstanceData& _instance)
{
	ModelData* model{ GraphicsResourceManager::Instance().Lookup(_instance.modelHandle) }; // データ部分を分解する
	if (!model) return;

	// 初回もしくはサイズが違ったときに確保しなおす
	if (_instance.globalPoses.size() != model->bones.size())
	{
		_instance.globalPoses.resize(model->bones.size()); // globalPoseのサイズ確保
		_instance.skinningMatrices.resize(model->bones.size()); // スキニング行列のサイズ確保
	}

	// アニメーションが存在し、指定番号が配列の範囲内か確認する
	const bool hasValidAnimation{ !model->animations.empty() && _instance.currentAnim >= 0 && static_cast<size_t>(_instance.currentAnim) < model->animations.size() };
	// アニメーションが存在するモデルのなのに範囲外を指定した場合は警告を出す
	if (!hasValidAnimation && !model->animations.empty()) DEBUG_LOG_WARNING("指定されたアニメーションが範囲外です。バインドポーズで描画します");

	// 補間したlocalposeを入れる一次領域を使いまわす(reserveをしているため必要な容量があればメモリの再確保が起きない)
	localPoseCache.resize(model->bones.size());
	if (hasValidAnimation)
	{
		const std::vector<BoneLocalPose>* finalPose{ ComputeFinalLocalPose(_instance, *model) }; // 最終的なポーズ
		for (std::size_t i = 0; i < model->bones.size(); i++)
		{
			const BoneLocalPose& pose{ (*finalPose)[i] };
			const Mat4x4 translation{ Mat4x4::MakeTranslation(pose.translation) };
			const Mat4x4 rotation{ pose.rotation.ToMat4x4() };
			const Mat4x4 scale{ Mat4x4::MakeScaling(pose.scale) };
			localPoseCache[i] = scale * rotation * translation;
		}
	}

	// ボーン数分回してglobal行列を求める
	for (size_t i = 0; i < model->bones.size(); i++)
	{
		const Bone& bone{ model->bones[i] };  // ボーンを取り出す 
		// アニメーションがあれば更新されたボーンのローカルポーズ、そうでなければバインドポーズ
		Mat4x4 local{ hasValidAnimation ? localPoseCache[i] : model->bones[i].localPose };

		if (bone.parentIndex < 0)
		{
			// Rootはローカルポーズがそのままグローバル行列になる(Armature変換をおこなう)
			_instance.globalPoses[i] = local * model->skeletonRoot;
		}
		else
		{
			// 自身のローカルと親との乗算を行うことで自身のglobalposeを求めることができる(親が先計算されていることが前提)
			_instance.globalPoses[i] = local * _instance.globalPoses[bone.parentIndex];
		}
	}

	// スキニング行列の計算
	for (size_t i = 0; i < model->bones.size(); i++)
	{
		// 行優先のためIBM * Globalにする
		_instance.skinningMatrices[i] = model->bones[i].inverseBindMatrix * _instance.globalPoses[i];
	}
}

void AnimationSystem::SampleAnimationTRS(const Animation& _animation, const std::vector<Bone>& _bones, float _time, std::vector<BoneLocalPose>& _outPoses)
{
	size_t boneCount{ _bones.size() }; // ボーン数
	_outPoses.resize(boneCount);

	// バインドポーズのローカルポーズからTRSを取り出して初期化
	for (size_t i = 0; i < boneCount; i++)
	{
		_outPoses[i].translation = _bones[i].bindTranslation;
		_outPoses[i].rotation = _bones[i].bindRotation;
		_outPoses[i].scale = _bones[i].bindScale;
	}

	// 全チャンネルを回してアニメーションされるボーンを上書きする
	for (const AnimChannel& ch : _animation.channels)
	{
		if (ch.times.empty() || ch.times.size() != ch.values.size())
		{
			DEBUG_LOG_WARNING("アニメーションチャンネルのキーフレームデータが不正です TimeCount : {} ValueCount : {}\n", ch.times.size(), ch.values.size());
			// このチャンネルは適用せず、バインド姿勢を維持する
			continue;
		}

		Vector4 v{ SampleChannel(ch, _time) }; // このチャンネルの補間値

		const int bone{ ch.boneIndex };
		if (bone < 0 || static_cast<std::size_t>(bone) >= boneCount)
		{
			DEBUG_LOG_WARNING("アニメーションチャンネルのBoneIndexが範囲外です BoneIndex : {} BoneCount : {}\n", bone, boneCount);
			continue;
		}

		switch (ch.path)
		{
		case AnimPath::Translation: _outPoses[bone].translation = Vector3{ v.x, v.y, v.z }; break;
		case AnimPath::Rotation: _outPoses[bone].rotation = Quaternion{ v }; break;
		case AnimPath::Scale: _outPoses[bone].scale = Vector3{ v.x, v.y, v.z }; break;
		}
	}
}

Vector3 AnimationSystem::SampleBoneTranslation(const Animation& _animation, const std::vector<Bone>& _bones, int _boneIndex, float _time)
{
	for (const AnimChannel& ch : _animation.channels)
	{
		if (ch.boneIndex != _boneIndex || ch.path != AnimPath::Translation) continue;
		if (ch.times.empty() || ch.times.size() != ch.values.size()) break;
		const Vector4 value{ SampleChannel(ch, _time) };
		return Vector3{ value.x, value.y, value.z };
	}
	// このBoneを動かすチャンネルがないクリップはバインド時の位置のまま
	return _bones[static_cast<std::size_t>(_boneIndex)].bindTranslation;
}

Vector3 AnimationSystem::ComputeRootMotionDelta(const Animation& _animation, const std::vector<Bone>& _bones, int _boneIndex, float _previousTime, float _currentTime, float _startTime, float _endTime, bool _isLoop, float _playbackSpeed, bool _isVertical)
{
	// 前回の時間と今の時間のBoneの平行移動を取り出す
	const Vector3 previous{ SampleBoneTranslation(_animation, _bones, _boneIndex, _previousTime) };
	const Vector3 current{ SampleBoneTranslation(_animation, _bones, _boneIndex, _currentTime) };

	// ループで折り返したか 順再生なら時刻が戻り 逆再生なら時刻が進んでいる
	const bool isWrapped{ _isLoop && ((_playbackSpeed > 0.0f && _currentTime < _previousTime) || (_playbackSpeed < 0.0f && _currentTime > _previousTime)) };

	Vector3 delta{ current - previous };
	if (isWrapped)
	{
		// 折り返しの前(区間の端まで)と後(反対の端から)を別々に足す 単純に引くと1周ぶん逆向きに飛ぶ
		const Vector3 start{ SampleBoneTranslation(_animation, _bones, _boneIndex, _startTime) };
		const Vector3 end{ SampleBoneTranslation(_animation, _bones, _boneIndex, _endTime) };
		delta = _playbackSpeed > 0.0f ? (end - previous) + (current - start) : (start - previous) + (current - end);
	}

	// 上下の動きは設定されていなければ0にする
	if (!_isVertical) delta.y = 0.0f;
	return delta;
}

Vector4 AnimationSystem::SampleChannel(const AnimChannel& _channel, float _time)
{
	if (_channel.times.empty()) { return Vector4{}; } // キーフレームが0個の場合
	if (_channel.times.size() == 1) { return _channel.values[0]; } // キーフレームが1つなら補完せずにそのまま返す

	// 最初のキーフレームより前の位置の境界
	if (_time <= _channel.times.front()) { return _channel.values.front(); } // 補完せずに最初の要素を返す
	// 最後のキーフレームより後の位置の境界
	if (_time >= _channel.times.back()) { return _channel.values.back(); } // 補完せずに最後の要素を返す

	// 補完する二点間を探索する
	auto it{ std::upper_bound(_channel.times.begin(), _channel.times.end(), _time) }; // 二分探索を行い入力された時間の次に大きい要素のイテレータを取得する(O(logN))
	int index1{ static_cast<int>(it - _channel.times.begin()) }; // 後の要素のインデックス
	int index0{ index1 - 1 }; // 前の要素のインデックス

	// 今の場所 / 全体で0-1の補完率を求める
	float ratio{ (_time - _channel.times[index0]) / (_channel.times[index1] - _channel.times[index0]) }; // 補完率
	if (_channel.path == AnimPath::Rotation)
	{
		// 回転であればSlerpで補完する
		Quaternion q0{ _channel.values[index0] }; // 前の値の四元数
		Quaternion q1{ _channel.values[index1] }; // 後の値の四元数
		Quaternion result{ Quaternion::Slerp(q0, q1, ratio) };  // 球面線形補完を行う
		return Vector4{ result.x, result.y, result.z, result.w };
	}
	else
	{
		// 通常の補完
		Vector4 v0{ _channel.values[index0] }; // 前の値
		Vector4 v1{ _channel.values[index1] }; // 後の値
		return v0 + (v1 - v0) * ratio; // 開始地点 + 全体 * 補完率でどのくらい進んだかを求める
	}
}
