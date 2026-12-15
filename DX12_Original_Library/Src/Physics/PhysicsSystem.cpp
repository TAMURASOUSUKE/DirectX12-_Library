#include <cmath>
#include <variant>
#include <array>
#include <algorithm>
#include <limits>
#include "PhysicsContactDispatch.h"
#include "PhysicsShapeTransform.h"
#include "PhysicsSolver.h"
#include "PhysicsValidation.h"
#include "../Core/Handle/HandlePacking.h"
#include "../Debug/DebugLogs.h"
#include "PhysicsInternalConstant.h"
#include "PhysicsSystem.h"

using  namespace::PhysicsContactDispatch;
using namespace::PhysicsShapeTransform;
using namespace::PhysicsSolver;
using namespace::PhysicsValidation;

namespace {
	// 一つのレイヤーが一つのCollisionMaskに入っているかを返す
	bool IsLayerMatched(std::uint32_t _layer, std::uint32_t _collisionMask)
	{
		// 渡されたMaskの中に自分が入っているか
		return (_layer & _collisionMask) != 0;
	}

	// 組の並び順で左が先か(Aの番号 同じならBの番号で比べる)
	bool IsPairBefore(const ContactPair& _left, const ContactPair& _right)
	{
		if (_left.indexA != _right.indexA) return _left.indexA < _right.indexA;
		return _left.indexB < _right.indexB;
	}

	// 10ビット数の各ビットの間に0を2つずつ挟む
	std::uint32_t ExpandBits(std::uint32_t _value)
	{
		// 早くするために直接計算する
		_value = (_value * 0x00010001u) & 0xFF0000FFu;
		_value = (_value * 0x00000101u) & 0x0F00F00Fu;
		_value = (_value * 0x00000011u) & 0xC30C30C3u;
		_value = (_value * 0x00000005u) & 0x49249249u;
		return _value;
	}

	// 0から1の位置3つからMorton番号を作る(各軸10bit合わせて30bit)
	std::uint32_t ComputeMortonCode(float _x, float _y, float _z)
	{
		const std::uint32_t cellX{ static_cast<std::uint32_t>(std::clamp(_x * MORTON_CELL_COUNT, 0.0f, MORTON_CELL_COUNT - 1)) };
		const std::uint32_t cellY{ static_cast<std::uint32_t>(std::clamp(_y * MORTON_CELL_COUNT, 0.0f, MORTON_CELL_COUNT - 1)) };
		const std::uint32_t cellZ{ static_cast<std::uint32_t>(std::clamp(_z * MORTON_CELL_COUNT, 0.0f, MORTON_CELL_COUNT - 1)) };
		return (ExpandBits(cellX) << 2) | (ExpandBits(cellY) << 1) | ExpandBits(cellZ);
	}

	// 2つの箱が重なっているか(1つの軸でも離れていれば重ならない)
	bool IsBoundsOverlapped(const BodyBounds& _a, const BodyBounds& _b)
	{
		if (_a.max.x < _b.min.x || _b.max.x < _a.min.x) return false;
		if (_a.max.y < _b.min.y || _b.max.y < _a.min.y) return false;
		if (_a.max.z < _b.min.z || _b.max.z < _a.min.z) return false;
		return true;
	}

	// 箱を点が入る大きさまで広げる
	BodyBounds ExpandBounds(const BodyBounds& _bounds, const Vector3& _point)
	{
		return BodyBounds{
			Vector3{ (std::min)(_bounds.min.x, _point.x), (std::min)(_bounds.min.y, _point.y), (std::min)(_bounds.min.z, _point.z) },
			Vector3{ (std::max)(_bounds.max.x, _point.x), (std::max)(_bounds.max.y, _point.y), (std::max)(_bounds.max.z, _point.z) }
		};
	}

	// 自分から相手を探すBodyか
	bool IsBroadPhaseSearcher(const BodyData& _body)
	{
		if (_body.isTrigger) return true; // トリガーならtrue
		if (_body.motionType == MotionType::Dynamic) return !_body.isSleeping; // 眠っているならfalseそうじゃないならtrue
		if (_body.motionType == MotionType::Kinematic) return _body.velocity.LengthSquared() > 0.0f || _body.angularVelocity.LengthSquared() > 0.0f; // 少しでも動いているなら
		return false;
	}
}

namespace {
	// 形の番号2つで関数を選ぶ表 [Aの番号][Bの番号]  番号はShapeの並び 箱=0 カプセル=1 球=2
	const std::array<std::array<ContactFunction, 3>, 3> contactFunctionTable{ {
		{ &CallContact<Box, Box>,     &CallContactSwapped<Box, Capsule>,    &CallContactSwapped<Box, Sphere> },
		{ &CallContact<Capsule, Box>, &CallContact<Capsule, Capsule>,       &CallContact<Capsule, Sphere> },
		{ &CallContact<Sphere, Box>,  &CallContactSwapped<Sphere, Capsule>, &CallContact<Sphere, Sphere> },
	} };
}

void PhysicsSystem::Setup()
{
	Shutdown(); // 再初期化対策

	// 最大容量をあらかじめ確保(作成時に再確保させない)
	slots.reserve(MAX_BODY_COUNT);
	triangleMeshSlots.reserve(MAX_TRIANGLE_MESH_COUNT);
	heightFieldSlots.reserve(MAX_HEIGHT_FIELD_COUNT);
	contacts.reserve(MAX_CONTACT_COUNT);
	contactSolveData.reserve(MAX_CONTACT_COUNT);
	contactEvents.reserve(MAX_CONTACT_EVENT_COUNT);
	previousPairs.reserve(MAX_CONTACT_COUNT);
	currentPairs.reserve(MAX_CONTACT_COUNT);
	movingTree.entries.reserve(MAX_BODY_COUNT);
	movingTree.nodes.reserve(MAX_BODY_COUNT * 2);
	staticTree.entries.reserve(MAX_BODY_COUNT);
	staticTree.nodes.reserve(MAX_BODY_COUNT * 2);
	movingBodyIndices.reserve(MAX_BODY_COUNT);
	staticBodyIndices.reserve(MAX_BODY_COUNT);
	searcherBodyIndices.reserve(MAX_BODY_COUNT);
	broadPhaseStack.reserve(MAX_BODY_COUNT);
	broadPhaseCandidates.reserve(MAX_BODY_COUNT);
	slotBounds.reserve(MAX_BODY_COUNT);
	broadPhasePairs.reserve(MAX_CONTACT_COUNT);
	wokenBodyIndices.reserve(MAX_BODY_COUNT);
	islandParents.reserve(MAX_BODY_COUNT);
	islandRestTimes.reserve(MAX_BODY_COUNT);
}

void PhysicsSystem::Shutdown()
{
	slots.clear();
	contacts.clear();
	triangleMeshSlots.clear();
	contactEvents.clear();
	previousPairs.clear();
	currentPairs.clear();
	movingTree.entries.clear();
	movingTree.nodes.clear();
	staticTree.entries.clear();
	staticTree.nodes.clear();
	movingBodyIndices.clear();
	staticBodyIndices.clear();
	searcherBodyIndices.clear();
	broadPhaseStack.clear();
	broadPhaseCandidates.clear();
	slotBounds.clear();
	broadPhasePairs.clear();
	wokenBodyIndices.clear();
	islandParents.clear();
	islandRestTimes.clear();
	while (!triangleMeshFreeList.empty())
	{
		triangleMeshFreeList.pop();
	}
	heightFieldSlots.clear();
	while (!heightFieldFreeList.empty())
	{
		heightFieldFreeList.pop();
	}
	contactSolveData.clear();
	while (!freeList.empty())
	{
		freeList.pop();
	}
	isBodyListDirty = true;
	isStaticTreeDirty = true;
	isMovingTreeDirty = true;
}

BodyHandle PhysicsSystem::CreateBody(const BodyDesc& _desc)
{
	if (!IsValidDesc(_desc))
	{
		DEBUG_LOG_ERROR("不正な設定構造体が渡されました\n");
		return BodyHandle{};
	}

	// 三角形の集まりは登録済みでStaticのときだけ使える
	if (_desc.shapeData.index() == TRIANGLE_MESH_SHAPE_INDEX)
	{
		const TriangleMeshShape& meshShape{ std::get<TriangleMeshShape>(_desc.shapeData) };
		if (!Lookup(meshShape.mesh) || _desc.motionType != MotionType::Static)
		{
			DEBUG_LOG_ERROR("三角形の集まりの設定が無効です\n");
			return BodyHandle{};
		}
	}

	// 高さの格子も登録済みでStaticのときだけ使える
	if (_desc.shapeData.index() == HEIGHT_FIELD_SHAPE_INDEX)
	{
		const HeightFieldShape& fieldShape{ std::get<HeightFieldShape>(_desc.shapeData) };
		if (!Lookup(fieldShape.heightField) || _desc.motionType != MotionType::Static)
		{
			DEBUG_LOG_ERROR("高さの格子の設定が無効です\n");
			return BodyHandle{};
		}
	}

	// 新しく確保できるか再利用できるか
	const bool canRegister{ !freeList.empty() || static_cast<int>(slots.size()) < MAX_BODY_COUNT };
	DEBUG_ASSERT(canRegister && "Bodyの登録上限に達しました\n");
	if (!canRegister) return BodyHandle{};

	int index{ 0 };
	if (!freeList.empty())
	{
		index = freeList.top(); // Destroyされたところから持ってくる
		freeList.pop();
		slots[index].data = MakeBodyData(_desc);
		slots[index].isAlive = true; // 世代はDestroyで上げてあるのでそのまま
	}
	else
	{
		index = static_cast<int>(slots.size()); // 空きがないなら新しく作る
		slots.push_back({ MakeBodyData(_desc), 0, true }); // 新しく確保したので世代は0
	}
	// 番号の一覧を作り直す印を立てる 動かないBodyなら木も作り直す
	isBodyListDirty = true;
	if (_desc.motionType == MotionType::Static) isStaticTreeDirty = true;
	else isMovingTreeDirty = true;
	const int pack{ Pack(index, static_cast<int>(slots[index].generation)) };
	return BodyHandle{ PassKey{}, pack };
}

bool PhysicsSystem::DestroyBody(BodyHandle _handle)
{
	BodyData* data{ Lookup(_handle) };
	if (!data) return false;

	// 番号の一覧を作り直す印を立てる 動かないBodyなら木も作り直す
	isBodyListDirty = true;
	if (data->motionType == MotionType::Static) isStaticTreeDirty = true;
	else isMovingTreeDirty = true;

	const int index{ UnpackIndex(_handle.GetRaw(PassKey{})) };
	// 支えがなくなる可能性があるので起こす(Dynamicは眠っている物だけ それ以外は全部)
	if (slots[index].data.motionType == MotionType::Dynamic) WakeIsland(index);
	else WakeAllBodies();
	slots[index].data = {};
	slots[index].generation++;
	slots[index].isAlive = false;
	freeList.push(index); // この位置を使えるようにする
	return true;
}

TriangleMeshHandle PhysicsSystem::CreateTriangleMesh(std::span<const Vector3> _vertices, std::span<const std::uint32_t> _indices)
{
	if (_indices.empty() || _indices.size() % 3 != 0)
	{
		DEBUG_LOG_ERROR("三角形の番号の数が無効です\n");
		return TriangleMeshHandle{};
	}

	// 新しく確保できるか再利用できるか
	const bool canRegister{ !triangleMeshFreeList.empty() || static_cast<int>(triangleMeshSlots.size()) < MAX_TRIANGLE_MESH_COUNT };
	if (!canRegister)
	{
		DEBUG_LOG_ERROR("三角形の集まりの登録上限に達しました\n");
		return TriangleMeshHandle{};
	}

	TriangleMeshData data{};
	data.triangles.reserve(_indices.size() / 3);
	for (std::size_t i = 0; i + 2 < _indices.size(); i += 3)
	{
		const std::uint32_t indexA{ _indices[i] };
		const std::uint32_t indexB{ _indices[i + 1] };
		const std::uint32_t indexC{ _indices[i + 2] };
		if (indexA >= _vertices.size() || indexB >= _vertices.size() || indexC >= _vertices.size())
		{
			DEBUG_LOG_ERROR("三角形の番号が頂点の数を超えています\n");
			return TriangleMeshHandle{};
		}

		const Triangle triangle{ _vertices[indexA], _vertices[indexB], _vertices[indexC] };
		// 面積が0の三角形や有限でない頂点が一つでもあれば登録しない
		if (!triangle.IsValid())
		{
			DEBUG_LOG_ERROR("面積が0または不正な三角形が含まれています\n");
			return TriangleMeshHandle{};
		}
		data.triangles.push_back(triangle);
	}

	// 全部の頂点を囲む箱を覚えておく
	data.localBounds = BodyBounds{ data.triangles[0].a, data.triangles[0].a };
	for (const Triangle& triangle : data.triangles)
	{
		data.localBounds = ExpandBounds(data.localBounds, triangle.a);
		data.localBounds = ExpandBounds(data.localBounds, triangle.b);
		data.localBounds = ExpandBounds(data.localBounds, triangle.c);
	}

	int index{ 0 };
	if (!triangleMeshFreeList.empty())
	{
		index = triangleMeshFreeList.top(); // Destroyされたところから持ってくる
		triangleMeshFreeList.pop();
		triangleMeshSlots[index].data = data;
		triangleMeshSlots[index].isAlive = true; // 世代はDestroyで上げてあるのでそのまま
	}
	else
	{
		index = static_cast<int>(triangleMeshSlots.size()); // 空きがないなら新しく作る
		triangleMeshSlots.push_back({ data, 0, true }); // 新しく確保したので世代は0
	}
	const int pack{ Pack(index, static_cast<int>(triangleMeshSlots[index].generation)) };
	return TriangleMeshHandle{ PassKey{}, pack };
}

