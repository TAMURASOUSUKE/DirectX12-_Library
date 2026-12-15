#pragma once
#include <vector>
#include <stack>
#include <span>
#include <cstdint>
#include "PhysicsInternalConstant.h"
#include "PhysicsInternalType.h"
#include "../Collision/CollisionSystem.h"
#include "../Core/Handle/BodyHandle.h"
#include "../Core/Handle/TriangleMeshHandle.h"
#include "../Core/Handle/HeightFieldHandle.h"

// Bodyの台帳を持ち、物理のシミュレーションを進める
class PhysicsSystem
{
public:
	PhysicsSystem() = default;
	~PhysicsSystem() = default;

	PhysicsSystem(const PhysicsSystem& _other) = delete;
	PhysicsSystem& operator=(const PhysicsSystem& _other) = delete;

	// 台帳の枠を確保する
	void Setup();
	// 終了処理
	void Shutdown();

	// 設定データからBodyを作成する
	BodyHandle CreateBody(const BodyDesc& _desc);
	// 指定ハンドルの削除
	bool DestroyBody(BodyHandle _handle);

	// 頂点と番号の並びから三角形の集まりを登録する(番号は3つで三角形1枚)
	TriangleMeshHandle CreateTriangleMesh(std::span<const Vector3> _vertices, std::span<const std::uint32_t> _indices);
	// 三角形の集まりを削除する(Bodyが使っている間は断る)
	bool DestroyTriangleMesh(TriangleMeshHandle _handle);

	// 高さの並びから高さの格子を登録する(点の数はXとZそれぞれ2以上 高さは heights[z * countX + x] の順)
	HeightFieldHandle CreateHeightField(int _countX, int _countZ, float _cellSize, std::span<const float> _heights);
	// 高さの格子を削除する(Bodyが使っている間は断る)
	bool DestroyHeightField(HeightFieldHandle _handle);

	// 固定の刻み一回分だけ進める(重力->速度->位置)
	void Step(float _deltaTime);

	// 取得(失敗時は初期値を返す)
	Vector3 GetPosition(BodyHandle _handle);
	Quaternion GetRotation(BodyHandle _handle);
	Vector3 GetVelocity(BodyHandle _handle);
	BodyState GetState(BodyHandle _handle);

	// 眠っているか
	bool IsSleeping(BodyHandle _handle);

	// 設定
	bool SetPosition(BodyHandle _handle, Vector3 _position);
	bool SetRotation(BodyHandle _handle, Quaternion _rotation);
	bool SetVelocity(BodyHandle _handle, Vector3 _velocity);

	// 直近のStepで見つかった接触の一覧
	std::span<const BodyToBodyResult> GetContacts() const;

	// Raycastを行い結果を引数で受け取る
	bool Raycast(Vector3 _origin, Vector3 _direction, float _maxDistance, RaycastResult& _result, std::uint32_t _collisionMask, BodyHandle _ignoreBody);

	// 形と重なっているBodyを全て調べて結果を引数で受け取る
	bool Overlap(const Shape& _shape, OverlapResult& _result, std::uint32_t _collisionMask, BodyHandle _ignoreBody);

	// 球かカプセルを動かした時に最初に触れるBodyを調べ結果を引数で受け取る
	bool Sweep(const Shape& _shape, Vector3 _direction, float _maxDistance, RaycastResult& _result, std::uint32_t _collisionMask, BodyHandle _ignoreBody);

	// カプセルを動かしたい量だけ動かし 面に当たったら沿って進めた結果を引数で受け取る
	bool MoveCharacter(const Capsule& _capsule, Vector3 _move, const CharacterMoveSetting& _setting, CharacterMoveResult& _result);

	// 溜まっている接触の通知の一覧(次のStepかClearContactEventsまで有効)
	std::span<const ContactEvent> GetContactEvents() const;

	// 溜まっている接触の通知を空にする
	void ClearContactEvents();

	// 触れ続けている通知を出すかを設定する
	void SetContactStayEventEnabled(bool _isEnabled);

	// Dynamicへ掛ける重力加速度を設定する(向きと大きさ)
	void SetGravity(Vector3 _gravity);

	// Dynamicへ掛ける重力加速度を取得する
	Vector3 GetGravity() const;

private:
	// ハンドルを検証してBodyを一つ返す
	BodyData* Lookup(BodyHandle _handle);
	// ハンドルを検証して三角形の集まりを一つ返す
	TriangleMeshData* Lookup(TriangleMeshHandle _handle);
	// ハンドルを検証して高さの格子を一つ返す
	HeightFieldData* Lookup(HeightFieldHandle _handle);

	// Body2つの形をワールドへ直し表から関数を選んで接触を計算する
	bool ComputeBodyContact(const BodyData& _bodyA, const BodyData& _bodyB, ShapeToShapeResult& _result);

	// 全ての組を調べて接触の一覧を作り直す
	void UpdateContacts();

	// 片方が三角形の集まりの組を三角形ごとに調べて接触を足す
	void AddTriangleMeshContacts(int _indexA, int _indexB);

	// 片方が高さの格子の組を 形が重なる升の三角形ごとに調べて接触を足す
	void AddHeightFieldContacts(int _indexA, int _indexB);

	// 接触を一つ一覧へ足す
	void PushContact(int _indexA, int _indexB, const ShapeToShapeResult& _result);

	// 接触している組の速度を直す
	void SolveVelocities();

	// 残っためり込みを位置で戻す
	void CorrectPositions();

	// 前のStepの組と今のStepの組を比べて通知を溜める
	void UpdateContactEvents();

	// 通知を一つ一覧へ足す
	void PushContactEvent(ContactEventKind _type, const ContactPair& _pair);

	// Bodyを作ったり消したりした後に動かせるbodyと動かせないbody、探す側のbodyの番号の一覧を作り直す
	void UpdateBodyLists();

