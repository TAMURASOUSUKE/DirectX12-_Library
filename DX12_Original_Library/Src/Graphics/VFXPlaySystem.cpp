#include <cstddef>
#include <cstring>
#include <utility>
#include <vector>
#include <algorithm>
#include <array>
#include "CameraSystem.h"
#include "GraphicsGPUTimingSystem.h"
#include "GraphicsInternalConstant.h"
#include "../Debug/DebugLogs.h"
#include "../Core/Handle/HandlePacking.h"
#include "GraphicsResourceManager.h"
#include "VFXMeshSystem.h"
#include "VFXPlaySystem.h"

bool VFXPlaySystem::Setup(VFXMeshSystem& _meshSystem, const CameraSystem& _cameraSystem)
{
	if (isInitialized)
	{
		DEBUG_LOG_WARNING("VFXPlaySystemはすでに初期化されています\n");
		return false;
	}

	meshSystem = &_meshSystem;
	cameraSystem = &_cameraSystem;
	isInitialized = true;
	return true;
}

void VFXPlaySystem::Shutdown()
{
	for (VFXPlaySlot& slot : slots)
	{
		ReleaseResources(slot.data);
	}

	slots.clear();
	usedSlotCount = 0;
	particleKinds.clear();
	dispatchRequests.clear();
	meshKinds.clear();
	trailPoints.clear();
	meshSystem = nullptr;
	cameraSystem = nullptr;
	isInitialized = false;
}

VFXParticleKindHandle VFXPlaySystem::RegisterParticle(const VFXParticleDesc& _desc)
{
	if (!isInitialized)
	{
		DEBUG_LOG_ERROR("VFXPlaySystemが初期化されません\n");
		return  VFXParticleKindHandle{};
	}

	if (!_desc.material.IsValid() || !_desc.updatePipeline.IsValid() || !_desc.resetPipeline.IsValid())
	{
		DEBUG_LOG_ERROR("VFX粒子の種類のMaterialまたはPipelineが無効です\n");
		return VFXParticleKindHandle{};
	}

	if (_desc.particleCount == 0 || _desc.maxInstances == 0 || _desc.duration <= 0.0f)
	{
		DEBUG_LOG_ERROR("VFX粒子の種類のparticleCount maxInstances durationが不正です\n");
		return VFXParticleKindHandle{};
	}

	if (usedSlotCount + _desc.maxInstances > MAX_VFX_PLAY_SLOT_COUNT)
	{
		DEBUG_LOG_ERROR("VFXの再生枠が上限を超えます\n");
		return VFXParticleKindHandle{};
	}

	GraphicsResourceManager& resourceManager{ GraphicsResourceManager::Instance() };

	// 粒子Bufferは全要素0で作る
	const std::vector<std::byte> zeroParticles(static_cast<std::size_t>(_desc.particleCount) * VFX_PARTICLE_STRIDE); // 個数 * 一つのサイズ

	const std::uint32_t zeroCounter{ 0 };
	GPUBufferDesc particleDesc{};
	particleDesc.elementCount = _desc.particleCount;
	particleDesc.elementStride = VFX_PARTICLE_STRIDE;
	particleDesc.allowUnorderedAccess = true;
	GPUBufferDesc counterDesc{};
	counterDesc.elementCount = 1; // カウンター1つ
	counterDesc.elementStride = sizeof(uint32_t);
	counterDesc.allowUnorderedAccess = true;

	VFXParticleKindData particleKind{};
	particleKind.desc = _desc;
	particleKind.slotIndices.reserve(_desc.maxInstances);
	const int particleKindIndex{ static_cast<int>(particleKinds.size()) };

	for (std::uint32_t i = 0; i < _desc.maxInstances; i++)
	{
		VFXPlaySlot slot{};
		slot.data.particleKindIndex = particleKindIndex;
		slot.data.particleBuffer = resourceManager.CreateGPUBuffer(particleDesc, zeroParticles.data(), zeroParticles.size());
		slot.data.counterBuffer = resourceManager.CreateGPUBuffer(counterDesc, &zeroCounter, sizeof(zeroCounter));
		slot.data.material = resourceManager.CloneMaterial(_desc.material);

		const bool isCreated{ slot.data.particleBuffer.IsValid() && slot.data.counterBuffer.IsValid() && slot.data.material.IsValid() };
		if (!isCreated || !resourceManager.SetMaterialBuffer(slot.data.material, 0, slot.data.particleBuffer))
		{
			// 作りかけを全部捨てる
			ReleaseResources(slot.data);
			for (int createdIndex : particleKind.slotIndices)
			{
				FreeSlot(createdIndex);
			}
			DEBUG_LOG_ERROR("VFXの再生枠の作成に失敗しました\n");
			return VFXParticleKindHandle{};
		}
		particleKind.slotIndices.push_back(AllocateSlot(slot.data));
	}
	particleKinds.push_back(std::move(particleKind));
	return VFXParticleKindHandle{ PassKey{}, particleKindIndex };
}