bool PhysicsSystem::DestroyTriangleMesh(TriangleMeshHandle _handle)
{
	TriangleMeshData* data{ Lookup(_handle) };
	if (!data) return false;

	// Bodyが使っている間は断る
	for (const BodySlot& slot : slots)
	{
		if (!slot.isAlive) continue;
		if (slot.data.shape.index() != TRIANGLE_MESH_SHAPE_INDEX) continue;
		if (std::get<TriangleMeshShape>(slot.data.shape).mesh == _handle)
		{
			DEBUG_LOG_ERROR("Bodyが使っている三角形の集まりは削除できません\n");
			return false;
		}
	}

	const int index{ UnpackIndex(_handle.GetRaw(PassKey{})) };
	triangleMeshSlots[index].data = {};
	triangleMeshSlots[index].generation++;
	triangleMeshSlots[index].isAlive = false;
	triangleMeshFreeList.push(index); // この位置を使えるようにする
	return true;
}

HeightFieldHandle PhysicsSystem::CreateHeightField(int _countX, int _countZ, float _cellSize, std::span<const float> _heights)
{
	// 升を1つ作るにはXとZそれぞれ2点以上が要る 升の大きさは正の有限値だけ
	const bool isValidSize{ _countX >= 2 && _countZ >= 2 && std::isfinite(_cellSize) && _cellSize > 0.0f };
	if (!isValidSize || _heights.size() != static_cast<std::size_t>(_countX) * static_cast<std::size_t>(_countZ))
	{
		DEBUG_LOG_ERROR("高さの格子の大きさが無効です\n");
		return HeightFieldHandle{};
	}
	for (const float height : _heights)
	{
		if (std::isfinite(height)) continue;
		DEBUG_LOG_ERROR("高さの格子に有限でない高さが含まれています\n");
		return HeightFieldHandle{};
	}

	// 新しく確保できるか再利用できるか
	const bool canRegister{ !heightFieldFreeList.empty() || static_cast<int>(heightFieldSlots.size()) < MAX_HEIGHT_FIELD_COUNT };
	if (!canRegister)
	{
		DEBUG_LOG_ERROR("高さの格子の登録上限に達しました\n");
		return HeightFieldHandle{};
	}

	HeightFieldData data{};
	data.countX = _countX;
	data.countZ = _countZ;
	data.cellSize = _cellSize;
	data.heights.assign(_heights.begin(), _heights.end());

	// 高さの最小と最大から格子を全体を囲む箱を覚えておく(格子の角が頂点)
	float minHeight{ _heights[0] };
	float maxHeight{ _heights[0] };
	for (const float height : _heights)
	{
		minHeight = (std::min)(minHeight, height);
		maxHeight = (std::max)(maxHeight, height);
	}
	data.localBounds = BodyBounds{ Vector3{ 0.0f, minHeight, 0.0f }, Vector3{ static_cast<float>(_countX - 1) * _cellSize, maxHeight, static_cast<float>(_countZ - 1) * _cellSize } };

	int index{ 0 };
	if (!heightFieldFreeList.empty())
	{
		index = heightFieldFreeList.top(); // Destroyされたところから持ってくる
		heightFieldFreeList.pop();
		heightFieldSlots[index].data = data;
		heightFieldSlots[index].isAlive = true; // 世代はDestroyで上げてあるのでそのまま
	}
	else
	{
		index = static_cast<int>(heightFieldSlots.size()); // 空きがないなら新しく作る
		heightFieldSlots.push_back({ data, 0, true }); // 新しく確保したので世代は0
	}
	const int pack{ Pack(index, static_cast<int>(heightFieldSlots[index].generation)) };
	return HeightFieldHandle{ PassKey{}, pack };
}

bool PhysicsSystem::DestroyHeightField(HeightFieldHandle _handle)
{
	HeightFieldData* data{ Lookup(_handle) };
	if (!data) return false;

	// Bodyが使っている間は断る
	for (const BodySlot& slot : slots)
	{
		if (!slot.isAlive) continue;
		if (slot.data.shape.index() != HEIGHT_FIELD_SHAPE_INDEX) continue;
		if (std::get<HeightFieldShape>(slot.data.shape).heightField == _handle)
		{
			DEBUG_LOG_ERROR("Bodyが使っている高さの格子は削除できません\n");
			return false;
		}
	}

	const int index{ UnpackIndex(_handle.GetRaw(PassKey{})) };
	heightFieldSlots[index].data = {};
	heightFieldSlots[index].generation++;
	heightFieldSlots[index].isAlive = false;
	heightFieldFreeList.push(index); // この位置を使えるようにする
	return true;
}

void PhysicsSystem::Step(float _deltaTime)
{
	// 刻む際の検査はループ外で一度だけ
	if (!(std::isfinite(_deltaTime) && _deltaTime > 0.0f))
	{
		DEBUG_LOG_ERROR("Stepに不正な時間が渡されました\n");
		return;
	}

	// Bodyを作成、削除したあとなら番号の一覧を作り直す
	UpdateBodyLists();

	// 重力を速度へ足す(Dynamicだけ)
	for (const int index : movingBodyIndices)
	{
		BodyData& data{ slots[index].data };
		if (data.isSleeping) continue; // 眠っているBodyは動かさない
		if (data.motionType == MotionType::Dynamic && data.isGravityEnabled) data.velocity += gravity * _deltaTime;
		// 角速度で向きをすすめる(回す軸 = 角速度の向き 回す角度 = 角速度の大きさ * 時間)
		const float angularSpeed{ data.angularVelocity.Length() };
		if (angularSpeed > Math::EPSILON)
		{
			const Quaternion turn{ Quaternion::FromAxisAngle(data.angularVelocity / angularSpeed, angularSpeed * _deltaTime) };
			data.rotation = Quaternion::Normalized(turn * data.rotation);
		}
	}

	UpdateContacts();
	UpdateContactEvents();
	SolveVelocities();

	// 直した後の速度で位置を進める
	for (const int index : movingBodyIndices)
	{
		BodyData& data{ slots[index].data };
		if (data.isSleeping) continue; // 眠っているBodyは動かさない
		data.position += data.velocity * _deltaTime;
	}

	CorrectPositions();
	UpdateSleep(_deltaTime); // 止まり続けているかたまりを眠らせる
	isMovingTreeDirty = true; // 位置が進んだので次のRaycastとOverlapとSweepの前に木を作り直す
}

Vector3 PhysicsSystem::GetPosition(BodyHandle _handle)
{
	const BodyData* data{ Lookup(_handle) };
	return data ? data->position : Vector3::Zero;
}

Quaternion PhysicsSystem::GetRotation(BodyHandle _handle)
{
	const BodyData* data{ Lookup(_handle) };
	return data ? data->rotation : Quaternion::Identity;
}

Vector3 PhysicsSystem::GetVelocity(BodyHandle _handle)
{
	const BodyData* data{ Lookup(_handle) };
	return data ? data->velocity : Vector3::Zero;
}

BodyState PhysicsSystem::GetState(BodyHandle _handle)
{
	const BodyData* data{ Lookup(_handle) }; // 3つ取るときも検証は1回
	if (!data) return BodyState{};
	return BodyState{ data->position, data->rotation, data->velocity };
}

bool PhysicsSystem::IsSleeping(BodyHandle _handle)
{
	const BodyData* data{ Lookup(_handle) };
	return data ? data->isSleeping : false;
}

bool PhysicsSystem::SetPosition(BodyHandle _handle, Vector3 _position)
{
	BodyData* data{ Lookup(_handle) };
	if (!data || !IsFinite(_position)) return false;
	data->position = _position;
	if (data->motionType == MotionType::Static)
	{
		isStaticTreeDirty = true; // 動かないBodyを動かしたら木を作り直す
		WakeAllBodies(); // 上に乗っているbodyの支えが変わるので全部起こす
	}
	else
	{
		isMovingTreeDirty = true; // 動かせるbodyを動かしたら木を作り直す
	}
	if (data->motionType == MotionType::Dynamic) WakeIsland(UnpackIndex(_handle.GetRaw(PassKey{}))); // 眠っていたら一緒に眠ったかたまりごと起こす
	return true;
}

bool PhysicsSystem::SetRotation(BodyHandle _handle, Quaternion _rotation)
{
	BodyData* data{ Lookup(_handle) };
	if (!data || !IsValidRotation(_rotation)) return false;
	data->rotation = _rotation;
	if (data->motionType == MotionType::Static)
	{
		isStaticTreeDirty = true; // 動かないBodyを回したら木を作り直す
		WakeAllBodies(); // 上に乗っているbodyの支えが変わるので全部起こす
	}
	else
	{
		isMovingTreeDirty = true; // 動かせるbodyを動かしたら木を作り直す
	}
	if (data->motionType == MotionType::Dynamic) WakeIsland(UnpackIndex(_handle.GetRaw(PassKey{}))); // 眠っていたら一緒に眠ったかたまりごと起こす
	return true;
}

bool PhysicsSystem::SetVelocity(BodyHandle _handle, Vector3 _velocity)
{
	BodyData* data{ Lookup(_handle) };
	if (!data || !IsFinite(_velocity)) return false;
	if (data->motionType == MotionType::Static) return false; // Staticは速度を持たない
	data->velocity = _velocity;
	if (data->motionType == MotionType::Dynamic) WakeIsland(UnpackIndex(_handle.GetRaw(PassKey{}))); // 眠っていたら一緒に眠ったかたまりごと起こす
	return true;
}

std::span<const BodyToBodyResult> PhysicsSystem::GetContacts() const
{
	return contacts;
}

BodyData* PhysicsSystem::Lookup(BodyHandle _handle)
{
	if (!_handle.IsValid())
	{
		DEBUG_LOG_ERROR("無効なハンドルです\n");
		return nullptr;
	}
	const int packed{ _handle.GetRaw(PassKey{}) };
	const int index{ UnpackIndex(packed) };
	if (index < 0 || index >= static_cast<int>(slots.size()))
	{
		DEBUG_LOG_ERROR("ハンドルに範囲外のサイズが渡されました\n");
		return nullptr;
	}

	BodySlot& slot{ slots[index] };
	if (UnpackGen(packed) != static_cast<int>(slot.generation))
	{
		DEBUG_LOG_WARNING("世代が異なります\n");
		return nullptr; // 世代チェック
	}
	if (!slot.isAlive)
	{
		DEBUG_LOG_WARNING("有効でないBodyです\n");
		return nullptr; // 生存チェック
	}
	return &slot.data;
}

TriangleMeshData* PhysicsSystem::Lookup(TriangleMeshHandle _handle)
{
	if (!_handle.IsValid())
	{
		DEBUG_LOG_ERROR("無効なハンドルです\n");
		return nullptr;
	}
	const int packed{ _handle.GetRaw(PassKey{}) };
	const int index{ UnpackIndex(packed) };
	if (index < 0 || index >= static_cast<int>(triangleMeshSlots.size()))
	{
		DEBUG_LOG_ERROR("ハンドルに範囲外のサイズが渡されました\n");
		return nullptr;
	}

	TriangleMeshSlot& slot{ triangleMeshSlots[index] };
	if (UnpackGen(packed) != static_cast<int>(slot.generation))
	{
		DEBUG_LOG_WARNING("世代が異なります\n");
		return nullptr; // 世代チェック
	}
	if (!slot.isAlive)
	{
		DEBUG_LOG_WARNING("有効でない三角形の集まりです\n");
		return nullptr; // 生存チェック
	}
	return &slot.data;
}

HeightFieldData* PhysicsSystem::Lookup(HeightFieldHandle _handle)
{
	if (!_handle.IsValid())
	{
		DEBUG_LOG_ERROR("無効なハンドルです\n");
		return nullptr;
	}
	const int packed{ _handle.GetRaw(PassKey{}) };
	const int index{ UnpackIndex(packed) };
	if (index < 0 || index >= static_cast<int>(heightFieldSlots.size()))
	{
		DEBUG_LOG_ERROR("ハンドルに範囲外のサイズが渡されました\n");
		return nullptr;
	}

	HeightFieldSlot& slot{ heightFieldSlots[index] };
	if (UnpackGen(packed) != static_cast<int>(slot.generation))
	{
		DEBUG_LOG_WARNING("世代が異なります\n");
		return nullptr; // 世代チェック
	}
	if (!slot.isAlive)
	{
		DEBUG_LOG_WARNING("有効でない高さの格子です\n");
		return nullptr; // 生存チェック
	}
	return &slot.data;
}

bool PhysicsSystem::ComputeBodyContact(const BodyData& _bodyA, const BodyData& _bodyB, ShapeToShapeResult& _result)
{
	const Shape shapeA{ ToWorldShape(_bodyA) };
	const Shape shapeB{ ToWorldShape(_bodyB) };
	return contactFunctionTable[shapeA.index()][shapeB.index()](collisionSystem, shapeA, shapeB, _result);
}