	// 渡した番号のBodyと囲む箱とMorton番号を作り番号の順に並べ替えて木を組み立てる
	void BuildBroadPhaseTree(const std::vector<int>& _bodyIndices, BroadPhaseTree& _tree);

	// Body一つを囲む箱をワールドで求める
	BodyBounds ComputeBodyBounds(const BodyData& _body);

	// 並んだ一覧の _first から _last を2つに分ける場所を探す(返す番号までが左)
	int FindBroadPhaseSplit(const BroadPhaseTree& _tree, int _first, int _last);

	// 並んだ一覧の _first から _last で節を作り その番号を返す(自分自身を呼んで下の節も作る)
	int BuildBroadPhaseNode(BroadPhaseTree& _tree, int _first, int _last);

	// 木をたどり 箱が重なるBodyの番号をresultの後ろへ足す(自分自身も入る 順番は決まっていない _resultは空にしない)
	void QueryBroadPhase(const BroadPhaseTree& _tree, const BodyBounds& _bounds, std::vector<int>& _result);

	// 木へ聞き 箱が重なる相手との組を broadPhasePairs へ足す
	void CollectBroadPhasePairs(int _index);

	// 古くなった木を作り直してから箱が重なるBodyの番号をqueryCandidatesに小さい順に入れる
	void CollectQueryCandidates(const BodyBounds& _bounds);

	// 起きているBodyに触れられた眠っているBodyを かたまりごと起こす(起こしたBodyの組も集め 起きるBodyがなくなるまでくり返す)
	void WakeTouchedBodies();

	// 眠っているBodyと 一緒に眠ったかたまりの全部を起こす(起こした番号は wokenBodyIndices へ足す 起きていれば何もしない)
	void WakeIsland(int _index);

	// 眠っているBodyを全部起こす
	void WakeAllBodies();

	// 止まっている時間を数え 押し合いでつながったかたまりの全部が止まり続けていたら かたまりごと眠らせる
	void UpdateSleep(float _deltaTime);

	// かたまりの代表の番号を返す(たどった道は短くつなぎ直す)
	int FindIslandRoot(int _index);

	// カプセルを動かし 面に当たったら沿って進めて動けた量を返す
	Vector3 SlideCharacter(const Capsule& _capsule, Vector3 _move, const CharacterMoveSetting& _setting, bool& _isCeilingHit, bool& _isWallHit, Vector3& _supportNormal);

	// カプセルを上 横 下の順に動かして段を登る 登れない時はfalseを返し引数を書き換えない
	bool StepCharacter(const Capsule& _capsule, Vector3 _move, const CharacterMoveSetting& _setting, Vector3& _moved, Vector3& _groundNormal, bool& _isCeilingHit);

private:
	std::vector<BodySlot> slots{}; // bodyの台帳
	std::stack<int> freeList{}; // 再利用できる番号

	std::vector<TriangleMeshSlot> triangleMeshSlots{}; // 三角形の集まりの台帳
	std::stack<int> triangleMeshFreeList{}; // 再利用できる三角形の集まりの番号

	std::vector<HeightFieldSlot> heightFieldSlots{}; // 高さの格子の台帳
	std::stack<int> heightFieldFreeList{}; // 再利用できる高さの格子の番号

	std::vector<BodyToBodyResult> contacts{}; // 直近のStepの接触の一覧
	CollisionSystem collisionSystem{}; // 形どうしの接触を計算する
	Vector3 gravity{ 0.0f, GRAVITY_Y, 0.0f }; // Dynamicへ掛ける重力加速度(向きと大きさ)

	std::vector<ContactSolveData> contactSolveData{}; // contactsと同じ並びの解決用データ

	BroadPhaseTree movingTree{}; // 動かせるBodyが入った木
	BroadPhaseTree staticTree{}; // 動かないBodyの木
	std::vector<BodyBounds> slotBounds{}; // slotsと同じ並びの囲む箱
	std::vector<BroadPhasePair> broadPhasePairs{}; // 絞り込みで見つけた細かく調べる組
	std::vector<int> movingBodyIndices{}; // 動かせるbodyのslot番号(小さい順)
	std::vector<int> staticBodyIndices{}; // 動かせないbodyのslot番号(小さい順)
	std::vector<int> searcherBodyIndices{}; // 木へ聞く側のBodyのslotsの番号(小さい順)
	std::vector<int> broadPhaseStack{}; // 木をたどる時に後で調べる節の番号を積む
	std::vector<int> broadPhaseCandidates{}; // 木から受け取った相手のBodyの番号
	std::vector<int> queryCandidates{}; // RaycastとOverlapとSweepで箱が重なったBodyのslotsの番号
	std::vector<int> wokenBodyIndices{}; // 起こしたBodyのslots番号
	std::vector<int> islandParents{}; // slotsと同じ並び塊の中での親の番号(自分自身なら代表)
	std::vector<float> islandRestTimes{}; // slotsと同じ並び 代表の位置に塊の中で一番短い止まっている時間を入れる
	bool isBodyListDirty{ true }; // Bodyを作ったり消したりしたときに番号の一覧を作り直す必要があるか
	bool isStaticTreeDirty{ true }; // 動かないbodyが変わったのでそれ用の木を作り直す必要があるか
	bool isMovingTreeDirty{ true }; // 動かせるbodyが変わったか動いたのでそれ用の木を作り直す必要がある

	std::vector<ContactEvent> contactEvents{}; // 接触の通知
	std::vector<ContactPair> previousPairs{}; // 前のStepで触れていた組
	std::vector<ContactPair> currentPairs{}; // 今のStepで触れていた組
	bool isContactStayEventEnabled{ true }; // 触れ続けている通知を出すか
};