VFXMeshKindHandle VFXPlaySystem::RegisterMesh(const VFXMeshDesc& _desc)
{
	if (!isInitialized)
	{
		DEBUG_LOG_ERROR("VFXPlaySystemが初期化されていません\n");
		return VFXMeshKindHandle{};
	}

	if (!_desc.material.IsValid() || _desc.maxInstances == 0 || _desc.duration <= 0.0f)
	{
		DEBUG_LOG_ERROR("VFXメッシュの種類のmaterial maxInstances durationが不正です\n");
		return VFXMeshKindHandle{};
	}

	const bool isTrail{ _desc.shape == VFXMeshShape::Trail };
	if (isTrail && (_desc.trailPointCount < 2 || _desc.trailPointCount * 2 > MAX_VFX_VERTEX_COUNT || _desc.trailPointLife <= 0.0f))
	{
		DEBUG_LOG_ERROR("VFXの帯のtrailPointCount trailPointLifeが不正です\n");
		return VFXMeshKindHandle{};
	}

	if (usedSlotCount + _desc.maxInstances > MAX_VFX_PLAY_SLOT_COUNT)
	{
		DEBUG_LOG_ERROR("VFXの再生枠が上限を超えます\n");
		return VFXMeshKindHandle{};
	}

	GraphicsResourceManager& resourceManager{ GraphicsResourceManager::Instance() };

	VFXMeshKindData meshKind{};
	meshKind.desc = _desc;
	meshKind.slotIndices.reserve(_desc.maxInstances);
	const int meshKindIndex{ static_cast<int>(meshKinds.size()) };

	for (std::uint32_t i = 0; i < _desc.maxInstances; i++)
	{
		VFXPlaySlot slot{};
		slot.data.meshKindIndex = meshKindIndex;
		slot.data.material = resourceManager.CloneMaterial(_desc.material);
		if (!slot.data.material.IsValid())
		{
			// 作りかけを全部捨てる
			for (int createdIndex : meshKind.slotIndices)
			{
				FreeSlot(createdIndex);
			}
			DEBUG_LOG_ERROR("VFXメッシュの再生枠の作成に失敗しました\n");
			return VFXMeshKindHandle{};
		}
		if (isTrail)
		{
			// この枠の点の区間を全体の配列の末尾に割り当てる
			slot.data.trailStart = static_cast<int>(trailPoints.size());
			slot.data.trailCapacity = static_cast<int>(_desc.trailPointCount);
			trailPoints.resize(trailPoints.size() + _desc.trailPointCount);
		}
		meshKind.slotIndices.push_back(AllocateSlot(slot.data));
	}

	// 帯の頂点の使い回し領域を一番長い帯に合わせておく
	if (isTrail) trailVertexScratch.reserve(static_cast<std::size_t>(_desc.trailPointCount) * 2);

	meshKinds.push_back(std::move(meshKind));
	return VFXMeshKindHandle{ PassKey{}, meshKindIndex };
}