void PhysicsSystem::UpdateContacts()
{
	contacts.clear(); // 容量は残るので確保は起きない
	contactSolveData.clear();

	// 動かないBodyの木は動かないBodyが変わった時だけ作り直す
	if (isStaticTreeDirty)
	{
		BuildBroadPhaseTree(staticBodyIndices, staticTree);
		isStaticTreeDirty = false;
	}
	// 動かせるBodyの木は毎Stepごとに作り直す
	BuildBroadPhaseTree(movingBodyIndices, movingTree);

	// 探す側のbodyからのみ木へ聞き、細かく調べる組を集める
	broadPhasePairs.clear();
	for (const int index : searcherBodyIndices)
	{
		if (IsBroadPhaseSearcher(slots[index].data)) CollectBroadPhasePairs(index);
	}
	// 起きているbodyに触れられたら眠っているBodyを起こす
	WakeTouchedBodies();

	// 番号の小さい順に並べ替えて 2回入った同じ組を1つにする
	std::sort(broadPhasePairs.begin(), broadPhasePairs.end(),
		[](const BroadPhasePair& _left, const BroadPhasePair& _right)
		{
			if (_left.indexA != _right.indexA) return _left.indexA < _right.indexA;
			return _left.indexB < _right.indexB;
		});

	broadPhasePairs.erase(std::unique(broadPhasePairs.begin(), broadPhasePairs.end(),
		[](const BroadPhasePair& _left, const BroadPhasePair& _right)
		{
			return _left.indexA == _right.indexA && _left.indexB == _right.indexB;
		}), broadPhasePairs.end());

	// 集めた組を細かく調べる
	for (const BroadPhasePair& pair : broadPhasePairs)
	{
		const int indexA{ pair.indexA };
		const int indexB{ pair.indexB };
		const BodySlot& slotA{ slots[indexA] };
		const BodySlot& slotB{ slots[indexB] };

		// Dynamicを含む組は押し合うので調べる トリガーを含む組は通知の溜めに調べる(両方staticの組は動かないので除く)
		const bool hasDynamic{ slotA.data.motionType == MotionType::Dynamic || slotB.data.motionType == MotionType::Dynamic };
		const bool hasTrigger{ slotA.data.isTrigger || slotB.data.isTrigger };
		const bool isBothStatic{ slotA.data.motionType == MotionType::Static && slotB.data.motionType == MotionType::Static };
		if (!hasDynamic && (!hasTrigger || isBothStatic)) continue;

		// 上限に達したらこのStepはここまで
		if (static_cast<int>(contacts.size()) >= MAX_CONTACT_COUNT) return;

		// データのレイヤーを見て双方向で判定する
		if (!IsLayerMatched(slotA.data.layer, slotB.data.collisionMask) || !IsLayerMatched(slotB.data.layer, slotA.data.collisionMask)) continue;

		// 高さの格子は表を通さず 形が重なる升の三角形を調べる
		if (slotA.data.shape.index() == HEIGHT_FIELD_SHAPE_INDEX || slotB.data.shape.index() == HEIGHT_FIELD_SHAPE_INDEX)
		{
			AddHeightFieldContacts(indexA, indexB);
			continue;
		}

		// 三角形の集まりは表を通さず三角形を一枚ずつ調べる
		if (slotA.data.shape.index() == TRIANGLE_MESH_SHAPE_INDEX || slotB.data.shape.index() == TRIANGLE_MESH_SHAPE_INDEX)
		{
			AddTriangleMeshContacts(indexA, indexB);
			continue;
		}

		// 表から関数を選んで調べる 接触点が複数あれば点ごとに1行ずつ足す(解決は1行1点で行う)
		ShapeToShapeResult result{};
		if (!ComputeBodyContact(slotA.data, slotB.data, result)) continue;
		PushContact(indexA, indexB, result);
	}
}

void PhysicsSystem::AddTriangleMeshContacts(int _indexA, int _indexB)
{
	const BodyData& bodyA{ slots[_indexA].data };
	const BodyData& bodyB{ slots[_indexB].data };
	const bool isMeshA{ bodyA.shape.index() == TRIANGLE_MESH_SHAPE_INDEX };
	const bool isMeshB{ bodyB.shape.index() == TRIANGLE_MESH_SHAPE_INDEX };
	if (isMeshA && isMeshB) return; // 三角形の集まり同士は調べない

	const BodyData& meshBody{ isMeshA ? bodyA : bodyB };
	const BodyData& otherBody{ isMeshA ? bodyB : bodyA };

	// ハンドルから三角形の集まりを引く(CreateBodyで検証済みなのでStepの中ではログを出さずに調べる)
	const int packed{ std::get<TriangleMeshShape>(meshBody.shape).mesh.GetRaw(PassKey{}) };
	const int meshIndex{ UnpackIndex(packed) };
	if (meshIndex < 0 || meshIndex >= static_cast<int>(triangleMeshSlots.size())) return;
	const TriangleMeshSlot& meshSlot{ triangleMeshSlots[meshIndex] };
	if (!meshSlot.isAlive || UnpackGen(packed) != static_cast<int>(meshSlot.generation)) return;

	// 相手の形を三角形の集まりのBodyのローカルへ移す(三角形を毎Stepワールドへ直すより形1つを移す方が安い)
	const Shape localShape{ std::visit([&otherBody, &meshBody](const auto& _shape) { return ToMeshLocalShape(_shape, otherBody, meshBody); }, otherBody.shape) };

	for (const Triangle& triangle : meshSlot.data.triangles)
	{
		// 上限に達したらこのStepはここまで
		if (static_cast<int>(contacts.size()) >= MAX_CONTACT_COUNT) return;

		ShapeToShapeResult result{};
		CollisionSystem& system{ collisionSystem };
		const bool isHit{ std::visit([&system, &triangle, &result](const auto& _shape) { return ComputeTriangleContact(system, _shape, triangle, result); }, localShape) };
		if (!isHit) continue;

		// 結果をワールドへ戻す(法線は回転だけ 点は回転してから位置を足す)
		result.normal = meshBody.rotation.RotateVector(result.normal);
		for (int i = 0; i < result.pointCount; i++)
		{
			result.points[i].worldPosition = ToWorldPoint(result.points[i].worldPosition, meshBody);
		}
		// 計算した法線は相手の形->三角形なので三角形の集まりがA側なら反転してA->Bにそろえる
		if (isMeshA) result.normal = -result.normal;

		PushContact(_indexA, _indexB, result);
	}
}

void PhysicsSystem::AddHeightFieldContacts(int _indexA, int _indexB)
{
	const BodyData& bodyA{ slots[_indexA].data };
	const BodyData& bodyB{ slots[_indexB].data };
	const bool isFieldA{ bodyA.shape.index() == HEIGHT_FIELD_SHAPE_INDEX };
	const bool isFieldB{ bodyB.shape.index() == HEIGHT_FIELD_SHAPE_INDEX };
	if (isFieldA && isFieldB) return; // 高さの格子同士は調べない

	const BodyData& fieldBody{ isFieldA ? bodyA : bodyB };
	const BodyData& otherBody{ isFieldA ? bodyB : bodyA };
	if (otherBody.shape.index() == TRIANGLE_MESH_SHAPE_INDEX) return; // 動かない形同士は調べない

	// ハンドルから高さの格子を引く(CreateBodyで検証済みなのでStepの中ではログを出さずに調べる)
	const int packed{ std::get<HeightFieldShape>(fieldBody.shape).heightField.GetRaw(PassKey{}) };
	const int fieldIndex{ UnpackIndex(packed) };
	if (fieldIndex < 0 || fieldIndex >= static_cast<int>(heightFieldSlots.size())) return;
	const HeightFieldSlot& fieldSlot{ heightFieldSlots[fieldIndex] };
	if (!fieldSlot.isAlive || UnpackGen(packed) != static_cast<int>(fieldSlot.generation)) return;
	const HeightFieldData& field{ fieldSlot.data };

	// 相手の形を高さの格子のBodyのローカルへ移す(格子の角が原点になる)
	const Shape localShape{ std::visit([&otherBody, &fieldBody](const auto& _shape) { return ToMeshLocalShape(_shape, otherBody, fieldBody); }, otherBody.shape) };

	// 形がXとZに占める範囲から 重なる升の番号の範囲を出す 格子の外なら接触しない
	const ShapeRangeXZ range{ std::visit([](const auto& _shape) { return GetRangeXZ(_shape); }, localShape) };
	const float fieldSizeX{ static_cast<float>(field.countX - 1) * field.cellSize };
	const float fieldSizeZ{ static_cast<float>(field.countZ - 1) * field.cellSize };
	if (range.maxX < 0.0f || range.minX > fieldSizeX || range.maxZ < 0.0f || range.minZ > fieldSizeZ) return;

	// 位置を升の大きさで割って切り捨てると升の番号になる 端は最後の升へ収める
	const int cellMinX{ std::clamp(static_cast<int>(std::floor(range.minX / field.cellSize)), 0, field.countX - 2) };
	const int cellMaxX{ std::clamp(static_cast<int>(std::floor(range.maxX / field.cellSize)), 0, field.countX - 2) };
	const int cellMinZ{ std::clamp(static_cast<int>(std::floor(range.minZ / field.cellSize)), 0, field.countZ - 2) };
	const int cellMaxZ{ std::clamp(static_cast<int>(std::floor(range.maxZ / field.cellSize)), 0, field.countZ - 2) };

	for (int cellZ = cellMinZ; cellZ <= cellMaxZ; cellZ++)
	{
		for (int cellX = cellMinX; cellX <= cellMaxX; cellX++)
		{
			// 升の4つの角(名前の2つの数字は Xの番号とZの番号を 0=手前 1=次 で表す)
			const float x0{ static_cast<float>(cellX) * field.cellSize };
			const float x1{ static_cast<float>(cellX + 1) * field.cellSize };
			const float z0{ static_cast<float>(cellZ) * field.cellSize };
			const float z1{ static_cast<float>(cellZ + 1) * field.cellSize };
			const Vector3 corner00{ x0, field.heights[cellZ * field.countX + cellX], z0 };
			const Vector3 corner10{ x1, field.heights[cellZ * field.countX + cellX + 1], z0 };
			const Vector3 corner01{ x0, field.heights[(cellZ + 1) * field.countX + cellX], z1 };
			const Vector3 corner11{ x1, field.heights[(cellZ + 1) * field.countX + cellX + 1], z1 };

			// 升を corner00 と corner11 を結ぶ対角線で三角形2枚に割る(法線が上を向く順に並べる)
			const std::array<Triangle, 2> triangles{ Triangle{ corner00, corner01, corner11 }, Triangle{ corner00, corner11, corner10 } };
			for (const Triangle& triangle : triangles)
			{
				// 上限に達したらこのStepはここまで
				if (static_cast<int>(contacts.size()) >= MAX_CONTACT_COUNT) return;

				ShapeToShapeResult result{};
				CollisionSystem& system{ collisionSystem };
				const bool isHit{ std::visit([&system, &triangle, &result](const auto& _shape) { return ComputeTriangleContact(system, _shape, triangle, result); }, localShape) };
				if (!isHit) continue;

				// 結果をワールドへ戻す(法線は回転だけ 点は回転してから位置を足す)
				result.normal = fieldBody.rotation.RotateVector(result.normal);
				for (int i = 0; i < result.pointCount; i++)
				{
					result.points[i].worldPosition = ToWorldPoint(result.points[i].worldPosition, fieldBody);
				}
				// 計算した法線は相手の形->三角形なので高さの格子がA側なら反転してA->Bにそろえる
				if (isFieldA) result.normal = -result.normal;

				PushContact(_indexA, _indexB, result);
			}
		}
	}
}

bool PhysicsSystem::Raycast(Vector3 _origin, Vector3 _direction, float _maxDistance, RaycastResult& _result, std::uint32_t _collisionMask, BodyHandle _ignoreBody)
{
	if (_maxDistance <= 0.0f)
	{
		DEBUG_LOG_ERROR("最大距離には0より大きい値を入れてください\n");
		return false;
	}

	if (_direction.LengthSquared() <= Math::EPSILON * Math::EPSILON)
	{
		DEBUG_LOG_ERROR("Directionの長さがほぼ0です\n");
		return false;
	}

	const Vector3 direction{ Vector3::Normalized(_direction) };
	bool isHit{ false }; // 今までのbodyでどれかに当たったか
	float nearestDistance{ _maxDistance };

	// Rayの始まりから届く端までを囲む箱と重なるbodyだけを見る
	CollectQueryCandidates(ExpandBounds(BodyBounds{_origin, _origin}, _origin + direction * _maxDistance));

	// 候補を見る
	for (const int slotIndex : queryCandidates)
	{
		BodySlot& slot{ slots[slotIndex] };
		if (!slot.isAlive) continue;

		// 無視するBodyかをHandleを作ってチェック
		BodyHandle currentHandle{ PassKey{}, Pack(static_cast<int>(slotIndex), static_cast<int>(slot.generation)) }; // 世代とindexでハンドルを作る
		if (currentHandle == _ignoreBody) continue; // 無視するハンドルだった場合は弾く

		if (!IsLayerMatched(slot.data.layer, _collisionMask)) continue; // レイヤーに入っていなければ無視
		RayToShapeResult result{};
		bool isShapeHit{ false }; // このループの形状に当たったか
		// 各形状をget_ifで見て行う

		// 球
		if (const Sphere * sphere{ std::get_if<Sphere>(&slot.data.shape) })
		{
			const Sphere worldSphere{ ToWorldShape(*sphere, slot.data) };
			isShapeHit = collisionSystem.ComputeRayContact(_origin, direction, nearestDistance, worldSphere, result);
		}
		// 箱
		else if (const Box * box{ std::get_if<Box>(&slot.data.shape) })
		{
			const Box worldBox{ ToWorldShape(*box, slot.data) };
			isShapeHit = collisionSystem.ComputeRayContact(_origin, direction, nearestDistance, worldBox, result);
		}
		// カプセル
		else if (const Capsule * capsule{ std::get_if<Capsule>(&slot.data.shape) })
		{
			const Capsule worldCapsule{ ToWorldShape(*capsule, slot.data) };
			isShapeHit = collisionSystem.ComputeRayContact(_origin, direction, nearestDistance, worldCapsule, result);
		}
		// 三角形
		else if (const TriangleMeshShape * meshShape{ std::get_if<TriangleMeshShape>(&slot.data.shape) })
		{
			// ハンドルから三角形の集まりを引く(CreateBodyで検証済みなのでStepの中ではログを出さずに調べる)
			const int packed{ std::get<TriangleMeshShape>(slot.data.shape).mesh.GetRaw(PassKey{}) };
			const int meshIndex{ UnpackIndex(packed) };
			if (meshIndex < 0 || meshIndex >= static_cast<int>(triangleMeshSlots.size())) continue;
			const TriangleMeshSlot& meshSlot{ triangleMeshSlots[meshIndex] };
			if (!meshSlot.isAlive || UnpackGen(packed) != static_cast<int>(meshSlot.generation)) continue;

			// 三角形を全て動かすと重いのでRay側をBodyのローカルへ移す(向きは位置を引かず逆回転だけ)
			const Quaternion inverseRotation{ Vector4{ -slot.data.rotation.x, -slot.data.rotation.y, -slot.data.rotation.z, slot.data.rotation.w } };
			const Vector3 localOrigin{ ToLocalPoint(_origin, slot.data) };
			const Vector3 localDirection{ inverseRotation.RotateVector(direction) };

			float shapeNearestDistance{ nearestDistance }; // この形の中で一番近い距離
			for (const Triangle& triangle : meshSlot.data.triangles)
			{
				// resultは当たった時だけ書き換わるので使い回す
				if (!collisionSystem.ComputeRayContact(localOrigin, localDirection, shapeNearestDistance, triangle, result)) continue;
				shapeNearestDistance = result.distance;
				isShapeHit = true;
			}

			// 結果をワールドへ戻す(法線は回転だけ 点は回転してから位置を足す)
			if (isShapeHit)
			{
				result.normal = slot.data.rotation.RotateVector(result.normal);
				result.worldPosition = ToWorldPoint(result.worldPosition, slot.data);
			}
		}
		// 高さの格子
		else if (const HeightFieldShape * fieldShape{ std::get_if<HeightFieldShape>(&slot.data.shape) })
		{
			// ハンドルから高さの格子を引く
			const int packed{ fieldShape->heightField.GetRaw(PassKey{}) };
			const int fieldIndex{ UnpackIndex(packed) };
			if (fieldIndex < 0 || fieldIndex >= static_cast<int>(heightFieldSlots.size())) continue;
			const HeightFieldSlot& fieldSlot{ heightFieldSlots[fieldIndex] };
			if (!fieldSlot.isAlive || UnpackGen(packed) != static_cast<int>(fieldSlot.generation)) continue;
			const HeightFieldData& field{ fieldSlot.data };

			// Ray側をBodyのローカルへ移す格子の角を原点に移す
			const Quaternion inverseRotation{ Vector4{ -slot.data.rotation.x, -slot.data.rotation.y, -slot.data.rotation.z, slot.data.rotation.w } };
			const Vector3 localOrigin{ ToLocalPoint(_origin, slot.data) };
			const Vector3 localDirection{ inverseRotation.RotateVector(direction) };

			// Rayの始点と届く端がXとZに占める範囲を出す
			const Vector3 localEnd{ localOrigin + localDirection * nearestDistance };
			const float margin{ field.cellSize * 0.001f }; // 升の境目の真上を通るRayが丸めで隣の升へ落ちても拾えるよう少し広げる
			const ShapeRangeXZ range{
				(std::min)(localOrigin.x, localEnd.x) - margin, (std::max)(localOrigin.x, localEnd.x) + margin,
				(std::min)(localOrigin.z, localEnd.z) - margin, (std::max)(localOrigin.z, localEnd.z) + margin };
			const float fieldSizeX{ static_cast<float>(field.countX - 1) * field.cellSize };
			const float fieldSizeZ{ static_cast<float>(field.countZ - 1) * field.cellSize };
			if (range.maxX < 0.0f || range.minX > fieldSizeX || range.maxZ < 0.0f || range.minZ > fieldSizeZ) continue;

			// 位置を升の大きさで割って切り捨てると升の番号になる 端は最後の升へ収める
			const int cellMinX{ std::clamp(static_cast<int>(std::floor(range.minX / field.cellSize)), 0, field.countX - 2) };
			const int cellMaxX{ std::clamp(static_cast<int>(std::floor(range.maxX / field.cellSize)), 0, field.countX - 2) };
			const int cellMinZ{ std::clamp(static_cast<int>(std::floor(range.minZ / field.cellSize)), 0, field.countZ - 2) };
			const int cellMaxZ{ std::clamp(static_cast<int>(std::floor(range.maxZ / field.cellSize)), 0, field.countZ - 2) };

			float shapeNearestDistance{ nearestDistance }; // この形の中で一番近い距離
			for (int cellZ = cellMinZ; cellZ <= cellMaxZ; cellZ++)
			{
				for (int cellX = cellMinX; cellX <= cellMaxX; cellX++)
				{
					// 升の4つの角(名前の2つの数字は Xの番号とZの番号を 0=手前 1=次 で表す)
					const float x0{ static_cast<float>(cellX) * field.cellSize };
					const float x1{ static_cast<float>(cellX + 1) * field.cellSize };
					const float z0{ static_cast<float>(cellZ) * field.cellSize };
					const float z1{ static_cast<float>(cellZ + 1) * field.cellSize };
					const Vector3 corner00{ x0, field.heights[cellZ * field.countX + cellX], z0 };
					const Vector3 corner10{ x1, field.heights[cellZ * field.countX + cellX + 1], z0 };
					const Vector3 corner01{ x0, field.heights[(cellZ + 1) * field.countX + cellX], z1 };
					const Vector3 corner11{ x1, field.heights[(cellZ + 1) * field.countX + cellX + 1], z1 };

					// 升を corner00 と corner11 を結ぶ対角線で三角形2枚に割る(法線が上を向く順に並べる)
					const std::array<Triangle, 2> triangles{ Triangle{ corner00, corner01, corner11 }, Triangle{ corner00, corner11, corner10 } };
					for (const Triangle& triangle : triangles)
					{
						if (!collisionSystem.ComputeRayContact(localOrigin, localDirection, shapeNearestDistance, triangle, result)) continue;
						shapeNearestDistance = result.distance;
						isShapeHit = true;
					}
				}
			}

			// 結果をワールドへ戻す(法線は回転だけ 点は回転してから位置を足す)
			if (isShapeHit)
			{
				result.normal = slot.data.rotation.RotateVector(result.normal);
				result.worldPosition = ToWorldPoint(result.worldPosition, slot.data);
			}
		}

		if (!isShapeHit) continue;
		_result.body = currentHandle;
		_result.distance = result.distance;
		_result.normal = result.normal;
		_result.worldPosition = result.worldPosition;
		_result.userData = slot.data.userData;
		nearestDistance = result.distance;
		isHit = true;
	}
	return isHit;
}

void PhysicsSystem::PushContact(int _indexA, int _indexB, const ShapeToShapeResult& _result)
{
	const BodySlot& slotA{ slots[_indexA] };
	const BodySlot& slotB{ slots[_indexB] };

	// 接触点ごとに一行ずつ足す
	for (int i = 0; i < _result.pointCount; i++)
	{
		// 上限に達したら足さない
		if (static_cast<int>(contacts.size()) >= MAX_CONTACT_COUNT) return;

		BodyToBodyResult contact{};
		contact.shapeToShapeResult.normal = _result.normal;
		contact.shapeToShapeResult.points[0] = _result.points[i];
		contact.shapeToShapeResult.pointCount = 1;
		contact.bodyA = BodyHandle{ PassKey{}, Pack(_indexA, static_cast<int>(slotA.generation)) };
		contact.bodyB = BodyHandle{ PassKey{}, Pack(_indexB, static_cast<int>(slotB.generation)) };
		contacts.push_back(contact);

		ContactSolveData solve{};
		solve.indexA = _indexA;
		solve.indexB = _indexB;
		solve.inverseMassSum = slotA.data.massInverse + slotB.data.massInverse;
		solve.friction = std::sqrt(slotA.data.friction * slotB.data.friction);
		solve.isSolved = !slotA.data.isTrigger && !slotB.data.isTrigger && solve.inverseMassSum > 0.0f;
		MakeTangents(_result.normal, solve.tangent1, solve.tangent2);
		contactSolveData.push_back(solve);
	}
}

void PhysicsSystem::SolveVelocities()
{
	const int contactCount{ static_cast<int>(contacts.size()) };

	// 繰り返しの前に接触ごとの腕と力積1あたりの角速度の変と動きやすさを求める(繰り返しの間は位置と向きが変わらないので1回でよい)
	for (int i = 0; i < contactCount; i++)
	{
		ContactSolveData& solve{ contactSolveData[i] };
		if (!solve.isSolved) continue;

		// 点が無い接触は押し戻せない
		const ShapeToShapeResult& result{ contacts[i].shapeToShapeResult };
		if (result.pointCount <= 0)
		{
			solve.isSolved = false;
			continue;
		}

		const BodyData& bodyA{ slots[solve.indexA].data };
		const BodyData& bodyB{ slots[solve.indexB].data };
		solve.armA = result.points[0].worldPosition - bodyA.position;
		solve.armB = result.points[0].worldPosition - bodyB.position;

		// 力積は向き * 大きさなので向きの分だけ先に慣性の逆数を掛けておく　これにより繰り返しの間は大きさを掛けるだけで済む
		solve.normalTurnA = ApplyInverseInertia(bodyA, Vector3::Cross(solve.armA, result.normal));
		solve.normalTurnB = ApplyInverseInertia(bodyB, Vector3::Cross(solve.armB, result.normal));
		solve.tangentTurnA1 = ApplyInverseInertia(bodyA, Vector3::Cross(solve.armA, solve.tangent1));
		solve.tangentTurnA2 = ApplyInverseInertia(bodyA, Vector3::Cross(solve.armA, solve.tangent2));
		solve.tangentTurnB1 = ApplyInverseInertia(bodyB, Vector3::Cross(solve.armB, solve.tangent1));
		solve.tangentTurnB2 = ApplyInverseInertia(bodyB, Vector3::Cross(solve.armB, solve.tangent2));

		// 動きやすさ = 質量の逆数の合計 + 回って逃げる分
		solve.normalInverseMass = solve.inverseMassSum + Vector3::Dot(Vector3::Cross(solve.normalTurnA, solve.armA) + Vector3::Cross(solve.normalTurnB, solve.armB), result.normal);
		solve.tangentInverseMass1 = solve.inverseMassSum + Vector3::Dot(Vector3::Cross(solve.tangentTurnA1, solve.armA) + Vector3::Cross(solve.tangentTurnB1, solve.armB), solve.tangent1);
		solve.tangentInverseMass2 = solve.inverseMassSum + Vector3::Dot(Vector3::Cross(solve.tangentTurnA2, solve.armA) + Vector3::Cross(solve.tangentTurnB2, solve.armB), solve.tangent2);
	}

	for (int iteration = 0; iteration < SOLVER_ITERATION_COUNT; iteration++)
	{
		for (int i = 0; i < contactCount; i++)
		{
			ContactSolveData& solve{ contactSolveData[i] };
			if (!solve.isSolved) continue;

			BodyData& bodyA{ slots[solve.indexA].data };
			BodyData& bodyB{ slots[solve.indexB].data };
			const Vector3 normal{ contacts[i].shapeToShapeResult.normal };

			// 接触点同士の法線の向きの相対速度 負ならAとBが近づいてくる
			const float normalSpeed{ Vector3::Dot(GetPointVelocity(bodyB, solve.armB) - GetPointVelocity(bodyA, solve.armA), normal) };
			// 近づく速さをちょうど0にする力積
			float normalImpulse{ -normalSpeed / solve.normalInverseMass };
			// 合計が負(引っ張り合う向き)にならないように切る
			const float previousNormalImpulse{ solve.normalImpulse };
			solve.normalImpulse = (std::max)(previousNormalImpulse + normalImpulse, 0.0f);
			normalImpulse = solve.normalImpulse - previousNormalImpulse;
			ApplyImpulse(bodyA, bodyB, normal, solve.normalTurnA, solve.normalTurnB, normalImpulse);

			// 摩擦 : 滑る速さを打ち消す ただし「摩擦の強さ × 押し付ける力積」まで
			const float maxFriction{ solve.friction * solve.normalImpulse };

			const float tangentSpeed1{ Vector3::Dot(GetPointVelocity(bodyB, solve.armB) - GetPointVelocity(bodyA, solve.armA), solve.tangent1) };
			const float previousTangent1{ solve.tangentImpulse1 };
			solve.tangentImpulse1 = std::clamp(previousTangent1 - tangentSpeed1 / solve.tangentInverseMass1, -maxFriction, maxFriction);
			ApplyImpulse(bodyA, bodyB, solve.tangent1, solve.tangentTurnA1, solve.tangentTurnB1, solve.tangentImpulse1 - previousTangent1);

			const float tangentSpeed2{ Vector3::Dot(GetPointVelocity(bodyB, solve.armB) - GetPointVelocity(bodyA, solve.armA), solve.tangent2) };
			const float previousTangent2{ solve.tangentImpulse2 };
			solve.tangentImpulse2 = std::clamp(previousTangent2 - tangentSpeed2 / solve.tangentInverseMass2, -maxFriction, maxFriction);
			ApplyImpulse(bodyA, bodyB, solve.tangent2, solve.tangentTurnA2, solve.tangentTurnB2, solve.tangentImpulse2 - previousTangent2);
		}
	}
}