bool VFXPlaySystem::Unregister(VFXParticleKindHandle _particleKind)
{
	const int index{ _particleKind.GetRaw(PassKey{}) };
	if (index < 0 || index >= static_cast<int>(particleKinds.size())) return false;

	// 台帳の席は残す 詰めると他の種類のハンドルの番号がずれる
	for (int slotIndex : particleKinds[index].slotIndices)
	{
		FreeSlot(slotIndex);
	}
	particleKinds[index] = VFXParticleKindData{};
	return true;
}

bool VFXPlaySystem::Unregister(VFXMeshKindHandle _meshKind)
{
	const int index{ _meshKind.GetRaw(PassKey{}) };
	if (index < 0 || index >= static_cast<int>(meshKinds.size())) return false;

	// 台帳の席は残す 詰めると他の種類のハンドルの番号がずれる
	for (int slotIndex : meshKinds[index].slotIndices)
	{
		FreeSlot(slotIndex);
	}
	meshKinds[index] = VFXMeshKindData{};
	return true;
}

bool VFXPlaySystem::SetDesc(VFXParticleKindHandle _particleKind, const VFXParticleDesc& _desc)
{
	const int index{ _particleKind.GetRaw(PassKey{}) };
	if (index < 0 || index >= static_cast<int>(particleKinds.size())) return false;

	// BufferとMaterialの複製は登録した時の値で作ってある
	VFXParticleDesc& current{ particleKinds[index].desc };
	if (current.material != _desc.material || current.particleCount != _desc.particleCount || current.maxInstances != _desc.maxInstances) return false;
	if (!_desc.updatePipeline.IsValid() || !_desc.resetPipeline.IsValid() || _desc.duration <= 0.0f) return false;
	current = _desc;
	return true;
}

bool VFXPlaySystem::SetDesc(VFXMeshKindHandle _meshKind, const VFXMeshDesc& _desc)
{
	const int index{ _meshKind.GetRaw(PassKey{}) };
	if (index < 0 || index >= static_cast<int>(meshKinds.size())) return false;

	// Materialの複製と帯の点の区間は登録した時の値で作ってある
	VFXMeshDesc& current{ meshKinds[index].desc };
	if (current.material != _desc.material || current.shape != _desc.shape || current.maxInstances != _desc.maxInstances || current.trailPointCount != _desc.trailPointCount) return false;
	if (_desc.duration <= 0.0f || (_desc.shape == VFXMeshShape::Trail && _desc.trailPointLife <= 0.0f)) return false;
	current = _desc;
	return true;
}

VFXHandle VFXPlaySystem::Play(VFXParticleKindHandle _particleKind, const Vector3& _position)
{
	if (!isInitialized) return VFXHandle{};

	if (!_particleKind.IsValid())
	{
		DEBUG_LOG_ERROR("無効なVFXParticleKindHandleです\n");
		return VFXHandle{};
	}
	const int particleKindIndex{ _particleKind.GetRaw(PassKey{}) };
	if (particleKindIndex < 0 || particleKindIndex >= static_cast<int>(particleKinds.size()))
	{
		DEBUG_LOG_ERROR("範囲外のVFXParticleKindHandleです\n");
		return VFXHandle{};
	}

	// 空き枠を線形に探す
	for (int slotIndex : particleKinds[particleKindIndex].slotIndices)
	{
		VFXPlaySlot& slot{ slots[slotIndex] };
		if (slot.data.isPlaying) continue;

		slot.data.isPlaying = true;
		slot.data.elapsed = 0.0f;
		slot.data.position = _position;
		slot.data.previousPosition = _position;
		slot.data.rotation = Quaternion::Identity;
		slot.data.scale = Vector3::One;
		slot.data.color = Vector4::One;
		return VFXHandle{ PassKey{}, Pack(slotIndex, static_cast<int>(slot.generation)) };
	}

	droppedPlayCount++;
	return VFXHandle{};
}