bool PhysicsSystem::Overlap(const Shape& _shape, OverlapResult& _result, std::uint32_t _collisionMask, BodyHandle _ignoreBody)
{
	_result.bodyCount = 0; // 前の呼び出しの中身を残さない

	// 調べる側の形は箱とカプセルと球
	const bool isTableShape{ _shape.index() != TRIANGLE_MESH_SHAPE_INDEX && _shape.index() != HEIGHT_FIELD_SHAPE_INDEX };
	// 入力された形状のIsValidを呼び出すvisit
	const bool isValidShape{ std::visit([](const auto& _queryShape) { return _queryShape.IsValid(); }, _shape) };
	if (!isTableShape || !isValidShape)
	{
		DEBUG_LOG_ERROR("Overlapに渡す形状が不正です\n");
		return false;
	}

	const BodyData identityBody{}; // 調べる形はワールドで渡されるので位置0回転なしにする
	CollisionSystem& system{ collisionSystem };

	// 調べる形を囲む箱と重なるbodyだけを見る
	CollectQueryCandidates(std::visit([](const auto& _queryShape) { return GetBounds(_queryShape); }, _shape));

	// 候補のみを見る
	for (const int slotIndex : queryCandidates)
	{
		if (_result.bodyCount >= MAX_OVERLAP_RESULT_COUNT) break;
		const BodySlot& slot{ slots[slotIndex] };
		if (!slot.isAlive) continue;

		const BodyHandle currentHandle{ PassKey{}, Pack(static_cast<int>(slotIndex), static_cast<int>(slot.generation)) }; // 世代とindexでハンドルを作る
		if (currentHandle == _ignoreBody) continue; // 無視するハンドルだった場合は弾く
		if (!IsLayerMatched(slot.data.layer, _collisionMask)) continue; // レイヤーに入っていなければ無視

		bool isOverlapped{ false }; // このBodyと重なっているか
		ShapeToShapeResult contactResult{}; // 関数が書き込む先

		// 高さの格子 形が重なるマスの三角形を調べる
		if (slot.data.shape.index() == HEIGHT_FIELD_SHAPE_INDEX)
		{
			// ハンドルから高さの格子を引く
			const int packed{ std::get<HeightFieldShape>(slot.data.shape).heightField.GetRaw(PassKey{}) };
			const int fieldIndex{ UnpackIndex(packed) };
			if (fieldIndex < 0 || fieldIndex >= static_cast<int>(heightFieldSlots.size())) continue;
			const HeightFieldSlot& fieldSlot{ heightFieldSlots[fieldIndex] };
			if (!fieldSlot.isAlive || UnpackGen(packed) != static_cast<int>(fieldSlot.generation)) continue;
			const HeightFieldData& field{ fieldSlot.data };

			// 調べる形を高さの格子のBodyのローカルへ移す
			const BodyData& fieldBody{ slot.data };
			const Shape localShape{ std::visit([&identityBody, &fieldBody](const auto& _queryShape) { return ToMeshLocalShape(_queryShape, identityBody, fieldBody); }, _shape) };

			// 形がXとZに占める範囲から重なるマスの番号の範囲をだす 格子の外なら重ならない
			const ShapeRangeXZ range{ std::visit([](const auto& _localShape) { return GetRangeXZ(_localShape); }, localShape) };
			const float fieldSizeX{ static_cast<float>(field.countX - 1) * field.cellSize };
			const float fieldSizeZ{ static_cast<float>(field.countZ - 1) * field.cellSize };
			if (range.maxX < 0.0f || range.minX > fieldSizeX || range.maxZ < 0.0f || range.minZ > fieldSizeZ) continue;

			// 位置をマスの大きさで割って切り捨てるとマスの番号になる端は最後のマスへ納める
			const int cellMinX{ std::clamp(static_cast<int>(std::floor(range.minX / field.cellSize)), 0, field.countX - 2) };
			const int cellMaxX{ std::clamp(static_cast<int>(std::floor(range.maxX / field.cellSize)), 0, field.countX - 2) };
			const int cellMinZ{ std::clamp(static_cast<int>(std::floor(range.minZ / field.cellSize)), 0, field.countZ - 2) };
			const int cellMaxZ{ std::clamp(static_cast<int>(std::floor(range.maxZ / field.cellSize)), 0, field.countZ - 2) };

			// 一枚でも重なっていればのこりは調べないので重なっていたら全てのループを抜ける
			for (int cellZ = cellMinZ; cellZ <= cellMaxZ && !isOverlapped; cellZ++)
			{
				for (int cellX = cellMinX; cellX <= cellMaxX && !isOverlapped; cellX++)
				{
					// マスの四つの角
					const float x0{ static_cast<float>(cellX) * field.cellSize };
					const float x1{ static_cast<float>(cellX + 1) * field.cellSize };
					const float z0{ static_cast<float>(cellZ) * field.cellSize };
					const float z1{ static_cast<float>(cellZ + 1) * field.cellSize };
					const Vector3 corner00{ x0, field.heights[cellZ * field.countX + cellX], z0 };
					const Vector3 corner10{ x1, field.heights[cellZ * field.countX + cellX + 1], z0 };
					const Vector3 corner01{ x0, field.heights[(cellZ + 1) * field.countX + cellX], z1 };
					const Vector3 corner11{ x1, field.heights[(cellZ + 1) * field.countX + cellX + 1], z1 };

					// マスをcorner00とcorner11を結ぶ対角線を引いて三角形2枚にする
					const std::array<Triangle, 2> triangles{ Triangle{ corner00, corner01, corner11 }, Triangle{ corner00, corner11, corner10 } };
					for (const Triangle& triangle : triangles)
					{
						isOverlapped = std::visit([&system, &triangle, &contactResult](const auto& _localShape) { return ComputeTriangleContact(system, _localShape, triangle, contactResult); }, localShape);
						if (isOverlapped) break;
					}
				}
			}
		}
		// 三角形の集まり
		else if (slot.data.shape.index() == TRIANGLE_MESH_SHAPE_INDEX)
		{
			// ハンドルから三角形の集まりを引く
			const int packed{ std::get<TriangleMeshShape>(slot.data.shape).mesh.GetRaw(PassKey{}) };
			const int meshIndex{ UnpackIndex(packed) };
			if (meshIndex < 0 || meshIndex >= static_cast<int>(triangleMeshSlots.size())) continue;
			const TriangleMeshSlot& meshSlot{ triangleMeshSlots[meshIndex] };
			if (!meshSlot.isAlive || UnpackGen(packed) != static_cast<int>(meshSlot.generation)) continue;

			// 調べる形を三角形の集まりのBodyのローカルへ移す
			const BodyData& meshBody{ slot.data };
			const Shape localShape{ std::visit([&identityBody, &meshBody](const auto& _queryShape) { return ToMeshLocalShape(_queryShape, identityBody, meshBody); }, _shape) };

			for (const Triangle& triangle : meshSlot.data.triangles)
			{
				isOverlapped = std::visit([&system, &triangle, &contactResult](const auto& _localShape) { return ComputeTriangleContact(system, _localShape, triangle, contactResult); }, localShape);
				if (isOverlapped) break; // 1枚でも重なっていれば残りは調べない
			}
		}
		// 箱とカプセルと球はワールドへ直してから表から関数を選ぶ
		else
		{
			const Shape bodyShape{ ToWorldShape(slot.data) };
			isOverlapped = contactFunctionTable[_shape.index()][bodyShape.index()](collisionSystem, _shape, bodyShape, contactResult);
		}
		if (!isOverlapped) continue;
		_result.bodies[_result.bodyCount] = currentHandle;
		_result.bodyCount++;
	}
	return _result.bodyCount > 0;
}