VFXHandle VFXPlaySystem::Play(VFXMeshKindHandle _meshKind, const Vector3& _position, const Quaternion& _rotation)
{
	if (!isInitialized) return VFXHandle{};

	if (!_meshKind.IsValid())
	{
		DEBUG_LOG_ERROR("無効なVFXMeshKindHandleです\n");
		return VFXHandle{};
	}
	const int meshKindIndex{ _meshKind.GetRaw(PassKey{}) };
	if (meshKindIndex < 0 || meshKindIndex >= static_cast<int>(meshKinds.size()))
	{
		DEBUG_LOG_ERROR("範囲外のVFXMeshKindHandleです\n");
		return VFXHandle{};
	}

	// 空き枠を線形に探す
	for (int slotIndex : meshKinds[meshKindIndex].slotIndices)
	{
		VFXPlaySlot& slot{ slots[slotIndex] };
		if (slot.data.isPlaying) continue;

		slot.data.isPlaying = true;
		slot.data.elapsed = 0.0f;
		slot.data.position = _position;
		slot.data.previousPosition = _position;
		slot.data.rotation = _rotation;
		slot.data.scale = Vector3::One;
		slot.data.color = Vector4::One;
		slot.data.trailHead = 0;
		slot.data.trailCount = 0;
		return VFXHandle{ PassKey{}, Pack(slotIndex, static_cast<int>(slot.generation)) };
	}

	droppedPlayCount++;
	return VFXHandle{};
}

bool VFXPlaySystem::Update(VFXHandle _handle, float _deltaTime)
{
	VFXPlayData* data{ Lookup(_handle) };
	if (!data) return false;

	// メッシュ(板 帯)の枠は粒子の台帳を読む前に分ける
	if (data->meshKindIndex >= 0)
	{
		const VFXMeshDesc& meshDesc{ meshKinds[data->meshKindIndex].desc };
		data->elapsed += _deltaTime;

		// ここで種類で分ける
		if (meshDesc.shape == VFXMeshShape::Trail) return UpdateTrail(_handle, *data, meshDesc, _deltaTime);
		return UpdateQuad(_handle, *data, meshDesc);
	}

	const VFXParticleDesc& desc{ particleKinds[data->particleKindIndex].desc };

	data->elapsed += _deltaTime;

	// 終了 = 発生終了 + 粒子の最大寿命 GPUから読み戻さずに時間だけで判定する
	if (data->elapsed >= desc.duration + desc.parameter.lifeMax)
	{
		Release(_handle);
		return false;
	}

	// 再生全体(発生 + 余韻)に対する進み具合をMaterialへ渡す
	WriteTimeParameter(data->material, data->elapsed, desc.duration + desc.parameter.lifeMax);

	// 発生中かつ時間が進んでいるときだけ発生させる(dt = 0 のヒットストップ中に粒子が積み上がらないように)
	const bool isEmitting{ data->elapsed < desc.duration && _deltaTime > 0.0f };
	Vector3 emitVelocity{ Vector3::Zero };
	if (_deltaTime > 0.0f) emitVelocity = (data->position - data->previousPosition) / _deltaTime;
	data->previousPosition = data->position;

	PushDispatchRequests(*data, desc, _deltaTime, isEmitting ? desc.emitPerFrame : 0u, emitVelocity);

	if (!meshSystem->RegisterInstanced(data->material, desc.particleCount, data->position)) DEBUG_LOG_ERROR("VFX粒子の描画登録に失敗しました\n");
	return true;
}

bool VFXPlaySystem::SetPosition(VFXHandle _handle, const Vector3& _position)
{
	VFXPlayData* data{ Lookup(_handle) };
	if (!data) return false;
	data->position = _position;
	return true;
}

bool VFXPlaySystem::SetTransform(VFXHandle _handle, const Vector3& _position, const Quaternion& _rotation, const Vector3& _scale)
{
	VFXPlayData* data{ Lookup(_handle) };
	if (!data) return false;
	data->position = _position;
	data->rotation = _rotation;
	data->scale = _scale;
	return true;
}

bool VFXPlaySystem::SetColor(VFXHandle _handle, const Vector4& _color)
{
	VFXPlayData* data{ Lookup(_handle) };
	if (!data) return false;
	data->color = _color;
	return true;
}

bool VFXPlaySystem::IsFinished(VFXHandle _handle)
{
	return Lookup(_handle) == nullptr;
}

bool VFXPlaySystem::Stop(VFXHandle _handle, bool _immediate)
{
	VFXPlayData* data{ Lookup(_handle) };
	if (!data) return false;

	if (data->meshKindIndex >= 0)
	{
		const VFXMeshDesc& meshDesc{ meshKinds[data->meshKindIndex].desc };
		// 帯の既定は点の受け付けだけ止めて残りが寿命で消えるのを待つ
		if (meshDesc.shape == VFXMeshShape::Trail && !_immediate)
		{
			if (data->elapsed < meshDesc.duration) data->elapsed = meshDesc.duration;
			return true;
		}
		// 板は余韻が無いのでどちらの止め方でもすぐ枠を返す
		Release(_handle);
		return true;
	}

	const VFXParticleDesc& desc{ particleKinds[data->particleKindIndex].desc };

	if (!_immediate)
	{
		// 経過を寿命まで飛ばすと発生が止まり残った粒子は自然に消える
		if (data->elapsed < desc.duration) data->elapsed = desc.duration;
		return true;
	}

	// 即時 寿命の最大値より大きいdtで1回更新して全粒子のlifeを0以下にしてから枠を返す(描画登録はしない)
	PushDispatchRequests(*data, desc, desc.parameter.lifeMax + 1.0f, 0u, Vector3::Zero);
	Release(_handle);
	return true;
}

bool VFXPlaySystem::SetTrailPoint(VFXHandle _handle, const Vector3& _left, const Vector3& _right)
{
	VFXPlayData* data{ Lookup(_handle) };
	if (!data) return false;

	if (data->meshKindIndex < 0) return false;

	const VFXMeshDesc& desc{ meshKinds[data->meshKindIndex].desc };
	if (desc.shape != VFXMeshShape::Trail) return false;

	// 受け付けの秒数を過ぎていたら足さない
	if (data->elapsed >= desc.duration) return false;

	const int capacity{ static_cast<int>(desc.trailPointCount) };
	VFXTrailPoint* points{ trailPoints.data() + data->trailStart };
	if (data->trailCount < capacity)
	{
		// 空きがあるので一番新しい位置へ足す
		points[(data->trailHead + data->trailCount) % capacity] = VFXTrailPoint{ _left, _right, 0.0f };
		data->trailCount++;
	}
	else
	{
		// いっぱいなら一番古い点に上書きして先頭を1つ進める
		points[data->trailHead] = VFXTrailPoint{ _left, _right, 0.0f };
		data->trailHead = (data->trailHead + 1) % capacity;
	}
	return true;
}

#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)
VFXCost VFXPlaySystem::MeasureCost(VFXParticleKindHandle _particleKind)
{
	const int index{ _particleKind.GetRaw(PassKey{}) };
	if (index < 0 || index >= static_cast<int>(particleKinds.size())) return VFXCost{};
	return SumCost(particleKinds[index].slotIndices);
}

VFXCost VFXPlaySystem::MeasureCost(VFXMeshKindHandle _meshKind)
{
	const int index{ _meshKind.GetRaw(PassKey{}) };
	if (index < 0 || index >= static_cast<int>(meshKinds.size())) return VFXCost{};
	return SumCost(meshKinds[index].slotIndices);
}
#endif

VFXPlayData* VFXPlaySystem::Lookup(VFXHandle _handle)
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
	VFXPlaySlot& slot{ slots[index] }; // スロットの指定ハンドル部分を取り出す
	// 世代チェック
	if (UnpackGen(packed) != static_cast<int>(slot.generation))
	{
		DEBUG_LOG_WARNING("世代が異なります\n");
		return nullptr; // 世代チェック
	}
	return &slot.data; // 実体を返す
}

void VFXPlaySystem::Release(VFXHandle _handle)
{
	VFXPlaySlot& slot{ slots[UnpackIndex(_handle.GetRaw(PassKey{}))] };
	slot.data.isPlaying = false;
	slot.generation = NextGeneration(slot.generation);
}