bool PhysicsSystem::Sweep(const Shape& _shape, Vector3 _direction, float _maxDistance, RaycastResult& _result, std::uint32_t _collisionMask, BodyHandle _ignoreBody)
{
	if (_maxDistance <= 0.0f)
	{
		DEBUG_LOG_ERROR("最大距離には0より大きい値を入れてください\n");
		return false;
	}

	if (_direction.LengthSquared() <= Math::EPSILON * Math::EPSILON)
	{
		DEBUG_LOG_ERROR("Directionの長さがほぼ0です\n");
		return false;
	}

	// 動かす形はカプセルと球だけ
	Capsule moving{};
	if (const Sphere * sphere{ std::get_if<Sphere>(&_shape) }) moving = Capsule{ sphere->center, sphere->center, sphere->radius }; // 球だったら長さ0のcapsule
	else if (const Capsule * capsule{ std::get_if<Capsule>(&_shape) }) moving = *capsule;
	else
	{
		DEBUG_LOG_ERROR("Sweepで動かせる形は球とカプセルです\n");
		return false;
	}

	if (!moving.IsValid())
	{
		DEBUG_LOG_ERROR("Sweepに渡す形状が不正です\n");
		return false;
	}

	const Vector3 direction{ Vector3::Normalized(_direction) };
	bool isHit{ false }; // 今までのbodyでどれかに当たったか
	float nearestDistance{ _maxDistance };

	// 動く前の形を囲む箱を届く端まで動いた先も入るように広げてその箱と重なるbodyだけを見る
	const BodyBounds startBounds{ GetBounds(moving) };
	const Vector3 sweepMove{ direction * _maxDistance };
	CollectQueryCandidates(ExpandBounds(ExpandBounds(startBounds, startBounds.min + sweepMove), startBounds.max + sweepMove));

	for (const int slotIndex : queryCandidates)
	{
		BodySlot& slot{ slots[slotIndex] };
		if (!slot.isAlive) continue;

		BodyHandle currentHandle{ PassKey{}, Pack(static_cast<int>(slotIndex), static_cast<int>(slot.generation)) }; // 世代とindexでハンドルを作る
		if (currentHandle == _ignoreBody) continue; // 無視するハンドルだった場合は弾く

		if (!IsLayerMatched(slot.data.layer, _collisionMask)) continue; // レイヤーに入っていなければ無視
		RayToShapeResult result{};
		bool isShapeHit{ false }; // このループの形状に当たったか

		// 球
		if (const Sphere * sphere{ std::get_if<Sphere>(&slot.data.shape) })
		{
			const Sphere worldSphere{ ToWorldShape(*sphere, slot.data) };
			isShapeHit = collisionSystem.ComputeSweepContact(moving, direction, nearestDistance, worldSphere, result);
		}
		// 箱
		else if (const Box * box{ std::get_if<Box>(&slot.data.shape) })
		{
			const Box worldBox{ ToWorldShape(*box, slot.data) };
			isShapeHit = collisionSystem.ComputeSweepContact(moving, direction, nearestDistance, worldBox, result);
		}
		// カプセル
		else if (const Capsule * capsule{ std::get_if<Capsule>(&slot.data.shape) })
		{
			const Capsule worldCapsule{ ToWorldShape(*capsule, slot.data) };
			isShapeHit = collisionSystem.ComputeSweepContact(moving, direction, nearestDistance, worldCapsule, result);
		}
		// 三角形
		else if (const TriangleMeshShape * meshShape{ std::get_if<TriangleMeshShape>(&slot.data.shape) })
		{
			// ハンドルから三角形の集まりを引く
			const int packed{ meshShape->mesh.GetRaw(PassKey{}) };
			const int meshIndex{ UnpackIndex(packed) };
			if (meshIndex < 0 || meshIndex >= static_cast<int>(triangleMeshSlots.size())) continue;
			const TriangleMeshSlot& meshSlot{ triangleMeshSlots[meshIndex] };
			if (!meshSlot.isAlive || UnpackGen(packed) != static_cast<int>(meshSlot.generation)) continue;

			// 三角形を全て動かすと重いので動く形の側をBodyのローカルへ移す(向きは位置を引かず逆回転だけ)
			const Quaternion inverseRotation{ Vector4{ -slot.data.rotation.x, -slot.data.rotation.y, -slot.data.rotation.z, slot.data.rotation.w } };
			const Capsule localMoving{ ToLocalPoint(moving.startPos, slot.data), ToLocalPoint(moving.endPos, slot.data), moving.radius };
			const Vector3 localDirection{ inverseRotation.RotateVector(direction) };

			float shapeNearestDistance{ nearestDistance }; // この形の中で一番近い距離
			for (const Triangle& triangle : meshSlot.data.triangles)
			{
				// resultは当たった時だけ書き換わるので使い回す
				if (!collisionSystem.ComputeSweepContact(localMoving, localDirection, shapeNearestDistance, triangle, result)) continue;
				shapeNearestDistance = result.distance;
				isShapeHit = true;
			}

			// 結果をワールドへ戻す(法線は回転だけ 点は回転してから位置を足す)
			if (isShapeHit)
			{
				result.normal = slot.data.rotation.RotateVector(result.normal);
				result.worldPosition = ToWorldPoint(result.worldPosition, slot.data);
			}
		}
		// 高さの格子
		else if (const HeightFieldShape * fieldShape{ std::get_if<HeightFieldShape>(&slot.data.shape) })
		{
			// ハンドルから高さの格子を引く
			const int packed{ fieldShape->heightField.GetRaw(PassKey{}) };
			const int fieldIndex{ UnpackIndex(packed) };
			if (fieldIndex < 0 || fieldIndex >= static_cast<int>(heightFieldSlots.size())) continue;
			const HeightFieldSlot& fieldSlot{ heightFieldSlots[fieldIndex] };
			if (!fieldSlot.isAlive || UnpackGen(packed) != static_cast<int>(fieldSlot.generation)) continue;
			const HeightFieldData& field{ fieldSlot.data };

			// 動く形の側をBodyのローカルへ移す(格子の角が原点になる)
			const Quaternion inverseRotation{ Vector4{ -slot.data.rotation.x, -slot.data.rotation.y, -slot.data.rotation.z, slot.data.rotation.w } };
			const Capsule localMoving{ ToLocalPoint(moving.startPos, slot.data), ToLocalPoint(moving.endPos, slot.data), moving.radius };
			const Vector3 localDirection{ inverseRotation.RotateVector(direction) };

			// 動く前の形の範囲と 届く端まで動いた後の範囲を合わせる
			const ShapeRangeXZ startRange{ GetRangeXZ(localMoving) };
			const Vector3 localMove{ localDirection * nearestDistance };
			const ShapeRangeXZ range{
				(std::min)(startRange.minX, startRange.minX + localMove.x), (std::max)(startRange.maxX, startRange.maxX + localMove.x),
				(std::min)(startRange.minZ, startRange.minZ + localMove.z), (std::max)(startRange.maxZ, startRange.maxZ + localMove.z) };
			const float fieldSizeX{ static_cast<float>(field.countX - 1) * field.cellSize };
			const float fieldSizeZ{ static_cast<float>(field.countZ - 1) * field.cellSize };
			if (range.maxX < 0.0f || range.minX > fieldSizeX || range.maxZ < 0.0f || range.minZ > fieldSizeZ) continue;

			// 位置を升の大きさで割って切り捨てると升の番号になる 端は最後の升へ収める
			const int cellMinX{ std::clamp(static_cast<int>(std::floor(range.minX / field.cellSize)), 0, field.countX - 2) };
			const int cellMaxX{ std::clamp(static_cast<int>(std::floor(range.maxX / field.cellSize)), 0, field.countX - 2) };
			const int cellMinZ{ std::clamp(static_cast<int>(std::floor(range.minZ / field.cellSize)), 0, field.countZ - 2) };
			const int cellMaxZ{ std::clamp(static_cast<int>(std::floor(range.maxZ / field.cellSize)), 0, field.countZ - 2) };

			float shapeNearestDistance{ nearestDistance }; // この形の中で一番近い距離
			for (int cellZ = cellMinZ; cellZ <= cellMaxZ; cellZ++)
			{
				for (int cellX = cellMinX; cellX <= cellMaxX; cellX++)
				{
					// 升の4つの角(名前の2つの数字は Xの番号とZの番号を 0=手前 1=次 で表す)
					const float x0{ static_cast<float>(cellX) * field.cellSize };
					const float x1{ static_cast<float>(cellX + 1) * field.cellSize };
					const float z0{ static_cast<float>(cellZ) * field.cellSize };
					const float z1{ static_cast<float>(cellZ + 1) * field.cellSize };
					const Vector3 corner00{ x0, field.heights[cellZ * field.countX + cellX], z0 };
					const Vector3 corner10{ x1, field.heights[cellZ * field.countX + cellX + 1], z0 };
					const Vector3 corner01{ x0, field.heights[(cellZ + 1) * field.countX + cellX], z1 };
					const Vector3 corner11{ x1, field.heights[(cellZ + 1) * field.countX + cellX + 1], z1 };

					// 升を corner00 と corner11 を結ぶ対角線で三角形2枚に割る(法線が上を向く順に並べる)
					const std::array<Triangle, 2> triangles{ Triangle{ corner00, corner01, corner11 }, Triangle{ corner00, corner11, corner10 } };
					for (const Triangle& triangle : triangles)
					{
						if (!collisionSystem.ComputeSweepContact(localMoving, localDirection, shapeNearestDistance, triangle, result)) continue;
						shapeNearestDistance = result.distance;
						isShapeHit = true;
					}
				}
			}

			// 結果をワールドへ戻す(法線は回転だけ 点は回転してから位置を足す)
			if (isShapeHit)
			{
				result.normal = slot.data.rotation.RotateVector(result.normal);
				result.worldPosition = ToWorldPoint(result.worldPosition, slot.data);
			}
		}
		if (!isShapeHit) continue;
		_result.body = currentHandle;
		_result.distance = result.distance;
		_result.normal = result.normal;
		_result.worldPosition = result.worldPosition;
		_result.userData = slot.data.userData;
		nearestDistance = result.distance;
		isHit = true;
	}
	return isHit;
}

bool PhysicsSystem::MoveCharacter(const Capsule& _capsule, Vector3 _move, const CharacterMoveSetting& _setting, CharacterMoveResult& _result)
{
	_result = CharacterMoveResult{};
	if (!_capsule.IsValid())
	{
		DEBUG_LOG_ERROR("MoveCharacterに渡す形状が不正です\n");
		return false;
	}
	// if (_setting.skinWidth < 0.0f || _setting.groundProbeDistance <= 0.0f || _setting.upDirection.LengthSquared() <= Math::EPSILON * Math::EPSILON)
	if (_setting.skinWidth < 0.0f || _setting.stepHeight < 0.0f ||  _setting.groundProbeDistance <= 0.0f || _setting.upDirection.LengthSquared() <= Math::EPSILON * Math::EPSILON)
	{
		DEBUG_LOG_ERROR("MoveCharacterに渡す設定が不正です\n");
		return false;
	}

	const Vector3 up{ Vector3::Normalized(_setting.upDirection) };
	const float groundNormalUp{ std::cos(_setting.slopeLimit) }; // 地面とみなす法線が上へ向く量の下限
	const float walkableNormalUp{ _setting.isSlopeLimitEnabled ? groundNormalUp : Math::EPSILON }; 	// 歩ける地面とみなす下限(坂の制限を使わない時は 少しでも上を向いた面を地面とみなす)
	
	bool isWallHit{ false }; // 歩けない面に当たったか
	Vector3 supportNormal{ Vector3::Zero }; // 動く間に支えた面の法線
	Vector3 moved{ SlideCharacter(_capsule, _move, _setting, _result.isCeilingHit, isWallHit, supportNormal) }; // 動いた量

	// 歩けない地面に当たった時に段を登る形を試す 登れない時は結果をそのまま使う
	if (isWallHit) StepCharacter(_capsule, _move, _setting, moved, supportNormal, _result.isCeilingHit);

	// 下へ行こうとしている時はこのフレームの横の移動で足元が下がる分まで調べる距離を伸ばす
	float probeDistance{ _setting.groundProbeDistance };
	if (Vector3::Dot(_move, up) < 0.0f && groundNormalUp > Math::EPSILON)
	{
		const Vector3 lateral{ moved - up * Vector3::Dot(moved, up) }; // 動いた量から上下を引いた横の移動
		const float neededDistance{ lateral.Length() * std::tan(_setting.slopeLimit) + _setting.skinWidth / groundNormalUp }; // 登れる一番急な坂で足元が下がる量
		probeDistance = (std::max)(probeDistance, (std::min)(neededDistance, _setting.maxGroundProbeDistance));
	}

	// 坂の制限を使わない時は どの角度の坂でも下れるよう 上限まで調べる
	if (Vector3::Dot(_move, up) < 0.0f && !_setting.isSlopeLimitEnabled) probeDistance = (std::max)(probeDistance, _setting.maxGroundProbeDistance);

	// 動いたあとの位置から下へ短く調べる
	const Capsule movedCapsule{ _capsule.startPos + moved, _capsule.endPos + moved, _capsule.radius };
	RaycastResult ground{};
	if (Sweep(movedCapsule, -up, probeDistance, ground, _setting.collisionMask, _setting.ignoreBody) && Vector3::Dot(ground.normal, up) >= walkableNormalUp)
	{
		_result.isGrounded = true;
		_result.groundNormal = ground.normal;
		// 下へ動こうとしている時は地面との間を隙間の分まで詰める
		if (Vector3::Dot(_move, up) < 0.0f && ground.distance > _setting.skinWidth) moved -= up * (ground.distance - _setting.skinWidth);
	}
	else if(_setting.stepHeight > 0.0f && Vector3::Dot(_move, up) <= 0.0f && supportNormal.LengthSquared() > 0.0f)
	{
		// 段の角に乗りかけている間は足元の法線が斜めなので 支えた面の法線で接地にする
		_result.isGrounded = true;
		_result.groundNormal = supportNormal;
	}
	_result.movement = moved;
	return true;
}

std::span<const ContactEvent> PhysicsSystem::GetContactEvents() const
{
	return contactEvents;
}

void PhysicsSystem::ClearContactEvents()
{
	contactEvents.clear();
}

void PhysicsSystem::SetContactStayEventEnabled(bool _isEnabled)
{
	isContactStayEventEnabled = _isEnabled;
}

void PhysicsSystem::SetGravity(Vector3 _gravity)
{
	if (!std::isfinite(_gravity.x) || !std::isfinite(_gravity.y) || !std::isfinite(_gravity.z))
	{
		DEBUG_LOG_ERROR("SetGravityに不正な値が渡されました\n");
		return;
	}

	gravity = _gravity;
	WakeAllBodies();
}

Vector3 PhysicsSystem::GetGravity() const
{
	return gravity;
}

void PhysicsSystem::CorrectPositions()
{
	const int contactCount{ static_cast<int>(contacts.size()) };
	int  groupStart{ 0 };

	while (groupStart < contactCount)
	{
		// 同じ組の行は取り合っている その中で一番深い行を探す
		const int indexA{ contactSolveData[groupStart].indexA };
		const int indexB{ contactSolveData[groupStart].indexB };
		int groupEnd{ groupStart };
		int deepest{ groupStart };
		while (groupEnd < contactCount && contactSolveData[groupEnd].indexA == indexA && contactSolveData[groupEnd].indexB == indexB)
		{
			// より深ければ入れる
			if (contacts[groupEnd].shapeToShapeResult.points[0].depth > contacts[deepest].shapeToShapeResult.points[0].depth) deepest = groupEnd;
			groupEnd++;
		}
		groupStart = groupEnd;

		const ContactSolveData& solve{ contactSolveData[deepest] };
		if (!solve.isSolved) continue;
		const ShapeToShapeResult& result{ contacts[deepest].shapeToShapeResult };
		BodyData& bodyA{ slots[indexA].data };
		BodyData& bodyB{ slots[indexB].data };

		// 許す深さを超えた分だけ、質量の逆数の割合で2つに分けて戻す
		const float depth{ result.points[0].depth };
		const float correction{ (std::max)(depth - PENETRATION_SLOP, 0.0f) * PENETRATION_CORRECTION_RATE / solve.inverseMassSum };
		bodyA.position -= result.normal * (correction * bodyA.massInverse);
		bodyB.position += result.normal * (correction * bodyB.massInverse);
	}
}