int VFXPlaySystem::AllocateSlot(const VFXPlayData& _data)
{
	usedSlotCount++;
	for (std::size_t i{ 0 }; i < slots.size(); i++)
	{
		// どの種類の枠でもない席が空き 世代は引き継いで古いハンドルを見分ける
		if (slots[i].data.particleKindIndex >= 0 || slots[i].data.meshKindIndex >= 0) continue;
		slots[i].data = _data;
		return static_cast<int>(i);
	}
	slots.push_back(VFXPlaySlot{ _data, 0 });
	return static_cast<int>(slots.size()) - 1;
}

void VFXPlaySystem::FreeSlot(int _slotIndex)
{
	VFXPlaySlot& slot{ slots[_slotIndex] };

	// このフレームに積んだ要求が消したBufferを指さないように外す
	const GPUBufferHandle particleBuffer{ slot.data.particleBuffer };
	const GPUBufferHandle counterBuffer{ slot.data.counterBuffer };
	if (counterBuffer.IsValid())
	{
		// 途中を消すので後ろから見る
		for (int i{ static_cast<int>(dispatchRequests.size()) - 1 }; i >= 0; i--)
		{
			const GPUBufferHandle output{ dispatchRequests[i].desc.outputs[0].buffer };
			if (output == particleBuffer || output == counterBuffer) dispatchRequests.erase(dispatchRequests.begin() + i);
		}
	}

	// 帯の点の区間を詰めて 後ろにあった区間の開始位置をずらす
	if (slot.data.trailCapacity > 0)
	{
		const int start{ slot.data.trailStart };
		const int capacity{ slot.data.trailCapacity };
		trailPoints.erase(trailPoints.begin() + start, trailPoints.begin() + start + capacity);
		for (VFXPlaySlot& other : slots)
		{
			if (other.data.trailCapacity > 0 && other.data.trailStart > start) other.data.trailStart -= capacity;
		}
	}

	ReleaseResources(slot.data);
	slot.data = VFXPlayData{};
	slot.generation = NextGeneration(slot.generation);
	usedSlotCount--;
}

void VFXPlaySystem::ReleaseResources(VFXPlayData& _data)
{
	GraphicsResourceManager& resourceManager{ GraphicsResourceManager::Instance() };
	if (_data.material.IsValid()) resourceManager.Unload(_data.material);
	if (_data.counterBuffer.IsValid()) resourceManager.Unload(_data.counterBuffer);
	if (_data.particleBuffer.IsValid()) resourceManager.Unload(_data.particleBuffer);
	_data.material = MaterialHandle{};
	_data.counterBuffer = GPUBufferHandle{};
	_data.particleBuffer = GPUBufferHandle{};
}