void PhysicsSystem::UpdateContactEvents()
{
	// 今のStepの組を前のStepの組として残す
	previousPairs = currentPairs;
	currentPairs.clear();

	// contactSolverDataは組の小さい番号順に並び 同じ組は隣合うので直前と同じ組は足さない
	for (const ContactSolveData& solve : contactSolveData)
	{
		if (!currentPairs.empty() && currentPairs.back().indexA == solve.indexA && currentPairs.back().indexB == solve.indexB) continue;

		const BodySlot& slotA{ slots[solve.indexA] };
		const BodySlot& slotB{ slots[solve.indexB] };
		ContactPair pair{};
		pair.indexA = solve.indexA;
		pair.indexB = solve.indexB;
		pair.generationA = slotA.generation;
		pair.generationB = slotB.generation;
		pair.userDataA = slotA.data.userData;
		pair.userDataB = slotB.data.userData;
		currentPairs.push_back(pair);
	}

	// 眠っているbodyは木へ聞かないので行ができない 前のStepで触れていて今はどちらも探す側でない組は触れ続けているとして残す
	const std::size_t foundCount{ currentPairs.size() };
	for (const ContactPair& pair : previousPairs)
	{
		const BodySlot& slotA{ slots[pair.indexA] };
		const BodySlot& slotB{ slots[pair.indexB] };
		if (!slotA.isAlive || !slotB.isAlive || slotA.generation != pair.generationA || slotB.generation != pair.generationB) continue;
		if (!slotA.data.isSleeping && !slotB.data.isSleeping) continue;

		if (IsBroadPhaseSearcher(slotA.data) || IsBroadPhaseSearcher(slotB.data)) continue;
		currentPairs.push_back(pair);
	}

	// 残した組を足したら並びが崩れるので並べ直す
	if (currentPairs.size() > foundCount) std::sort(currentPairs.begin(), currentPairs.end(), IsPairBefore);

	// 2つの一覧を先頭から順に比べる
	std::size_t previousIndex{ 0 };
	std::size_t currentIndex{ 0 };
	while (previousIndex < previousPairs.size() || currentIndex < currentPairs.size())
	{
		// 相手の一覧が終わっているか自分の組の方が先ならその組は自分の一覧にしかない
		const bool isPreviousOnly{ currentIndex >= currentPairs.size() || (previousIndex < previousPairs.size() && IsPairBefore(previousPairs[previousIndex], currentPairs[currentIndex])) };
		const bool isCurrentOnly{ previousIndex >= previousPairs.size() || (currentIndex < currentPairs.size() && IsPairBefore(currentPairs[currentIndex], previousPairs[previousIndex])) };

		// 前のStepにしかない組は離れた
		if (isPreviousOnly)
		{
			PushContactEvent(ContactEventKind::End, previousPairs[previousIndex]);
			previousIndex++;
			continue;
		}

		// 今のStepにしかない組は触れ始めた
		if (isCurrentOnly)
		{
			PushContactEvent(ContactEventKind::Begin, currentPairs[currentIndex]);
			currentIndex++;
			continue;
		}

		// 両方にある組 世代が同じなら触れ続けている
		const ContactPair& previous{ previousPairs[previousIndex] };
		const ContactPair& current{ currentPairs[currentIndex] };
		if (previous.generationA == current.generationA && previous.generationB == current.generationB)
		{
			if (isContactStayEventEnabled) PushContactEvent(ContactEventKind::Stay, current);
		}
		else
		{
			// 番号が同じでも世代が違えば別のBodyなので 離れたと触れ始めたの両方を出す
			PushContactEvent(ContactEventKind::End, previous);
			PushContactEvent(ContactEventKind::Begin, current);
		}
		previousIndex++;
		currentIndex++;
	}

	if (static_cast<int>(contactEvents.size()) >= MAX_CONTACT_EVENT_COUNT) DEBUG_LOG_ERROR("接触の通知が上限に達しました ClearContactEventsを呼んでください\n");
}

void PhysicsSystem::PushContactEvent(ContactEventKind _type, const ContactPair& _pair)
{
	// 上限に達したら足さない
	if (static_cast<int>(contactEvents.size()) >= MAX_CONTACT_EVENT_COUNT) return;
	ContactEvent contactEvent{};
	contactEvent.type = _type;
	contactEvent.bodyA = BodyHandle{ PassKey{}, Pack(_pair.indexA, static_cast<int>(_pair.generationA)) };
	contactEvent.bodyB = BodyHandle{ PassKey{}, Pack(_pair.indexB, static_cast<int>(_pair.generationB)) };
	contactEvent.userDataA = _pair.userDataA;
	contactEvent.userDataB = _pair.userDataB;
	contactEvents.push_back(contactEvent);
}

void PhysicsSystem::UpdateBodyLists()
{
	if (!isBodyListDirty) return;
	isBodyListDirty = false;

	movingBodyIndices.clear();
	staticBodyIndices.clear();
	searcherBodyIndices.clear();
	const int slotCount{ static_cast<int>(slots.size()) };

	for (int i = 0; i < slotCount; i++)
	{
		const BodySlot& slot{ slots[i] };
		if (!slot.isAlive) continue;

		if (slot.data.motionType == MotionType::Static) staticBodyIndices.push_back(i);
		else movingBodyIndices.push_back(i);
		// 探す側になり得るBodyを入れる(今探す側かはStepごとに IsBroadPhaseSearcher で見る)
		if (slot.data.motionType != MotionType::Static || slot.data.isTrigger) searcherBodyIndices.push_back(i);
	}
}

void PhysicsSystem::BuildBroadPhaseTree(const std::vector<int>& _bodyIndices, BroadPhaseTree& _tree)
{
	_tree.entries.clear();
	_tree.nodes.clear();
	slotBounds.resize(slots.size());

	// 渡された番号のBodyごとに囲む箱を作る
	for (const int index : _bodyIndices)
	{
		BroadPhaseEntry entry{};
		entry.bodyIndex = index;
		entry.bounds = ComputeBodyBounds(slots[index].data);
		slotBounds[index] = entry.bounds;
		_tree.entries.push_back(entry);
	}
	// 空なら終わる
	if (_tree.entries.empty()) return;

	// 全部のAABBの中心を点として並べてそれらが入る最小のAABBを作成するための範囲を出す
	Vector3 centerMin{ (_tree.entries[0].bounds.min + _tree.entries[0].bounds.max) * 0.5f };
	Vector3 centerMax{ centerMin }; // 最初は最小値
	for (const BroadPhaseEntry& entry : _tree.entries)
	{
		const Vector3 center{ (entry.bounds.min + entry.bounds.max) * 0.5f };
		centerMin = Vector3{ (std::min)(centerMin.x, center.x), (std::min)(centerMin.y, center.y), (std::min)(centerMin.z, center.z) };
		centerMax = Vector3{ (std::max)(centerMax.x, center.x), (std::max)(centerMax.y, center.y), (std::max)(centerMax.z, center.z) };
	}

	// 中心の範囲の中の0から1の位置へ直してMorton番号を作る
	const Vector3 size{ centerMax - centerMin };
	for (BroadPhaseEntry& entry : _tree.entries)
	{
		const Vector3 center{ (entry.bounds.min + entry.bounds.max) * 0.5f };
		const float x{ size.x > Math::EPSILON ? (center.x - centerMin.x) / size.x : 0.0f };
		const float y{ size.y > Math::EPSILON ? (center.y - centerMin.y) / size.y : 0.0f };
		const float z{ size.z > Math::EPSILON ? (center.z - centerMin.z) / size.z : 0.0f };
		entry.mortonCode = ComputeMortonCode(x, y, z);
	}

	// Morton番号の小さい順に並べ替える
	std::sort(_tree.entries.begin(), _tree.entries.end(), [](const BroadPhaseEntry& _left, const BroadPhaseEntry& _right) { return _left.mortonCode < _right.mortonCode; });
	BuildBroadPhaseNode(_tree, 0, static_cast<int>(_tree.entries.size() - 1)); // 並べた一覧から木を組み立てる
}

BodyBounds PhysicsSystem::ComputeBodyBounds(const BodyData& _body)
{
	// 三角形の集まりと高さの講師は登録時に覚えたローカルの箱を使う
	const BodyBounds* localBounds{ nullptr };
	if (_body.shape.index() == TRIANGLE_MESH_SHAPE_INDEX)
	{
		const int meshIndex{ UnpackIndex(std::get<TriangleMeshShape>(_body.shape).mesh.GetRaw(PassKey{})) };
		if (meshIndex >= 0 && meshIndex < static_cast<int>(triangleMeshSlots.size())) localBounds = &triangleMeshSlots[meshIndex].data.localBounds;
	}
	else if (_body.shape.index() == HEIGHT_FIELD_SHAPE_INDEX)
	{
		const int meshIndex{ UnpackIndex(std::get<HeightFieldShape>(_body.shape).heightField.GetRaw(PassKey{})) };
		if (meshIndex >= 0 && meshIndex < static_cast<int>(heightFieldSlots.size())) localBounds = &heightFieldSlots[meshIndex].data.localBounds;
	}
	else
	{
		// 球、カプセル、箱はワールドへ直した形から求める
		const Shape worldShape{ ToWorldShape(_body) };
		return std::visit([](const auto& _shape) { return GetBounds(_shape); }, worldShape);
	}

	// 見つからない場合はBodyの位置だけの箱にする
	if (!localBounds) return BodyBounds{ _body.position, _body.position };

	// ローカルの箱を Bodyの回転で回っている箱とみなして囲む箱を求める
	const Vector3 localCenter{ (localBounds->min + localBounds->max) * 0.5f };
	const Vector3 halfSize{ (localBounds->max - localBounds->min) * 0.5f };
	return GetBounds(Box{ ToWorldPoint(localCenter, _body), halfSize, _body.rotation });
}

int PhysicsSystem::FindBroadPhaseSplit(const BroadPhaseTree& _tree, int _first, int _last)
{
	// 両端の番号が同じなら違う桁がないので真ん中で分ける
	const std::uint32_t firstCode{ _tree.entries[_first].mortonCode };
	const std::uint32_t lastCode{ _tree.entries[_last].mortonCode };
	if (firstCode == lastCode) return (_first + _last) / 2;

	// 両端の番号で一番上の違う桁を探す
	int bit{ MORTON_BIT_COUNT - 1 };
	while ((((firstCode ^ lastCode) >> bit) & 1u) == 0u)
	{
		bit--;
	}

	// 並んでいるのでその桁が0の物が前に集まる 0が最後の番号を二分探索する
	int low{ _first }; // その桁が0だとわかっている番号
	int high{ _last }; // その桁が1だとわかっている番号
	while (high - low > 1)
	{
		int middle{ (low + high) / 2 };
		if (((_tree.entries[middle].mortonCode >> bit) & 1u) == 0u) low = middle;
		else high = middle;
	}
	return low;
}

int PhysicsSystem::BuildBroadPhaseNode(BroadPhaseTree& _tree, int _first, int _last)
{
	// 先に自分の位置をもつ(下のノードを作ると一覧が伸びるため参照ではなく番号で覚えなければならない)
	const int nodeIndex{ static_cast<int>(_tree.nodes.size()) };
	_tree.nodes.push_back(BroadPhaseNode{});

	// 一つだけなら葉
	if (_first == _last)
	{
		_tree.nodes[nodeIndex].entryIndex = _first;
		_tree.nodes[nodeIndex].bounds = _tree.entries[_first].bounds;
		return nodeIndex;
	}

	// 2つに分けてそれぞれの節を作る
	const int split{ FindBroadPhaseSplit(_tree, _first, _last) };
	const int left{ BuildBroadPhaseNode(_tree, _first, split) };
	const int right{ BuildBroadPhaseNode(_tree, split + 1, _last) };

	// 自分の箱は2つの子の箱を両方囲む箱
	const BodyBounds& leftBounds{ _tree.nodes[left].bounds };
	const BodyBounds& rightBounds{ _tree.nodes[right].bounds };
	_tree.nodes[nodeIndex].left = left;
	_tree.nodes[nodeIndex].right = right;
	// 左側の箱を右側の指定点まで含めた箱に拡張する関数を使って両方の箱が入った箱にする(minを入れて拡張してからmaxにすることによって確実に入るようにしている)
	_tree.nodes[nodeIndex].bounds = ExpandBounds(ExpandBounds(leftBounds, rightBounds.min), rightBounds.max);
	return nodeIndex;
}

void PhysicsSystem::QueryBroadPhase(const BroadPhaseTree& _tree, const BodyBounds& _bounds, std::vector<int>& _result)
{
	if (_tree.nodes.empty()) return;

	// rootから始めて後で調べる節を積みながらたどる
	broadPhaseStack.clear();
	broadPhaseStack.push_back(0); // root
	while (!broadPhaseStack.empty())
	{
		const BroadPhaseNode& node{ _tree.nodes[broadPhaseStack.back()] };
		broadPhaseStack.pop_back();

		// 箱が重ならなければ この節より下は全部飛ばす
		if (!IsBoundsOverlapped(node.bounds, _bounds)) continue;

		// 葉ならBodyを受け取る 
		if (node.entryIndex >= 0)
		{
			_result.push_back(_tree.entries[node.entryIndex].bodyIndex);
			continue;
		}
		broadPhaseStack.push_back(node.left);
		broadPhaseStack.push_back(node.right);
	}
}

void PhysicsSystem::CollectBroadPhasePairs(int _index)
{
	// 動かせるBodyの木へ聞く自分が動かせるBodyなら動かないBodyへの木へも聞く
	broadPhaseCandidates.clear();
	QueryBroadPhase(movingTree, slotBounds[_index], broadPhaseCandidates);
	if (slots[_index].data.motionType != MotionType::Static) QueryBroadPhase(staticTree, slotBounds[_index], broadPhaseCandidates);

	for (const int other : broadPhaseCandidates)
	{
		// 自分は除く相手も探す側なら同じ組が入るがあとで一つになる
		if (other == _index) continue;
		broadPhasePairs.push_back(BroadPhasePair{ (std::min)(_index, other), (std::max)(_index, other) });
	}
}

void PhysicsSystem::CollectQueryCandidates(const BodyBounds& _bounds)
{
	// Stepより前やBodyを作った直後でも正しく調べられるように木はここで作り直す
	UpdateBodyLists();
	if (isStaticTreeDirty)
	{
		BuildBroadPhaseTree(staticBodyIndices, staticTree);
		isStaticTreeDirty = false;
	}
	if (isMovingTreeDirty)
	{
		BuildBroadPhaseTree(movingBodyIndices, movingTree);
		isMovingTreeDirty = false;
	}

	// 丸めの誤差で触れている相手を落とさないように少し大きめに広げてから木へ聞く
	const Vector3 margin{ QUERY_BOUNDS_MARGIN, QUERY_BOUNDS_MARGIN, QUERY_BOUNDS_MARGIN };
	const BodyBounds bounds{ _bounds.min - margin, _bounds.max + margin };
	queryCandidates.clear();
	QueryBroadPhase(staticTree, bounds, queryCandidates);
	QueryBroadPhase(movingTree, bounds, queryCandidates);

	// 木から返る順は決まっていないので小さい順に並べる
	std::sort(queryCandidates.begin(), queryCandidates.end());
}

void PhysicsSystem::WakeTouchedBodies()
{
	std::size_t checkedCount{ 0 }; // broadPhasePairsのここより前は調べ終わった
	while (checkedCount < broadPhasePairs.size())
	{
		wokenBodyIndices.clear();
		const std::size_t pairCount{ broadPhasePairs.size() };
		for (; checkedCount < pairCount; checkedCount++)
		{
			const int indexA{ broadPhasePairs[checkedCount].indexA };
			const int indexB{ broadPhasePairs[checkedCount].indexB };
			const BodyData& bodyA{ slots[indexA].data };
			const BodyData& bodyB{ slots[indexB].data };

			// 片方だけが眠っている組を見る
			if (bodyA.isSleeping == bodyB.isSleeping) continue;
			if (bodyA.isTrigger || bodyB.isTrigger) continue;
			if (!IsLayerMatched(bodyA.layer, bodyB.collisionMask) || !IsLayerMatched(bodyB.layer, bodyA.collisionMask)) continue;

			// 囲む箱が重なっているだけでは起こさず形状が重なっている時に起こす
			ShapeToShapeResult result{};
			if (!ComputeBodyContact(bodyA, bodyB, result)) continue;
			WakeIsland(bodyA.isSleeping ? indexA : indexB);
		}
		// 起こしたBodyは探す側になったので そのBodyの組も集める(増えた組は次の周で調べる)
		for (const int index : wokenBodyIndices)
		{
			CollectBroadPhasePairs(index);
		}
	}
}

void PhysicsSystem::WakeIsland(int _index)
{
	if (!slots[_index].data.isSleeping) return;

	// 同じかたまりの番号を持つBodyを全部起こす
	const int island{ slots[_index].data.sleepIsland };
	for (const int index : movingBodyIndices)
	{
		BodyData& data{ slots[index].data };
		if (!data.isSleeping || data.sleepIsland != island) continue;
		data.isSleeping = false;
		data.sleepIsland = -1;
		data.restTime = 0.0f;
		wokenBodyIndices.push_back(index);
	}
}

void PhysicsSystem::WakeAllBodies()
{
	for (const int index : movingBodyIndices)
	{
		BodyData& data{ slots[index].data };
		data.isSleeping = false;
		data.sleepIsland = -1;
		data.restTime = 0.0f;
	}
}

void PhysicsSystem::UpdateSleep(float _deltaTime)
{
	islandParents.resize(slots.size());
	islandRestTimes.resize(slots.size());

	// 起きているDynamicごとに時間を数えて一塊にする
	for (const int index : movingBodyIndices)
	{
		BodyData& data{ slots[index].data };
		if (data.motionType != MotionType::Dynamic || data.isSleeping) continue;

		const bool isResting{ data.velocity.LengthSquared() < SLEEP_LINEAR_SPEED * SLEEP_LINEAR_SPEED && data.angularVelocity.LengthSquared() < SLEEP_ANGULAR_SPEED * SLEEP_ANGULAR_SPEED };
		data.restTime = isResting ? data.restTime + _deltaTime : 0.0f;
		islandParents[index] = index;
		islandRestTimes[index] = (std::numeric_limits<float>::max());
	}

	// 押し合って起きているDynamic同士を同じ塊につなぐ
	for (const ContactSolveData& solve : contactSolveData)
	{
		if (!solve.isSolved) continue;
		const BodyData& bodyA{ slots[solve.indexA].data };
		const BodyData& bodyB{ slots[solve.indexB].data };
		if (bodyA.motionType != MotionType::Dynamic || bodyB.motionType != MotionType::Dynamic) continue;
		if (bodyA.isSleeping || bodyB.isSleeping) continue;

		const int rootA{ FindIslandRoot(solve.indexA) };
		const int rootB{ FindIslandRoot(solve.indexB) };
		if (rootA != rootB) islandParents[rootB] = rootA; // Bの位置に親であるAのindexを入れる(つなぐ)
	}

	// 塊ごとに一番短い止まっている時間を代表の位置へ集める
	for (const int index : movingBodyIndices)
	{
		const BodyData& data{ slots[index].data };
		if (data.motionType != MotionType::Dynamic || data.isSleeping) continue;

		const int root{ FindIslandRoot(index) };
		islandRestTimes[root] = (std::min)(islandRestTimes[root], data.restTime);
	}

	// 塊の全部が決めた時間より長く眠っていたら塊ごと眠らせる
	for (const int index : movingBodyIndices)
	{
		BodyData& data{ slots[index].data };
		if (data.motionType != MotionType::Dynamic || data.isSleeping) continue;

		const int root{ FindIslandRoot(index) };
		if (islandRestTimes[root] < SLEEP_TIME) continue;
		data.isSleeping = true;
		data.sleepIsland = root;
		data.velocity = Vector3::Zero;
		data.angularVelocity = Vector3::Zero;
	}
}

int PhysicsSystem::FindIslandRoot(int _index)
{
	// 親が自分自身になるまでたどる たどりながら親を1つ上へつなぎ直して次から短くする
	int index{ _index };
	while (islandParents[index] != index)
	{
		islandParents[index] = islandParents[islandParents[index]];
		index = islandParents[index];
	}
	return index;
}

Vector3 PhysicsSystem::SlideCharacter(const Capsule& _capsule, Vector3 _move, const CharacterMoveSetting& _setting, bool& _isCeilingHit, bool& _isWallHit, Vector3& _supportNormal)
{
	const Vector3 up{ Vector3::Normalized(_setting.upDirection) };
	const float groundNormalUp{ std::cos(_setting.slopeLimit) }; // 地面とみなす法線が上へ向く量
	const float walkableNormalUp{ _setting.isSlopeLimitEnabled ? groundNormalUp : Math::EPSILON }; // 歩ける地面とみなす下限

	Vector3 moved{ Vector3::Zero }; // ここまで動いた量
	Vector3 remaining{ _move }; // まだ動いていない量
	Vector3 previousNormal{ Vector3::Zero }; // 一つ前に沿わせた面の法線
	bool hasPreviousNormal{ false }; // 一つ前に沿わせた面があるか

	for (int i = 0; i < CHARACTER_SLIDE_COUNT; i++)
	{
		const float remainingLength{ remaining.Length() };
		if (remainingLength <= Math::EPSILON) break; // 残りの量がほぼ0になったら抜ける
		const Vector3 direction{ remaining / remainingLength };

		// 隙間の分だけ太らせた形で調べる ここで触れた位置で止めると本体は隙間を保ったまま止まる
		const Capsule inflated{ _capsule.startPos + moved, _capsule.endPos + moved, _capsule.radius + _setting.skinWidth };
		RaycastResult hit{};
		if (!Sweep(inflated, direction, remainingLength, hit, _setting.collisionMask, _setting.ignoreBody))
		{
			// 何にも当たらなければすすめる
			moved += remaining;
			break;
		}

		// 当たった距離まで進む
		moved += direction * hit.distance;
		Vector3 rest{ direction * (remainingLength - hit.distance) }; // 当たった後に残った動き
		const float normalUp{ Vector3::Dot(hit.normal, up) }; // 法線が上へ向いている量

		// 下を向いた面に当たったことを覚える
		if (normalUp <= -groundNormalUp) _isCeilingHit = true;

		// 下を向いた面に当たったことを覚える
		if (normalUp <= -groundNormalUp) _isCeilingHit = true;
		// 歩けない面に横から止められたことを覚える
		else if (normalUp < walkableNormalUp) _isWallHit = true;

		// 歩ける地面は下向きの分を支える(坂などに立っている時のずり落ち防止)
		if (normalUp >= walkableNormalUp)
		{
			_supportNormal = hit.normal; // 支えた面の法線を覚える
			const float restUp{ Vector3::Dot(rest, up) }; // 残りが上に向いている量
			if (restUp < 0.0f) rest -= up * restUp;
		}

		// 残りから面へ向かう成分を引いて面に沿う成分だけ残す
		Vector3 slideNormal{ hit.normal }; // 沿わせる面の法線
		remaining = rest - slideNormal * Vector3::Dot(rest, slideNormal);

		// 急な坂を登る向きになったら法線を水平に倒して壁として扱う
		if (_setting.isSlopeLimitEnabled && normalUp > 0.0f && normalUp < groundNormalUp && Vector3::Dot(remaining, up) > 0.0f)
		{
			const Vector3 flatNormal{ hit.normal - up * normalUp }; // 上へ向いている分を引くと水平の成分だけ残る
			const float flatLength{ flatNormal.Length() };
			if (flatLength > Math::EPSILON)
			{
				slideNormal = flatNormal / flatLength;
				remaining = rest - slideNormal * Vector3::Dot(rest, slideNormal);
			}
		}

		// 残りが一つ前の面へ入る向きなら2つめの面の境界の線に沿う部分だけ残す
		if (hasPreviousNormal && Vector3::Dot(remaining, previousNormal) < 0.0f)
		{
			const Vector3 crease{ Vector3::Cross(previousNormal, slideNormal) }; // 二つの境界の境目の向き
			const float creaseLengthSquared{ crease.LengthSquared() };
			if (creaseLengthSquared <= Math::EPSILON * Math::EPSILON) break; // 二つの面が同じか真逆で面を作れない
			remaining = crease * (Vector3::Dot(remaining, crease) / creaseLengthSquared);
		}
		previousNormal = slideNormal;
		hasPreviousNormal = true;
	}
	return moved;
}

bool PhysicsSystem::StepCharacter(const Capsule& _capsule, Vector3 _move, const CharacterMoveSetting& _setting, Vector3& _moved, Vector3& _groundNormal, bool& _isCeilingHit)
{
	const Vector3 up{ Vector3::Normalized(_setting.upDirection) };
	const float moveUp{ Vector3::Dot(_move, up) }; // 動きたい量が上へ向いている量
	const Vector3 lateral{ _move - up * moveUp }; // 横の動き
	const float lateralLength{ lateral.Length() };

	// 上へ動く時(ジャンプ)と横へ動かない時は段を登らない
	if (_setting.stepHeight <= 0.0f || moveUp > 0.0f || lateralLength <= Math::EPSILON) return false;

	const float walkableNormalUp{ _setting.isSlopeLimitEnabled ? std::cos(_setting.slopeLimit) : Math::EPSILON }; // 歩ける地面とみなす法線が上へ向く量の下限
	const float radius{ _capsule.radius + _setting.skinWidth }; // 隙間の分だけ太らせた半径

	// 上への移動 登れる高さまで持ち上げる 天井があれば手前で止まる
	RaycastResult hit{};
	float liftedHeight{ _setting.stepHeight }; // 実際に持ち上げた高さ
	if (Sweep(Capsule{ _capsule.startPos, _capsule.endPos, radius }, up, _setting.stepHeight, hit, _setting.collisionMask, _setting.ignoreBody)) liftedHeight = hit.distance;
	Vector3 moved{ up * liftedHeight }; // ここまで動いた量

	// 持ち上げた位置から横方向に動かす
	bool isCeilingHit{ false }; // 横へ進む間に天井に当たったか
	bool isWallHit{ false }; // 横へ進む間に歩けない面に当たったか
	Vector3 supportNormal{ Vector3::Zero }; // 横へ進む間に支えた面の法線
	moved += SlideCharacter(Capsule{ _capsule.startPos + moved, _capsule.endPos + moved, _capsule.radius }, lateral, _setting, isCeilingHit, isWallHit, supportNormal);

	// 持ち上げた分ともともと下へ動きたかった分を合わせて下す
	const float downDistance{ liftedHeight - moveUp };
	if (downDistance <= Math::EPSILON) return false;
	const Capsule sideCapsule{ _capsule.startPos + moved, _capsule.endPos + moved, radius }; // 横へ進んだところの形
	if (!Sweep(sideCapsule, -up, downDistance, hit, _setting.collisionMask, _setting.ignoreBody)) return false;
	moved -= up * hit.distance;

	// 最初に触れた所が足元から登れる高さを超えていたら登らない 下の丸みの分だけ高い段差に乗るのを防ぐ
	const float footHeight{ (std::min)(Vector3::Dot(_capsule.startPos, up), Vector3::Dot(_capsule.endPos, up)) - radius }; // 足元の高さ
	if (Vector3::Dot(hit.worldPosition, up) - footHeight > _setting.stepHeight + _setting.skinWidth) return false;

	// おろした先が歩ける面でなければ段の角に乗りかけているのか急な坂なのかを半径の分だけ先で調べる
	Vector3 groundNormal{ hit.normal }; // 乗る面の法線
	if (Vector3::Dot(hit.normal, up) < walkableNormalUp)
	{
		if (Vector3::Dot(moved, up) <= Math::EPSILON) return false; // 登っていなければ段ではない
		const Vector3 forward{ lateral / lateralLength };
		float forwardDistance{ radius }; // 先へ進める距離
		if (Sweep(sideCapsule, forward, radius, hit, _setting.collisionMask, _setting.ignoreBody)) forwardDistance = hit.distance;
		const Vector3 forwardMove{ forward * forwardDistance };
		const Capsule forwardCapsule{ sideCapsule.startPos + forwardMove, sideCapsule.endPos + forwardMove, radius };
		if (!Sweep(forwardCapsule, -up, downDistance, hit, _setting.collisionMask, _setting.ignoreBody)) return false;
		if (Vector3::Dot(hit.normal, up) < walkableNormalUp) return false;
		groundNormal = hit.normal;
	}
	_moved = moved;
	_groundNormal = groundNormal;
	_isCeilingHit = isCeilingHit;
	return true;
}