void VFXPlaySystem::PushDispatchRequests(const VFXPlayData& _data, const VFXParticleDesc& _desc, float _deltaTime, uint32_t _emitCount, const Vector3& _emitVelocity)
{
	// カウンタを0へ(1スレッド)
	ComputeDispatchRequest reset{};
	reset.desc.pipeline = _desc.resetPipeline;
	reset.desc.outputs[0] = _data.counterBuffer; // u0
	reset.desc.groupCountX = 1;
	dispatchRequests.push_back(reset);

	// 更新と発生(スレッド = 粒子) 種類の値をコピーして毎フレーム変わる6つだけ書き換える
	frameSeed++;
	ParticleUpdateParameter parameter{ _desc.parameter };
	parameter.emitPosition[0] = _data.position.x;
	parameter.emitPosition[1] = _data.position.y;
	parameter.emitPosition[2] = _data.position.z;
	parameter.deltaTime = _deltaTime;
	parameter.emitCount = _emitCount;
	parameter.particleCount = _desc.particleCount;
	parameter.randomSeed = frameSeed;
	parameter.emitVelocity[0] = _emitVelocity.x;
	parameter.emitVelocity[1] = _emitVelocity.y;
	parameter.emitVelocity[2] = _emitVelocity.z;

	// 枠ごとの向きと倍率と色を種類の値に掛ける 倍率は縦横で変えられないのでxを使う
	const Vector3 coneDirection{ _data.rotation.RotateVector(Vector3{ parameter.coneDirection[0], parameter.coneDirection[1], parameter.coneDirection[2] }) };
	parameter.coneDirection[0] = coneDirection.x;
	parameter.coneDirection[1] = coneDirection.y;
	parameter.coneDirection[2] = coneDirection.z;
	parameter.size *= _data.scale.x;
	parameter.spawnRadius *= _data.scale.x;
	parameter.speedMin *= _data.scale.x;
	parameter.speedMax *= _data.scale.x;
	parameter.color[0] *= _data.color.x;
	parameter.color[1] *= _data.color.y;
	parameter.color[2] *= _data.color.z;
	parameter.color[3] *= _data.color.w;

	ComputeDispatchRequest update{};
	update.desc.pipeline = _desc.updatePipeline;
	update.desc.outputs[0] = _data.particleBuffer; // u0
	update.desc.outputs[1] = _data.counterBuffer; // u1
	update.desc.groupCountX = (_desc.particleCount + VFX_PARTICLE_THREAD_PER_GROUP - 1) / VFX_PARTICLE_THREAD_PER_GROUP; // 切り上げ
	static_assert(sizeof(parameter) <= MAX_COMPUTE_PARAMETER_SIZE, "ParticleUpdateParameterがCompute定数の上限を超えています");
	std::memcpy(update.parameter.data(), &parameter, sizeof(parameter));
	update.parameterSize = sizeof(parameter);
	dispatchRequests.push_back(update);
}

bool VFXPlaySystem::UpdateQuad(VFXHandle _handle, VFXPlayData& _data, const VFXMeshDesc& _desc)
{
	// 終了 = 再生する秒数に達した
	if (_data.elapsed >= _desc.duration)
	{
		Release(_handle);
		return false;
	}

	WriteTimeParameter(_data.material, _data.elapsed, _desc.duration);

	// 板の右と上をモードから決める
	Vector3 right{ Vector3::Right };
	Vector3 up{ Vector3::Up };
	if (!VFXMeshSystem::ComputeQuadAxes(_desc.billboardMode, _data.rotation, _data.position, cameraSystem->GetCameraRotation(), cameraSystem->GetCameraPosition(), right, up))
	{
		DEBUG_LOG_ERROR("不明なBillboardModeが設定されています\n");
		return true;
	}

	const Vector3 halfRight{ right * (_desc.width * _data.scale.x * 0.5f) };
	const Vector3 halfUp{ up * (_desc.height * _data.scale.y * 0.5f) };
	const Vector4 color{ _desc.color.x * _data.color.x, _desc.color.y * _data.color.y, _desc.color.z * _data.color.z, _desc.color.w * _data.color.w };

	// TRIANGLESTRIPの並び 左上 右上 左下 右下
	const std::array<VFXVertex, 4> vertices
	{
		VFXMeshSystem::MakeVertex(_data.position - halfRight + halfUp, 0.0f, 0.0f, color),
		VFXMeshSystem::MakeVertex(_data.position + halfRight + halfUp, 1.0f, 0.0f, color),
		VFXMeshSystem::MakeVertex(_data.position - halfRight - halfUp, 0.0f, 1.0f, color),
		VFXMeshSystem::MakeVertex(_data.position + halfRight - halfUp, 1.0f, 1.0f, color),
	};
	if (!meshSystem->Register(vertices, _data.material)) DEBUG_LOG_ERROR("VFXの板の描画登録に失敗しました\n");
	return true;
}

bool VFXPlaySystem::UpdateTrail(VFXHandle _handle, VFXPlayData& _data, const VFXMeshDesc& _desc, float _deltaTime)
{
	const int capacity{ static_cast<int>(_desc.trailPointCount) };
	VFXTrailPoint* points{ trailPoints.data() + _data.trailStart };

	// 全部の点の秒数を進める
	for (int i = 0; i < _data.trailCount; i++)
	{
		points[(_data.trailHead + i) % capacity].age += _deltaTime;
	}

	// 寿命を過ぎた古い点を先頭から捨てる
	while (_data.trailCount > 0 && points[_data.trailHead].age >= _desc.trailPointLife)
	{
		_data.trailHead = (_data.trailHead + 1) % capacity; // 古い点をずらす
		_data.trailCount--; // 全体の数を減らす
	}

	// 終了 = 受け付けが終わり 残りの点が帯にならない数まで減った
	if (_data.elapsed >= _desc.duration && _data.trailCount < 2)
	{
		Release(_handle);
		return false;
	}

	WriteTimeParameter(_data.material, _data.elapsed, _desc.duration);

	// 2点無いと帯にならないので描かない
	if (_data.trailCount < 2) return true;

	// 古い順に左右の2頂点を並べる 長さ方向のUVは古い端が0 新しい端が1
	std::vector<VFXVertex>& vertices{ trailVertexScratch };
	vertices.clear();
	const float lengthStep{ 1.0f / static_cast<float>(_data.trailCount - 1) };
	const Vector4 baseColor{ _desc.color.x * _data.color.x, _desc.color.y * _data.color.y, _desc.color.z * _data.color.z, _desc.color.w * _data.color.w };
	for (int i = 0; i < _data.trailCount; i++)
	{
		const VFXTrailPoint& point{ points[(_data.trailHead + i) % capacity] };
		const float u{ lengthStep * static_cast<float>(i) };
		// 頂点色のαは点の新しさ 渡した直後が1 寿命で0
		const Vector4 color{ baseColor.x, baseColor.y, baseColor.z, baseColor.w * (1.0f - point.age / _desc.trailPointLife) };
		vertices.push_back(VFXMeshSystem::MakeVertex(point.left, u, 0.0f, color));
		vertices.push_back(VFXMeshSystem::MakeVertex(point.right, u, 1.0f, color));
	}
	if (!meshSystem->Register(vertices, _data.material)) DEBUG_LOG_ERROR("VFXの帯の描画登録に失敗しました\n");
	return true;
}

void VFXPlaySystem::WriteTimeParameter(MaterialHandle _material, float _elapsed, float _duration)
{
	VFXTimeParameter parameter{};
	parameter.progress = (std::min)(_elapsed / _duration, 1.0f);
	parameter.elapsed = _elapsed;
	parameter.duration = _duration;
	if (!GraphicsResourceManager::Instance().SetMaterialParameter(_material, VFX_TIME_PARAMETER_SLOT, &parameter, sizeof(parameter))) DEBUG_LOG_ERROR("VFXの時間の設定に失敗しました\n");
}

#if defined(_DEBUG) || defined(TSLIB_ENABLE_PROFILING)

VFXCost VFXPlaySystem::SumCost(const std::vector<int>& _slotIndices)
{
	VFXCost cost{};
	cost.slotCount = static_cast<int>(_slotIndices.size());
	for (int slotIndex : _slotIndices)
	{
		if (slots[slotIndex].data.isPlaying) cost.playingCount++;
	}
	if (!gpuTimingSystem) return cost;
	gpuTimingSystem->RequestWorkTiming();

	// 描画はMaterial DispatchはBufferが枠ごとに別の物なので 印が枠の物と同じ命令だけを足す
	for (const GraphicsGPUWorkTiming& work : gpuTimingSystem->GetLastWorks())
	{
		const bool isDraw{ work.key.material.IsValid() };
		if (!isDraw && !work.key.buffer.IsValid()) continue; // Textureへ書くDispatchは枠の物ではない
		const bool isOwn{ std::any_of(_slotIndices.begin(), _slotIndices.end(), [this, isDraw, &work](int _slotIndex)
			{
				const VFXPlayData& data{ slots[_slotIndex].data };
				return isDraw ? data.material == work.key.material : data.particleBuffer == work.key.buffer || data.counterBuffer == work.key.buffer;
			}) };
		if (!isOwn) continue;

		cost.gpuMilliseconds += work.milliseconds;
		cost.vertexCount += static_cast<int>(work.vertexCount);
		if (isDraw) cost.drawCount++;
		else cost.dispatchCount++;
	}
	return cost;
}

#endif
