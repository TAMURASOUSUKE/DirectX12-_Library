#include "../Src/Facade/TSLib.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <span>
#include <string>
#include <variant>
#include <vector>

// 起動時の数値テストの結果
struct TestResult
{
	int failedCount{ 0 };
	std::string firstFailure{};
	double largeFieldStepMilliseconds{ 0.0 }; // 広い高さの格子の上でのStep一回の平均時間
	double manyBodySweepMilliseconds{ 0.0 }; // 動かないBodyが多い時のSweep一回の平均時間
};

// 画面に出すためにテスト側で持つBody一つ分の情報(Physicsは描かないので形状と色はここで覚える)
struct TestBody
{
	const char* name{ "" }; // 画面に出す名前
	BodyDesc desc{}; // 作成に使った設定(Rキーで作り直すときにも使う)
	Vector4 color{ 1.0f, 1.0f, 1.0f, 1.0f }; // 描画色
	BodyHandle handle{}; // 作成したBody
};

// 画面に置く三角形の集まりの頂点(山の形 稜線はz軸に沿う 描画にも使うのでテスト側で覚える)
const std::vector<Vector3> TENT_VERTICES{
	{ -2.0f, 0.0f, -2.0f }, { -2.0f, 0.0f, 2.0f }, // 左の裾
	{ 0.0f, 1.5f, -2.0f }, { 0.0f, 1.5f, 2.0f }, // 稜線
	{ 2.0f, 0.0f, -2.0f }, { 2.0f, 0.0f, 2.0f }, // 右の裾
};
// 画面に置く三角形の集まりの番号(3つで三角形1枚 左の斜面2枚 右の斜面2枚)
const std::vector<std::uint32_t> TENT_INDICES{ 0, 1, 2,  1, 3, 2,  2, 3, 4,  3, 5, 4 };
// 山を置く位置
const Vector3 TENT_POSITION{ 8.5f, 0.0f, 0.0f };

// 画面に置く高さの格子(点は5x5 升は一辺2 描画にも使うのでテスト側で覚える)
constexpr int FIELD_COUNT_X{ 5 };
constexpr int FIELD_COUNT_Z{ 5 };
constexpr float FIELD_CELL_SIZE{ 2.0f };
// 高さの並び heights[z * countX + x] 手前が低く奥へ向かって上がる坂と中央のくぼみ
const std::vector<float> FIELD_HEIGHTS{
	0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 0.2f, 0.0f, 0.2f, 0.0f,
	0.3f, 0.5f, 0.2f, 0.5f, 0.3f,
	0.8f, 1.0f, 0.8f, 1.0f, 0.8f,
	1.5f, 1.5f, 1.5f, 1.5f, 1.5f,
};
// 高さの格子を置く位置(格子の角)
const Vector3 FIELD_POSITION{ -15.5f, 0.0f, -4.0f };

// 画面に置くRay一本分(動かさない)
struct TestRay
{
	Vector3 origin{ Vector3::Zero }; // 始点
	Vector3 direction{ 0.0f, -1.0f, 0.0f }; // 向き
	float maxDistance{ 10.0f }; // 最大距離
};
// 画面に置くRay 坂の格子へ下向き 山の左の斜面へ下向き 床の上を横切る水平
const std::vector<TestRay> TEST_RAYS{
	{ { FIELD_POSITION.x + 1.0f, 6.0f, FIELD_POSITION.z + 5.5f }, { 0.0f, -1.0f, 0.0f }, 10.0f },
	{ { TENT_POSITION.x - 1.0f, 6.0f, 1.0f }, { 0.0f, -1.0f, 0.0f }, 10.0f },
	{ { -7.0f, 0.6f, 0.0f }, { 1.0f, 0.0f, 0.0f }, 20.0f },
};

// 画面で動かすSweepの進む向き一つ分
struct TestSweepDirection
{
	const char* name{ "" }; // 画面に出す名前
	Vector3 direction{ 1.0f, 0.0f, 0.0f }; // 進む向き
};
// Gキーで順に切り替える向き 軸に沿う5つと斜め下
const std::vector<TestSweepDirection> TEST_SWEEP_DIRECTIONS{
	{ "+X", { 1.0f, 0.0f, 0.0f } },
	{ "-X", { -1.0f, 0.0f, 0.0f } },
	{ "+Z", { 0.0f, 0.0f, 1.0f } },
	{ "-Z", { 0.0f, 0.0f, -1.0f } },
	{ "-Y", { 0.0f, -1.0f, 0.0f } },
	{ "+X-Y", { 1.0f, -1.0f, 0.0f } },
};

// 起動時に一回だけ走る数値テスト 確かめる項目と期待値はここへ書く
TestResult RunPhysicsTests()
{
	TestResult result{};
	// 条件が成り立たなかったら失敗として数える
	const auto check = [&result](const char* _name, bool _passed)
		{
			if (_passed) return;
			result.failedCount++;
			if (result.firstFailure.empty()) result.firstFailure = _name;
		};
	// 書き方 : check("項目の名前", 成り立つべき条件);

	// 通知のテスト以外では触れ続けている通知を出さない(読まずに溜めると上限に達してエラーログが出続けるため 通知のテストの中で出す設定へ戻す)
	Physics::SetContactStayEventEnabled(false);

	// Staticをわざと動かそうとしても動かないこと
	{
		constexpr int STEP_COUNT{ 60 }; // 1秒分進める
		BodyDesc desc{};
		desc.shapeData = Box{ Vector3::Zero, { 1.0f, 1.0f, 1.0f } };
		desc.position = { 1.0f, 2.0f, 3.0f };
		desc.motionType = MotionType::Static;
		desc.velocity = { 5.0f, 5.0f, 5.0f }; // わざと初速を入れる
		desc.isGravityEnabled = true; // わざと重力も有効にする

		const BodyHandle body{ Physics::CreateBody(desc) };
		check("static: created", body.IsValid());
		// 作成時に渡した初速は捨てられる
		check("static: initial velocity ignored", Physics::GetVelocity(body) == Vector3::Zero);
		// 後から速度を入れようとしても断られ、値も変わらない
		check("static: SetVelocity rejected", !Physics::SetVelocity(body, { 0.0f, 10.0f, 0.0f }));
		check("static: velocity stays zero", Physics::GetVelocity(body) == Vector3::Zero);
		// 重力が有効でもStepで位置と速度が変わらない
		for (int i{ 0 }; i < STEP_COUNT; i++) Physics::Step(Time::FixedDeltaTime());
		check("static: position unchanged after steps", Physics::GetPosition(body) == desc.position);
		check("static: velocity unchanged after steps", Physics::GetVelocity(body) == Vector3::Zero);
		check("static: destroyed", Physics::DestroyBody(body));
	}

	// 球以外の形が床で止まること と 摩擦が効くこと(床の上面は y=0)
	{
		constexpr int STEP_COUNT{ 180 }; // 3秒分進める
		constexpr float POSITION_TOLERANCE{ 0.03f }; // 止まる高さの許す誤差
		constexpr float SPEED_TOLERANCE{ 0.05f }; // 止まったとみなす速さ

		BodyDesc floorDesc{};
		floorDesc.shapeData = Box{ Vector3::Zero, { 10.0f, 0.5f, 10.0f } };
		floorDesc.position = { 0.0f, -0.5f, 0.0f };
		floorDesc.motionType = MotionType::Static;
		floorDesc.friction = 0.6f;
		const BodyHandle floorBody{ Physics::CreateBody(floorDesc) };

		// 落ちるカプセル(軸の半分0.5 半径0.3 なので止まる高さは0.8)
		BodyDesc capsuleDesc{};
		capsuleDesc.shapeData = Capsule{ { 0.0f, -0.5f, 0.0f }, { 0.0f, 0.5f, 0.0f }, 0.3f };
		capsuleDesc.position = { 0.0f, 2.0f, -6.0f };
		capsuleDesc.motionType = MotionType::Dynamic;
		const BodyHandle capsule{ Physics::CreateBody(capsuleDesc) };

		// 落ちる箱(半分の大きさ0.5 なので止まる高さは0.5)
		BodyDesc boxDesc{};
		boxDesc.shapeData = Box{ Vector3::Zero, { 0.5f, 0.5f, 0.5f } };
		boxDesc.position = { 0.0f, 2.0f, -2.0f };
		boxDesc.motionType = MotionType::Dynamic;
		const BodyHandle box{ Physics::CreateBody(boxDesc) };

		// 摩擦ありで滑る箱(止まるはず)
		BodyDesc roughDesc{ boxDesc };
		roughDesc.position = { -5.0f, 0.5f, 2.0f };
		roughDesc.velocity = { 3.0f, 0.0f, 0.0f };
		roughDesc.friction = 0.6f;
		const BodyHandle roughBox{ Physics::CreateBody(roughDesc) };

		// 摩擦なしで滑る箱(速さが変わらないはず)
		BodyDesc smoothDesc{ boxDesc };
		smoothDesc.position = { -5.0f, 0.5f, 6.0f };
		smoothDesc.velocity = { 1.0f, 0.0f, 0.0f };
		smoothDesc.friction = 0.0f;
		const BodyHandle smoothBox{ Physics::CreateBody(smoothDesc) };

		for (int i{ 0 }; i < STEP_COUNT; i++) Physics::Step(Time::FixedDeltaTime());

		const BodyState capsuleState{ Physics::GetState(capsule) };
		check("capsule: rests on floor", std::abs(capsuleState.position.y - 0.8f) < POSITION_TOLERANCE);
		check("capsule: stopped", std::abs(capsuleState.velocity.y) < SPEED_TOLERANCE);

		const BodyState boxState{ Physics::GetState(box) };
		check("box: rests on floor", std::abs(boxState.position.y - 0.5f) < POSITION_TOLERANCE);
		check("box: stopped", std::abs(boxState.velocity.y) < SPEED_TOLERANCE);

		const BodyState roughState{ Physics::GetState(roughBox) };
		check("friction: rough box stopped", std::abs(roughState.velocity.x) < SPEED_TOLERANCE);
		check("friction: rough box stays on floor", std::abs(roughState.position.y - 0.5f) < POSITION_TOLERANCE);

		const BodyState smoothState{ Physics::GetState(smoothBox) };
		check("friction: smooth box keeps speed", std::abs(smoothState.velocity.x - 1.0f) < SPEED_TOLERANCE);

		Physics::DestroyBody(floorBody);
		Physics::DestroyBody(capsule);
		Physics::DestroyBody(box);
		Physics::DestroyBody(roughBox);
		Physics::DestroyBody(smoothBox);
	}

	// 三角形の集まり 登録できること と 球が平らな三角形の上で止まること(面は y=0)
	// この項目と期待値はAIが置いた(形の大きさから機械的に決まる確認だけ)
	{
		constexpr int STEP_COUNT{ 180 }; // 3秒分進める
		constexpr float POSITION_TOLERANCE{ 0.03f }; // 止まる高さの許す誤差
		constexpr float SPEED_TOLERANCE{ 0.05f }; // 止まったとみなす速さ

		// 一辺20の平らな四角を三角形2枚で作る(対角線は x=z)
		const std::vector<Vector3> vertices{ { -10.0f, 0.0f, -10.0f }, { -10.0f, 0.0f, 10.0f }, { 10.0f, 0.0f, 10.0f }, { 10.0f, 0.0f, -10.0f } };
		const std::vector<std::uint32_t> indices{ 0, 1, 2,  0, 2, 3 };
		const TriangleMeshHandle mesh{ Physics::CreateTriangleMesh(vertices, indices) };
		check("mesh: registered", mesh.IsValid());

		BodyDesc meshDesc{};
		meshDesc.shapeData = TriangleMeshShape{ mesh };
		meshDesc.motionType = MotionType::Static;
		const BodyHandle meshBody{ Physics::CreateBody(meshDesc) };
		check("mesh: static body created", meshBody.IsValid());

		// DynamicのBodyには使えない(エラーログが1行出るのは正しい動き)
		BodyDesc dynamicMeshDesc{ meshDesc };
		dynamicMeshDesc.motionType = MotionType::Dynamic;
		check("mesh: dynamic body rejected", !Physics::CreateBody(dynamicMeshDesc).IsValid());

		// 面積が0の三角形(3点が一直線)が入っていたら登録できない(エラーログが1行出るのは正しい動き)
		const std::vector<Vector3> flatVertices{ { 0.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 2.0f, 0.0f, 0.0f } };
		const std::vector<std::uint32_t> flatIndices{ 0, 1, 2 };
		check("mesh: zero area rejected", !Physics::CreateTriangleMesh(flatVertices, flatIndices).IsValid());

		// 落ちる球(半径0.5 なので止まる高さは0.5 対角線から離れた位置へ落とす)
		BodyDesc sphereDesc{};
		sphereDesc.shapeData = Sphere{ Vector3::Zero, 0.5f };
		sphereDesc.position = { 3.0f, 2.0f, -3.0f };
		sphereDesc.motionType = MotionType::Dynamic;
		const BodyHandle sphere{ Physics::CreateBody(sphereDesc) };

		// 落ちるカプセル(軸の半分0.5 半径0.3 なので止まる高さは0.8)
		BodyDesc capsuleDesc{};
		capsuleDesc.shapeData = Capsule{ { 0.0f, -0.5f, 0.0f }, { 0.0f, 0.5f, 0.0f }, 0.3f };
		capsuleDesc.position = { 6.0f, 2.0f, -2.0f };
		capsuleDesc.motionType = MotionType::Dynamic;
		const BodyHandle capsule{ Physics::CreateBody(capsuleDesc) };

		// 落ちる箱(半分の大きさ0.5 なので止まる高さは0.5)
		BodyDesc boxDesc{};
		boxDesc.shapeData = Box{ Vector3::Zero, { 0.5f, 0.5f, 0.5f } };
		boxDesc.position = { 3.0f, 2.0f, -7.0f };
		boxDesc.motionType = MotionType::Dynamic;
		const BodyHandle box{ Physics::CreateBody(boxDesc) };

		for (int i{ 0 }; i < STEP_COUNT; i++) Physics::Step(Time::FixedDeltaTime());

		const BodyState sphereState{ Physics::GetState(sphere) };
		check("mesh: sphere rests on triangle", std::abs(sphereState.position.y - 0.5f) < POSITION_TOLERANCE);
		check("mesh: sphere stopped", std::abs(sphereState.velocity.y) < SPEED_TOLERANCE);

		const BodyState capsuleState{ Physics::GetState(capsule) };
		check("mesh: capsule rests on triangle", std::abs(capsuleState.position.y - 0.8f) < POSITION_TOLERANCE);
		check("mesh: capsule stopped", std::abs(capsuleState.velocity.y) < SPEED_TOLERANCE);

		const BodyState boxState{ Physics::GetState(box) };
		check("mesh: box rests on triangle", std::abs(boxState.position.y - 0.5f) < POSITION_TOLERANCE);
		check("mesh: box stopped", std::abs(boxState.velocity.y) < SPEED_TOLERANCE);

		// Bodyが使っている間は削除できない(エラーログが1行出るのは正しい動き) Bodyを消した後なら削除できる
		check("mesh: destroy refused while used", !Physics::DestroyTriangleMesh(mesh));
		Physics::DestroyBody(capsule);
		Physics::DestroyBody(box);
		Physics::DestroyBody(meshBody);
		Physics::DestroyBody(sphere);
		check("mesh: destroyed after body", Physics::DestroyTriangleMesh(mesh));
	}

	// 高さの格子 登録できること と 球・カプセル・箱が平らな格子の上で止まること と 格子の外では当たらないこと
	// この項目と期待値はAIが置いた(形の大きさから機械的に決まる確認だけ)
	{
		constexpr int STEP_COUNT{ 180 }; // 3秒分進める
		constexpr float POSITION_TOLERANCE{ 0.03f }; // 止まる高さの許す誤差
		constexpr float SPEED_TOLERANCE{ 0.05f }; // 止まったとみなす速さ

		// 点は3x3 升は一辺4 高さは全部0 の平らな格子(一辺8)
		const std::vector<float> heights(9, 0.0f);
		const HeightFieldHandle field{ Physics::CreateHeightField(3, 3, 4.0f, heights) };
		check("field: registered", field.IsValid());
		// 高さの数が合わない並びは登録できない(エラーログが1行出るのは正しい動き)
		check("field: wrong count rejected", !Physics::CreateHeightField(4, 3, 4.0f, heights).IsValid());

		BodyDesc fieldDesc{};
		fieldDesc.shapeData = HeightFieldShape{ field };
		fieldDesc.position = { 20.0f, 0.0f, 20.0f }; // 格子の角
		fieldDesc.motionType = MotionType::Static;
		const BodyHandle fieldBody{ Physics::CreateBody(fieldDesc) };
		check("field: static body created", fieldBody.IsValid());

		// 落ちる球(半径0.5 なので止まる高さは0.5 升の境目と対角線から離れた位置へ落とす)
		BodyDesc sphereDesc{};
		sphereDesc.shapeData = Sphere{ Vector3::Zero, 0.5f };
		sphereDesc.position = { 26.5f, 2.0f, 21.0f };
		sphereDesc.motionType = MotionType::Dynamic;
		const BodyHandle sphere{ Physics::CreateBody(sphereDesc) };

		// 落ちるカプセル(止まる高さは0.8)
		BodyDesc capsuleDesc{};
		capsuleDesc.shapeData = Capsule{ { 0.0f, -0.5f, 0.0f }, { 0.0f, 0.5f, 0.0f }, 0.3f };
		capsuleDesc.position = { 22.5f, 2.0f, 21.0f };
		capsuleDesc.motionType = MotionType::Dynamic;
		const BodyHandle capsule{ Physics::CreateBody(capsuleDesc) };

		// 落ちる箱(止まる高さは0.5)
		BodyDesc boxDesc{};
		boxDesc.shapeData = Box{ Vector3::Zero, { 0.5f, 0.5f, 0.5f } };
		boxDesc.position = { 26.5f, 2.0f, 25.0f };
		boxDesc.motionType = MotionType::Dynamic;
		const BodyHandle box{ Physics::CreateBody(boxDesc) };

		// 升の境目の真上へ落とす球(格子のローカルで x=4 の線の上 境目で落ちないことを見る)
		BodyDesc borderDesc{ sphereDesc };
		borderDesc.position = { 24.0f, 2.0f, 22.5f };
		const BodyHandle border{ Physics::CreateBody(borderDesc) };

		// 格子の外へ落とす球(受ける物が無いので落ち続けるはず)
		BodyDesc outsideDesc{ sphereDesc };
		outsideDesc.position = { 17.0f, 2.0f, 21.0f };
		const BodyHandle outside{ Physics::CreateBody(outsideDesc) };

		for (int i{ 0 }; i < STEP_COUNT; i++) Physics::Step(Time::FixedDeltaTime());

		const BodyState sphereState{ Physics::GetState(sphere) };
		check("field: sphere rests on field", std::abs(sphereState.position.y - 0.5f) < POSITION_TOLERANCE);
		check("field: sphere stopped", std::abs(sphereState.velocity.y) < SPEED_TOLERANCE);

		const BodyState capsuleState{ Physics::GetState(capsule) };
		check("field: capsule rests on field", std::abs(capsuleState.position.y - 0.8f) < POSITION_TOLERANCE);

		const BodyState boxState{ Physics::GetState(box) };
		check("field: box rests on field", std::abs(boxState.position.y - 0.5f) < POSITION_TOLERANCE);

		check("field: sphere stays on cell border", std::abs(Physics::GetPosition(border).y - 0.5f) < POSITION_TOLERANCE);
		check("field: no contact outside", Physics::GetPosition(outside).y < -1.0f);

		// Bodyが使っている間は削除できない(エラーログが1行出るのは正しい動き) Bodyを消した後なら削除できる
		check("field: destroy refused while used", !Physics::DestroyHeightField(field));
		Physics::DestroyBody(sphere);
		Physics::DestroyBody(capsule);
		Physics::DestroyBody(box);
		Physics::DestroyBody(border);
		Physics::DestroyBody(outside);
		Physics::DestroyBody(fieldBody);
		check("field: destroyed after body", Physics::DestroyHeightField(field));
	}

	// 広い高さの格子(点は129x129 升は一辺16 一辺2048)の上でも球が止まること と そのときのStepの時間
	// 時間は画面に出すだけで合否には使わない(基準を決めるのは本人)
	{
		constexpr int STEP_COUNT{ 180 }; // 3秒分進める
		constexpr float POSITION_TOLERANCE{ 0.03f }; // 止まる高さの許す誤差
		constexpr int LARGE_COUNT{ 129 }; // 一辺の点の数

		const std::vector<float> heights(static_cast<std::size_t>(LARGE_COUNT) * LARGE_COUNT, 0.0f);
		const HeightFieldHandle field{ Physics::CreateHeightField(LARGE_COUNT, LARGE_COUNT, 16.0f, heights) };
		check("large field: registered", field.IsValid());

		BodyDesc fieldDesc{};
		fieldDesc.shapeData = HeightFieldShape{ field };
		fieldDesc.position = { 1000.0f, 0.0f, 1000.0f }; // 格子の角
		fieldDesc.motionType = MotionType::Static;
		const BodyHandle fieldBody{ Physics::CreateBody(fieldDesc) };

		// 格子の中ほどへ落とす球(升の境目と対角線から離れた位置)
		BodyDesc sphereDesc{};
		sphereDesc.shapeData = Sphere{ Vector3::Zero, 0.5f };
		sphereDesc.position = { 2001.0f, 2.0f, 1500.0f };
		sphereDesc.motionType = MotionType::Dynamic;
		const BodyHandle sphere{ Physics::CreateBody(sphereDesc) };

		const auto startTime{ std::chrono::steady_clock::now() };
		for (int i{ 0 }; i < STEP_COUNT; i++) Physics::Step(Time::FixedDeltaTime());
		const std::chrono::duration<double, std::milli> elapsed{ std::chrono::steady_clock::now() - startTime };
		result.largeFieldStepMilliseconds = elapsed.count() / static_cast<double>(STEP_COUNT);

		check("large field: sphere rests", std::abs(Physics::GetPosition(sphere).y - 0.5f) < POSITION_TOLERANCE);

		Physics::DestroyBody(sphere);
		Physics::DestroyBody(fieldBody);
		check("large field: destroyed", Physics::DestroyHeightField(field));
	}

	// レイヤーであたり判定の相手を絞る(#162)
	// 項目は本人が決めた4つ : 外した組は接触の一覧に出ない / 片方だけ外しても出ない / 何も設定しない同士は今まで通り当たる / 三角形の集まりと高さの格子でも効く
	// 組み立てはAIが書いた 床の上へ球を落とし Stepごとの接触の数の最大と 最後の高さを見る(当たるなら止まる 当たらないならすり抜けて落ち続ける)
	{
		constexpr int STEP_COUNT{ 180 }; // 3秒分進める
		constexpr float POSITION_TOLERANCE{ 0.03f }; // 止まる高さの許す誤差
		constexpr float REST_HEIGHT{ 0.5f }; // 半径0.5の球が y=0 の面で止まる高さ
		constexpr float FALLEN_HEIGHT{ -1.0f }; // これより下ならすり抜けたとみなす
		constexpr std::uint32_t LAYER_GROUND{ 1u << 1 }; // 床に付けるレイヤー
		constexpr std::uint32_t LAYER_BALL{ 1u << 2 }; // 球に付けるレイヤー
		constexpr std::uint32_t MASK_ALL{ 0xFFFFFFFF }; // 全てのレイヤーを相手にする

		// 球を落とした結果
		struct DropOutcome
		{
			int maxContactCount{ 0 }; // Stepごとの接触の数の最大(一度も当たらなければ0)
			float finalHeight{ 0.0f }; // 最後の球の高さ
		};
		// 床を一つ作り その上へ球を一つ落として結果を返す(作ったBodyはここで消す)
		const auto dropSphere = [STEP_COUNT](const BodyDesc& _floorDesc, Vector3 _spherePosition, std::uint32_t _sphereLayer, std::uint32_t _sphereMask)
			{
				const BodyHandle floorBody{ Physics::CreateBody(_floorDesc) };

				BodyDesc sphereDesc{};
				sphereDesc.shapeData = Sphere{ Vector3::Zero, 0.5f };
				sphereDesc.position = _spherePosition;
				sphereDesc.motionType = MotionType::Dynamic;
				sphereDesc.layer = _sphereLayer;
				sphereDesc.collisionMask = _sphereMask;
				const BodyHandle sphere{ Physics::CreateBody(sphereDesc) };

				DropOutcome outcome{};
				for (int i{ 0 }; i < STEP_COUNT; i++)
				{
					Physics::Step(Time::FixedDeltaTime());
					outcome.maxContactCount = (std::max)(outcome.maxContactCount, static_cast<int>(Physics::GetContacts().size()));
				}
				outcome.finalHeight = Physics::GetPosition(sphere).y;

				Physics::DestroyBody(sphere);
				Physics::DestroyBody(floorBody);
				return outcome;
			};

		// 箱の床(上面は y=0)
		BodyDesc boxFloorDesc{};
		boxFloorDesc.shapeData = Box{ Vector3::Zero, { 10.0f, 0.5f, 10.0f } };
		boxFloorDesc.position = { 0.0f, -0.5f, 0.0f };
		boxFloorDesc.motionType = MotionType::Static;
		const Vector3 boxDropPosition{ 0.0f, 2.0f, 0.0f };

		// 何も設定しない同士は今まで通り当たる(layerもcollisionMaskも初期値のまま)
		{
			const BodyDesc defaultSphere{};
			const DropOutcome outcome{ dropSphere(boxFloorDesc, boxDropPosition, defaultSphere.layer, defaultSphere.collisionMask) };
			check("layer: default pair has contact", outcome.maxContactCount > 0);
			check("layer: default pair rests", std::abs(outcome.finalHeight - REST_HEIGHT) < POSITION_TOLERANCE);
		}

		// レイヤーを付けても 互いに相手を含んでいれば当たる
		{
			BodyDesc floorDesc{ boxFloorDesc };
			floorDesc.layer = LAYER_GROUND;
			floorDesc.collisionMask = LAYER_BALL;
			const DropOutcome outcome{ dropSphere(floorDesc, boxDropPosition, LAYER_BALL, LAYER_GROUND) };
			check("layer: matched pair has contact", outcome.maxContactCount > 0);
			check("layer: matched pair rests", std::abs(outcome.finalHeight - REST_HEIGHT) < POSITION_TOLERANCE);
		}

		// 両方が相手のレイヤーを外した組は接触の一覧に出ない
		{
			BodyDesc floorDesc{ boxFloorDesc };
			floorDesc.layer = LAYER_GROUND;
			floorDesc.collisionMask = MASK_ALL & ~LAYER_BALL;
			const DropOutcome outcome{ dropSphere(floorDesc, boxDropPosition, LAYER_BALL, MASK_ALL & ~LAYER_GROUND) };
			check("layer: both excluded has no contact", outcome.maxContactCount == 0);
			check("layer: both excluded falls through", outcome.finalHeight < FALLEN_HEIGHT);
		}

		// 球だけが床のレイヤーを外しても出ない(床は全てを相手にしている)
		{
			BodyDesc floorDesc{ boxFloorDesc };
			floorDesc.layer = LAYER_GROUND;
			floorDesc.collisionMask = MASK_ALL;
			const DropOutcome outcome{ dropSphere(floorDesc, boxDropPosition, LAYER_BALL, MASK_ALL & ~LAYER_GROUND) };
			check("layer: only sphere excludes has no contact", outcome.maxContactCount == 0);
			check("layer: only sphere excludes falls through", outcome.finalHeight < FALLEN_HEIGHT);
		}

		// 床だけが球のレイヤーを外しても出ない(球は全てを相手にしている)
		{
			BodyDesc floorDesc{ boxFloorDesc };
			floorDesc.layer = LAYER_GROUND;
			floorDesc.collisionMask = MASK_ALL & ~LAYER_BALL;
			const DropOutcome outcome{ dropSphere(floorDesc, boxDropPosition, LAYER_BALL, MASK_ALL) };
			check("layer: only floor excludes has no contact", outcome.maxContactCount == 0);
			check("layer: only floor excludes falls through", outcome.finalHeight < FALLEN_HEIGHT);
		}

		// 三角形の集まりでも効く(一辺20の平らな四角 面は y=0 対角線から離れた位置へ落とす)
		{
			const std::vector<Vector3> vertices{ { -10.0f, 0.0f, -10.0f }, { -10.0f, 0.0f, 10.0f }, { 10.0f, 0.0f, 10.0f }, { 10.0f, 0.0f, -10.0f } };
			const std::vector<std::uint32_t> indices{ 0, 1, 2,  0, 2, 3 };
			const TriangleMeshHandle mesh{ Physics::CreateTriangleMesh(vertices, indices) };
			BodyDesc meshDesc{};
			meshDesc.shapeData = TriangleMeshShape{ mesh };
			meshDesc.motionType = MotionType::Static;
			meshDesc.layer = LAYER_GROUND;
			const Vector3 meshDropPosition{ 3.0f, 2.0f, -3.0f };

			const DropOutcome matched{ dropSphere(meshDesc, meshDropPosition, LAYER_BALL, MASK_ALL) };
			check("layer: mesh matched has contact", matched.maxContactCount > 0);
			check("layer: mesh matched rests", std::abs(matched.finalHeight - REST_HEIGHT) < POSITION_TOLERANCE);

			const DropOutcome excluded{ dropSphere(meshDesc, meshDropPosition, LAYER_BALL, MASK_ALL & ~LAYER_GROUND) };
			check("layer: mesh excluded has no contact", excluded.maxContactCount == 0);
			check("layer: mesh excluded falls through", excluded.finalHeight < FALLEN_HEIGHT);

			check("layer: mesh destroyed", Physics::DestroyTriangleMesh(mesh));
		}

		// 高さの格子でも効く(点は3x3 升は一辺4 高さは全部0 升の境目と対角線から離れた位置へ落とす)
		{
			const std::vector<float> heights(9, 0.0f);
			const HeightFieldHandle field{ Physics::CreateHeightField(3, 3, 4.0f, heights) };
			BodyDesc fieldDesc{};
			fieldDesc.shapeData = HeightFieldShape{ field };
			fieldDesc.position = { 20.0f, 0.0f, 20.0f }; // 格子の角
			fieldDesc.motionType = MotionType::Static;
			fieldDesc.layer = LAYER_GROUND;
			const Vector3 fieldDropPosition{ 26.5f, 2.0f, 21.0f };

			const DropOutcome matched{ dropSphere(fieldDesc, fieldDropPosition, LAYER_BALL, MASK_ALL) };
			check("layer: field matched has contact", matched.maxContactCount > 0);
			check("layer: field matched rests", std::abs(matched.finalHeight - REST_HEIGHT) < POSITION_TOLERANCE);

			const DropOutcome excluded{ dropSphere(fieldDesc, fieldDropPosition, LAYER_BALL, MASK_ALL & ~LAYER_GROUND) };
			check("layer: field excluded has no contact", excluded.maxContactCount == 0);
			check("layer: field excluded falls through", excluded.finalHeight < FALLEN_HEIGHT);

			check("layer: field destroyed", Physics::DestroyHeightField(field));
		}
	}

	// Raycast 形ごとに距離と位置と法線が合うこと と 最大距離 無視するBody レイヤー 引数の誤りが効くこと
	// 項目と期待値は本人が決めた案のもの(数は形の大きさと置いた位置から決まる)
	{
		constexpr float TOLERANCE{ 0.001f }; // 距離と位置と法線の許す誤差
		constexpr float MAX_DISTANCE{ 10.0f }; // Rayの最大距離
		constexpr std::uint32_t LAYER_NEAR{ 1u << 1 }; // 手前の球だけに付けるレイヤー
		constexpr std::uint32_t MASK_ALL{ 0xFFFFFFFF };
		const Vector3 down{ 0.0f, -1.0f, 0.0f };
		const Vector3 forward{ 0.0f, 0.0f, 1.0f };
		// 2つのベクトルが許す誤差の中で同じか
		const auto isNear = [TOLERANCE](const Vector3& _a, const Vector3& _b) { return (_a - _b).Length() < TOLERANCE; };

		// 球(中心(40,0,0) 半径1)
		{
			BodyDesc desc{};
			desc.shapeData = Sphere{ Vector3::Zero, 1.0f };
			desc.position = { 40.0f, 0.0f, 0.0f };
			const BodyHandle body{ Physics::CreateBody(desc) };
			const Vector3 origin{ 40.0f, 5.0f, 0.0f };

			// 真上から下へ 距離は 5 - 半径1 = 4
			RaycastResult hit{};
			check("ray: sphere hit", Physics::Raycast(origin, down, MAX_DISTANCE, hit));
			check("ray: sphere body", hit.body == body);
			check("ray: sphere distance", std::abs(hit.distance - 4.0f) < TOLERANCE);
			check("ray: sphere position", isNear(hit.worldPosition, { 40.0f, 1.0f, 0.0f }));
			check("ray: sphere normal", isNear(hit.normal, { 0.0f, 1.0f, 0.0f }));

			// 最大距離ちょうどは当たり 少し短いと外れ
			check("ray: max distance exact hits", Physics::Raycast(origin, down, 4.0f, hit));
			check("ray: max distance short misses", !Physics::Raycast(origin, down, 3.99f, hit));

			// 始点が中なら距離0で法線は向きの逆
			RaycastResult insideHit{};
			check("ray: inside hit", Physics::Raycast({ 40.0f, 0.5f, 0.0f }, down, MAX_DISTANCE, insideHit));
			check("ray: inside distance zero", insideHit.distance == 0.0f);
			check("ray: inside normal", isNear(insideHit.normal, { 0.0f, 1.0f, 0.0f }));

			// 長さが1でない向きを渡しても中で単位化されて同じ距離になる
			RaycastResult scaledHit{};
			check("ray: long direction hit", Physics::Raycast(origin, { 0.0f, -2.0f, 0.0f }, MAX_DISTANCE, scaledHit));
			check("ray: long direction distance", std::abs(scaledHit.distance - 4.0f) < TOLERANCE);

			check("ray: sphere destroyed", Physics::DestroyBody(body));
		}

		// 箱(中心(44,0,0) 半分の大きさ(2,1,1)) 回転なしは距離4 Y軸に90度回すと長い辺がZを向くので距離3
		{
			BodyDesc desc{};
			desc.shapeData = Box{ Vector3::Zero, { 2.0f, 1.0f, 1.0f } };
			desc.position = { 44.0f, 0.0f, 0.0f };
			const Vector3 origin{ 44.0f, 0.0f, -5.0f };

			const BodyHandle body{ Physics::CreateBody(desc) };
			RaycastResult hit{};
			check("ray: box hit", Physics::Raycast(origin, forward, MAX_DISTANCE, hit));
			check("ray: box distance", std::abs(hit.distance - 4.0f) < TOLERANCE);
			check("ray: box normal", isNear(hit.normal, { 0.0f, 0.0f, -1.0f }));
			check("ray: box destroyed", Physics::DestroyBody(body));

			desc.rotation = Quaternion::FromEuler(0.0f, 90.0f * Math::DEG_TO_RAD, 0.0f);
			const BodyHandle rotatedBody{ Physics::CreateBody(desc) };
			RaycastResult rotatedHit{};
			check("ray: rotated box hit", Physics::Raycast(origin, forward, MAX_DISTANCE, rotatedHit));
			check("ray: rotated box distance", std::abs(rotatedHit.distance - 3.0f) < TOLERANCE);
			check("ray: rotated box position", isNear(rotatedHit.worldPosition, { 44.0f, 0.0f, -2.0f }));
			check("ray: rotated box destroyed", Physics::DestroyBody(rotatedBody));
		}

		// カプセル(軸は(48,-1,0)から(48,1,0) 半径0.5) 側面は距離 3 - 0.5 = 2.5 端の球は距離 5 - 1.5 = 3.5
		{
			BodyDesc desc{};
			desc.shapeData = Capsule{ { 0.0f, -1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, 0.5f };
			desc.position = { 48.0f, 0.0f, 0.0f };
			const BodyHandle body{ Physics::CreateBody(desc) };

			RaycastResult sideHit{};
			check("ray: capsule side hit", Physics::Raycast({ 45.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, MAX_DISTANCE, sideHit));
			check("ray: capsule side distance", std::abs(sideHit.distance - 2.5f) < TOLERANCE);
			check("ray: capsule side normal", isNear(sideHit.normal, { -1.0f, 0.0f, 0.0f }));

			RaycastResult endHit{};
			check("ray: capsule end hit", Physics::Raycast({ 48.0f, 5.0f, 0.0f }, down, MAX_DISTANCE, endHit));
			check("ray: capsule end distance", std::abs(endHit.distance - 3.5f) < TOLERANCE);
			check("ray: capsule end normal", isNear(endHit.normal, { 0.0f, 1.0f, 0.0f }));

			check("ray: capsule destroyed", Physics::DestroyBody(body));
		}

		// 三角形の集まり(一辺2の平らな四角を三角形2枚で 位置(52,0,0) 面は y=0)
		{
			const std::vector<Vector3> vertices{ { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 2.0f }, { 2.0f, 0.0f, 2.0f }, { 2.0f, 0.0f, 0.0f } };
			const std::vector<std::uint32_t> indices{ 0, 1, 2,  0, 2, 3 };
			const TriangleMeshHandle mesh{ Physics::CreateTriangleMesh(vertices, indices) };
			BodyDesc desc{};
			desc.shapeData = TriangleMeshShape{ mesh };
			desc.position = { 52.0f, 0.0f, 0.0f };
			const BodyHandle body{ Physics::CreateBody(desc) };

			RaycastResult hit{};
			check("ray: mesh hit", Physics::Raycast({ 52.5f, 5.0f, 1.5f }, down, MAX_DISTANCE, hit));
			check("ray: mesh distance", std::abs(hit.distance - 5.0f) < TOLERANCE);
			check("ray: mesh position", isNear(hit.worldPosition, { 52.5f, 0.0f, 1.5f }));
			check("ray: mesh normal", isNear(hit.normal, { 0.0f, 1.0f, 0.0f }));
			check("ray: mesh body destroyed", Physics::DestroyBody(body));

			// 案に無い追加 Bodyを Y軸に180度回すと四角は反対側(xは50から52 zは-2から0)へ移る Rayをローカルへ移す所の確認
			desc.rotation = Quaternion::FromEuler(0.0f, 180.0f * Math::DEG_TO_RAD, 0.0f);
			const BodyHandle rotatedBody{ Physics::CreateBody(desc) };
			RaycastResult rotatedHit{};
			check("ray: rotated mesh hit", Physics::Raycast({ 51.0f, 5.0f, -1.0f }, down, MAX_DISTANCE, rotatedHit));
			check("ray: rotated mesh distance", std::abs(rotatedHit.distance - 5.0f) < TOLERANCE);
			check("ray: rotated mesh old place misses", !Physics::Raycast({ 52.5f, 5.0f, 1.5f }, down, MAX_DISTANCE, rotatedHit));
			check("ray: rotated mesh body destroyed", Physics::DestroyBody(rotatedBody));

			check("ray: mesh destroyed", Physics::DestroyTriangleMesh(mesh));
		}

		// 高さの格子 平ら(点は3x3 升は一辺4 高さは全部0 位置(20,0,20))
		{
			const std::vector<float> heights(9, 0.0f);
			const HeightFieldHandle field{ Physics::CreateHeightField(3, 3, 4.0f, heights) };
			BodyDesc desc{};
			desc.shapeData = HeightFieldShape{ field };
			desc.position = { 20.0f, 0.0f, 20.0f }; // 格子の角
			const BodyHandle body{ Physics::CreateBody(desc) };

			RaycastResult hit{};
			check("ray: field hit", Physics::Raycast({ 26.5f, 5.0f, 21.0f }, down, MAX_DISTANCE, hit));
			check("ray: field distance", std::abs(hit.distance - 5.0f) < TOLERANCE);
			check("ray: field normal", isNear(hit.normal, { 0.0f, 1.0f, 0.0f }));

			// 升の交点の真上(升の境目と対角線の上)でも取りこぼさない
			RaycastResult gridPointHit{};
			check("ray: field grid point hit", Physics::Raycast({ 24.0f, 5.0f, 24.0f }, down, MAX_DISTANCE, gridPointHit));
			check("ray: field grid point distance", std::abs(gridPointHit.distance - 5.0f) < TOLERANCE);

			// 格子の外は当たらない
			check("ray: field outside misses", !Physics::Raycast({ 19.0f, 5.0f, 21.0f }, down, MAX_DISTANCE, hit));

			check("ray: field body destroyed", Physics::DestroyBody(body));
			check("ray: field destroyed", Physics::DestroyHeightField(field));
		}

		// 高さの格子 坂(点は2x2 升は一辺2 xが0の側は高さ0 xが2の側は高さ1 位置(56,0,0))
		// 升の真ん中は高さ0.5なので距離は 5 - 0.5 = 4.5 法線は坂に直角で (-1, 2, 0) を長さ1にした向き
		{
			const std::vector<float> heights{ 0.0f, 1.0f, 0.0f, 1.0f };
			const HeightFieldHandle field{ Physics::CreateHeightField(2, 2, 2.0f, heights) };
			BodyDesc desc{};
			desc.shapeData = HeightFieldShape{ field };
			desc.position = { 56.0f, 0.0f, 0.0f }; // 格子の角
			const BodyHandle body{ Physics::CreateBody(desc) };

			RaycastResult hit{};
			check("ray: slope hit", Physics::Raycast({ 57.0f, 5.0f, 1.0f }, down, MAX_DISTANCE, hit));
			check("ray: slope distance", std::abs(hit.distance - 4.5f) < TOLERANCE);
			check("ray: slope position", isNear(hit.worldPosition, { 57.0f, 0.5f, 1.0f }));
			check("ray: slope normal", isNear(hit.normal, { -0.4472136f, 0.8944272f, 0.0f }));

			check("ray: slope body destroyed", Physics::DestroyBody(body));
			check("ray: slope destroyed", Physics::DestroyHeightField(field));
		}

		// 一番近い1つを返すこと と 無視するBody と レイヤー(球2つ 中心(40,0,10)と(40,0,14) 半径1)
		{
			BodyDesc nearDesc{};
			nearDesc.shapeData = Sphere{ Vector3::Zero, 1.0f };
			nearDesc.position = { 40.0f, 0.0f, 10.0f };
			nearDesc.layer = LAYER_NEAR;
			const BodyHandle nearBody{ Physics::CreateBody(nearDesc) };

			BodyDesc farDesc{};
			farDesc.shapeData = Sphere{ Vector3::Zero, 1.0f };
			farDesc.position = { 40.0f, 0.0f, 14.0f };
			const BodyHandle farBody{ Physics::CreateBody(farDesc) };

			const Vector3 origin{ 40.0f, 0.0f, 5.0f };

			// 手前の球に当たる 距離は 5 - 1 = 4
			RaycastResult hit{};
			check("ray: nearest hit", Physics::Raycast(origin, forward, MAX_DISTANCE, hit));
			check("ray: nearest body", hit.body == nearBody);
			check("ray: nearest distance", std::abs(hit.distance - 4.0f) < TOLERANCE);

			// 手前を無視すると奥の球に当たる 距離は 9 - 1 = 8
			RaycastResult ignoredHit{};
			check("ray: ignore hit", Physics::Raycast(origin, forward, MAX_DISTANCE, ignoredHit, MASK_ALL, nearBody));
			check("ray: ignore body", ignoredHit.body == farBody);
			check("ray: ignore distance", std::abs(ignoredHit.distance - 8.0f) < TOLERANCE);

			// 手前のレイヤーを外しても奥の球に当たる
			RaycastResult maskedHit{};
			check("ray: mask hit", Physics::Raycast(origin, forward, MAX_DISTANCE, maskedHit, MASK_ALL & ~LAYER_NEAR));
			check("ray: mask body", maskedHit.body == farBody);
			check("ray: mask distance", std::abs(maskedHit.distance - 8.0f) < TOLERANCE);

			// 引数の誤りは断る(エラーログが1行ずつ出るのは正しい動き)
			check("ray: zero max distance rejected", !Physics::Raycast(origin, forward, 0.0f, hit));
			check("ray: zero direction rejected", !Physics::Raycast(origin, Vector3::Zero, MAX_DISTANCE, hit));

			check("ray: near destroyed", Physics::DestroyBody(nearBody));
			check("ray: far destroyed", Physics::DestroyBody(farBody));
		}
	}

	// Overlap 5つの形の相手との重なり 複数を全部返すこと レイヤーと無視するBodyが効くこと
	// 項目はIssue166の完了条件3つ(数は形の大きさと置いた位置から決まる)
	{
		constexpr std::uint32_t LAYER_NEAR{ 1u << 1 }; // 片方の球だけに付けるレイヤー
		constexpr std::uint32_t MASK_ALL{ 0xFFFFFFFF };
		// 結果の中にそのBodyが入っているか
		const auto contains = [](const OverlapResult& _overlap, BodyHandle _body)
			{
				for (int i = 0; i < _overlap.bodyCount; i++)
				{
					if (_overlap.bodies[i] == _body) return true;
				}
				return false;
			};

		// 条件1 球(中心(80,0,0) 半径1)
		{
			BodyDesc desc{};
			desc.shapeData = Sphere{ Vector3::Zero, 1.0f };
			desc.position = { 80.0f, 0.0f, 0.0f };
			const BodyHandle body{ Physics::CreateBody(desc) };

			// 中心の間は1.5 半径の和は2 なので重なる
			OverlapResult overlap{};
			check("overlap: sphere hit", Physics::Overlap(Sphere{ { 81.5f, 0.0f, 0.0f }, 1.0f }, overlap));
			check("overlap: sphere count", overlap.bodyCount == 1);
			check("overlap: sphere body", contains(overlap, body));

			// 中心の間は3 半径の和は1.9 なので重ならない 前の結果の数は残らない
			check("overlap: sphere miss", !Physics::Overlap(Sphere{ { 83.0f, 0.0f, 0.0f }, 0.9f }, overlap));
			check("overlap: sphere miss count zero", overlap.bodyCount == 0);

			check("overlap: sphere destroyed", Physics::DestroyBody(body));
		}

		// 条件1 箱(中心(80,0,0) 半分の大きさ(2,1,1)) 球は中心(80,0,2.5) 半径0.6
		// 回転なしはZへ1までなので隙間1.5で外れ Y軸に90度回すとZへ2まで伸びるので隙間0.5で重なる
		{
			BodyDesc desc{};
			desc.shapeData = Box{ Vector3::Zero, { 2.0f, 1.0f, 1.0f } };
			desc.position = { 80.0f, 0.0f, 0.0f };
			const Sphere query{ { 80.0f, 0.0f, 2.5f }, 0.6f };
			OverlapResult overlap{};

			const BodyHandle body{ Physics::CreateBody(desc) };
			check("overlap: box miss", !Physics::Overlap(query, overlap));
			check("overlap: box destroyed", Physics::DestroyBody(body));

			desc.rotation = Quaternion::FromEuler(0.0f, 90.0f * Math::DEG_TO_RAD, 0.0f);
			const BodyHandle rotatedBody{ Physics::CreateBody(desc) };
			check("overlap: rotated box hit", Physics::Overlap(query, overlap));
			check("overlap: rotated box body", contains(overlap, rotatedBody));
			check("overlap: rotated box destroyed", Physics::DestroyBody(rotatedBody));
		}

		// 条件1 カプセル(軸は(80,-1,0)から(80,1,0) 半径0.5) 調べる側は箱とカプセル
		{
			BodyDesc desc{};
			desc.shapeData = Capsule{ { 0.0f, -1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, 0.5f };
			desc.position = { 80.0f, 0.0f, 0.0f };
			const BodyHandle body{ Physics::CreateBody(desc) };
			OverlapResult overlap{};

			// 箱の左の面は 81 - 0.6 = 80.4 カプセルの右の端は80.5 なので0.1重なる
			check("overlap: capsule box hit", Physics::Overlap(Box{ { 81.0f, 0.0f, 0.0f }, { 0.6f, 0.5f, 0.5f } }, overlap));
			check("overlap: capsule box body", contains(overlap, body));
			// 箱の左の面は 81.2 - 0.6 = 80.6 なので0.1離れる
			check("overlap: capsule box miss", !Physics::Overlap(Box{ { 81.2f, 0.0f, 0.0f }, { 0.6f, 0.5f, 0.5f } }, overlap));
			// 軸の間は0.8 半径の和は1 なので重なる
			check("overlap: capsule capsule hit", Physics::Overlap(Capsule{ { 80.8f, -1.0f, 0.0f }, { 80.8f, 1.0f, 0.0f }, 0.5f }, overlap));

			check("overlap: capsule destroyed", Physics::DestroyBody(body));
		}

		// 条件1 三角形の集まり(一辺2の平らな四角を三角形2枚で 位置(80,0,0) 面は y=0)
		{
			const std::vector<Vector3> vertices{ { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 2.0f }, { 2.0f, 0.0f, 2.0f }, { 2.0f, 0.0f, 0.0f } };
			const std::vector<std::uint32_t> indices{ 0, 1, 2,  0, 2, 3 };
			const TriangleMeshHandle mesh{ Physics::CreateTriangleMesh(vertices, indices) };
			BodyDesc desc{};
			desc.shapeData = TriangleMeshShape{ mesh };
			desc.position = { 80.0f, 0.0f, 0.0f };
			const BodyHandle body{ Physics::CreateBody(desc) };
			OverlapResult overlap{};

			// 面からの高さ0.5 半径1 なので重なる
			check("overlap: mesh hit", Physics::Overlap(Sphere{ { 81.0f, 0.5f, 1.0f }, 1.0f }, overlap));
			check("overlap: mesh body", contains(overlap, body));
			// 面からの高さ2 半径1 なので重ならない
			check("overlap: mesh above misses", !Physics::Overlap(Sphere{ { 81.0f, 2.0f, 1.0f }, 1.0f }, overlap));
			// 四角の端は x=82 そこから3離れているので重ならない
			check("overlap: mesh outside misses", !Physics::Overlap(Sphere{ { 85.0f, 0.5f, 1.0f }, 1.0f }, overlap));

			check("overlap: mesh body destroyed", Physics::DestroyBody(body));
			check("overlap: mesh destroyed", Physics::DestroyTriangleMesh(mesh));
		}

		// 条件1 高さの格子 平ら(点は3x3 升は一辺4 高さは全部0 位置(80,0,10) xは80から88 zは10から18)
		{
			const std::vector<float> heights(9, 0.0f);
			const HeightFieldHandle field{ Physics::CreateHeightField(3, 3, 4.0f, heights) };
			BodyDesc desc{};
			desc.shapeData = HeightFieldShape{ field };
			desc.position = { 80.0f, 0.0f, 10.0f }; // 格子の角
			const BodyHandle body{ Physics::CreateBody(desc) };
			OverlapResult overlap{};

			// 面からの高さ0.5 半径1 なので重なる
			check("overlap: field hit", Physics::Overlap(Sphere{ { 86.5f, 0.5f, 11.0f }, 1.0f }, overlap));
			check("overlap: field body", contains(overlap, body));
			// 升の交点の真上でも取りこぼさない
			check("overlap: field grid point hit", Physics::Overlap(Sphere{ { 84.0f, 0.5f, 14.0f }, 1.0f }, overlap));
			// 箱の底は 0.3 - 0.5 = -0.2 で面より下なので重なる
			check("overlap: field box hit", Physics::Overlap(Box{ { 82.0f, 0.3f, 12.0f }, { 0.5f, 0.5f, 0.5f } }, overlap));
			// 面からの高さ3 半径1 なので重ならない
			check("overlap: field above misses", !Physics::Overlap(Sphere{ { 86.5f, 3.0f, 11.0f }, 1.0f }, overlap));
			// 格子の端は x=80 そこから2離れているので重ならない
			check("overlap: field outside misses", !Physics::Overlap(Sphere{ { 78.0f, 0.5f, 11.0f }, 1.0f }, overlap));

			check("overlap: field body destroyed", Physics::DestroyBody(body));
			check("overlap: field destroyed", Physics::DestroyHeightField(field));
		}

		// 条件2 球3つ(中心(80,0,30) (81,0,30) (90,0,30) 半径1) 調べる球は中心(80.5,0,30) 半径1
		// 手前の2つとは中心の間が0.5で重なり 3つ目とは9.5で重ならない
		{
			BodyDesc desc{};
			desc.shapeData = Sphere{ Vector3::Zero, 1.0f };
			desc.position = { 80.0f, 0.0f, 30.0f };
			const BodyHandle bodyA{ Physics::CreateBody(desc) };
			desc.position = { 81.0f, 0.0f, 30.0f };
			const BodyHandle bodyB{ Physics::CreateBody(desc) };
			desc.position = { 90.0f, 0.0f, 30.0f };
			const BodyHandle bodyC{ Physics::CreateBody(desc) };

			OverlapResult overlap{};
			check("overlap: multiple hit", Physics::Overlap(Sphere{ { 80.5f, 0.0f, 30.0f }, 1.0f }, overlap));
			check("overlap: multiple count", overlap.bodyCount == 2);
			check("overlap: multiple has A", contains(overlap, bodyA));
			check("overlap: multiple has B", contains(overlap, bodyB));
			check("overlap: multiple no C", !contains(overlap, bodyC));

			check("overlap: A destroyed", Physics::DestroyBody(bodyA));
			check("overlap: B destroyed", Physics::DestroyBody(bodyB));
			check("overlap: C destroyed", Physics::DestroyBody(bodyC));
		}

		// 案に無い追加 上限より1つ多く重ねると 上限の数で止まり trueを返す
		{
			BodyDesc desc{};
			desc.shapeData = Sphere{ Vector3::Zero, 0.5f };
			desc.position = { 80.0f, 0.0f, 40.0f };
			std::vector<BodyHandle> bodies{};
			for (int i = 0; i < MAX_OVERLAP_RESULT_COUNT + 1; i++)
			{
				bodies.push_back(Physics::CreateBody(desc));
			}

			OverlapResult overlap{};
			check("overlap: full hit", Physics::Overlap(Sphere{ { 80.0f, 0.0f, 40.0f }, 0.5f }, overlap));
			check("overlap: full count is max", overlap.bodyCount == MAX_OVERLAP_RESULT_COUNT);

			bool isAllDestroyed{ true };
			for (const BodyHandle& body : bodies)
			{
				if (!Physics::DestroyBody(body)) isAllDestroyed = false;
			}
			check("overlap: full destroyed", isAllDestroyed);
		}

		// 条件3 無視するBody と レイヤー(球2つ 中心(80,0,50)と(81,0,50) 半径1 手前だけLAYER_NEAR)
		{
			BodyDesc nearDesc{};
			nearDesc.shapeData = Sphere{ Vector3::Zero, 1.0f };
			nearDesc.position = { 80.0f, 0.0f, 50.0f };
			nearDesc.layer = LAYER_NEAR;
			const BodyHandle nearBody{ Physics::CreateBody(nearDesc) };

			BodyDesc farDesc{};
			farDesc.shapeData = Sphere{ Vector3::Zero, 1.0f };
			farDesc.position = { 81.0f, 0.0f, 50.0f };
			const BodyHandle farBody{ Physics::CreateBody(farDesc) };

			const Sphere query{ { 80.5f, 0.0f, 50.0f }, 1.0f };

			// 何も絞らなければ2つ
			OverlapResult overlap{};
			check("overlap: both hit", Physics::Overlap(query, overlap));
			check("overlap: both count", overlap.bodyCount == 2);

			// 手前を無視すると奥だけ
			OverlapResult ignored{};
			check("overlap: ignore hit", Physics::Overlap(query, ignored, MASK_ALL, nearBody));
			check("overlap: ignore count", ignored.bodyCount == 1);
			check("overlap: ignore has far", contains(ignored, farBody));
			check("overlap: ignore no near", !contains(ignored, nearBody));

			// 手前のレイヤーを外すと奥だけ
			OverlapResult masked{};
			check("overlap: mask hit", Physics::Overlap(query, masked, MASK_ALL & ~LAYER_NEAR));
			check("overlap: mask count", masked.bodyCount == 1);
			check("overlap: mask has far", contains(masked, farBody));

			// 手前のレイヤーだけにすると手前だけ
			OverlapResult nearOnly{};
			check("overlap: near only hit", Physics::Overlap(query, nearOnly, LAYER_NEAR));
			check("overlap: near only count", nearOnly.bodyCount == 1);
			check("overlap: near only has near", contains(nearOnly, nearBody));

			// 不正な形は断る(エラーログが1行出るのは正しい動き)
			check("overlap: negative radius rejected", !Physics::Overlap(Sphere{ { 80.5f, 0.0f, 50.0f }, -1.0f }, overlap));
			check("overlap: rejected count zero", overlap.bodyCount == 0);

			check("overlap: near destroyed", Physics::DestroyBody(nearBody));
			check("overlap: far destroyed", Physics::DestroyBody(farBody));
		}
	}

	// Sweep 動かした球とカプセルが最初に触れる相手と距離(数は形の大きさと置いた位置から決まる)
	{
		constexpr std::uint32_t LAYER_NEAR{ 1u << 1 }; // 手前の球だけに付けるレイヤー
		constexpr std::uint32_t MASK_ALL{ 0xFFFFFFFF };
		constexpr float TOLERANCE{ 0.002f }; // 触れたとみなす隙間(0.0001)と原点から遠い位置での誤差を見込む
		const auto isNear = [TOLERANCE](const Vector3& _a, const Vector3& _b) { return (_a - _b).Length() < TOLERANCE; };

		// 項目1 球から球(動く球 中心(80,0,60) 半径0.5 +Xへ  相手 中心(83,0,60) 半径0.5)
		{
			BodyDesc desc{};
			desc.shapeData = Sphere{ Vector3::Zero, 0.5f };
			desc.position = { 83.0f, 0.0f, 60.0f };
			const BodyHandle body{ Physics::CreateBody(desc) };

			// 中心同士の距離3から半径の合計1を引いた2だけ進んで触れる 点は相手の表面で動く球の側
			RaycastResult hit{};
			check("sweep: sphere hit", Physics::Sweep(Sphere{ { 80.0f, 0.0f, 60.0f }, 0.5f }, { 1.0f, 0.0f, 0.0f }, 10.0f, hit));
			check("sweep: sphere body", hit.body == body);
			check("sweep: sphere distance", std::abs(hit.distance - 2.0f) < TOLERANCE);
			check("sweep: sphere normal", isNear(hit.normal, { -1.0f, 0.0f, 0.0f }));
			check("sweep: sphere point", isNear(hit.worldPosition, { 82.5f, 0.0f, 60.0f }));

			check("sweep: sphere destroyed", Physics::DestroyBody(body));
		}

		// 項目2 床に触れたまま真横へ動かすと外れ(床 上の面 y=0  カプセル 下の端点の高さ0.4 半径0.4)
		{
			BodyDesc desc{};
			desc.shapeData = Box{ Vector3::Zero, { 5.0f, 0.5f, 5.0f } };
			desc.position = { 80.0f, -0.5f, 80.0f };
			desc.motionType = MotionType::Static;
			const BodyHandle body{ Physics::CreateBody(desc) };

			const Capsule capsule{ { 80.0f, 0.4f, 80.0f }, { 80.0f, 1.4f, 80.0f }, 0.4f };
			RaycastResult hit{};
			check("sweep: touching and parallel misses", !Physics::Sweep(capsule, { 1.0f, 0.0f, 0.0f }, 3.0f, hit));

			check("sweep: floor destroyed", Physics::DestroyBody(body));
		}

		// 項目3と4 手前と奥に球を2つ並べる(中心(83,0,95)と(86,0,95) 半径0.5 手前だけLAYER_NEAR  動く球 中心(80,0,95) 半径0.5 +Xへ)
		{
			// 作った順で決まっていない事を見るために奥を先に作る
			BodyDesc farDesc{};
			farDesc.shapeData = Sphere{ Vector3::Zero, 0.5f };
			farDesc.position = { 86.0f, 0.0f, 95.0f };
			const BodyHandle farBody{ Physics::CreateBody(farDesc) };

			BodyDesc nearDesc{};
			nearDesc.shapeData = Sphere{ Vector3::Zero, 0.5f };
			nearDesc.position = { 83.0f, 0.0f, 95.0f };
			nearDesc.layer = LAYER_NEAR;
			const BodyHandle nearBody{ Physics::CreateBody(nearDesc) };

			const Sphere moving{ { 80.0f, 0.0f, 95.0f }, 0.5f };
			const Vector3 direction{ 1.0f, 0.0f, 0.0f };

			// 何も絞らなければ手前(距離 3 - 1 = 2)
			RaycastResult nearest{};
			check("sweep: nearest hit", Physics::Sweep(moving, direction, 20.0f, nearest));
			check("sweep: nearest is near", nearest.body == nearBody);
			check("sweep: nearest distance", std::abs(nearest.distance - 2.0f) < TOLERANCE);

			// 手前を無視すると奥(距離 6 - 1 = 5)
			RaycastResult ignored{};
			check("sweep: ignore hit", Physics::Sweep(moving, direction, 20.0f, ignored, MASK_ALL, nearBody));
			check("sweep: ignore is far", ignored.body == farBody);
			check("sweep: ignore distance", std::abs(ignored.distance - 5.0f) < TOLERANCE);

			// 手前のレイヤーを外すと奥
			RaycastResult masked{};
			check("sweep: mask hit", Physics::Sweep(moving, direction, 20.0f, masked, MASK_ALL & ~LAYER_NEAR));
			check("sweep: mask is far", masked.body == farBody);

			check("sweep: near destroyed", Physics::DestroyBody(nearBody));
			check("sweep: far destroyed", Physics::DestroyBody(farBody));
		}
	}

	// 絞り込みを通したRaycastとOverlapとSweep 木が古いままだと落とす場面を確かめる(数は形の大きさと置いた位置から決まる 組み立てはAIが書いた)
	{
		constexpr float TOLERANCE{ 0.002f }; // 触れたとみなす隙間(0.0001)と原点から遠い位置での誤差を見込む
		const Vector3 down{ 0.0f, -1.0f, 0.0f };
		const Vector3 right{ 1.0f, 0.0f, 0.0f };

		// 項目1 動かないBodyを作った直後(Stepを挟まない)でも3つとも当たる(球 中心(300,0,300) 半径0.5)
		{
			BodyDesc desc{};
			desc.shapeData = Sphere{ Vector3::Zero, 0.5f };
			desc.position = { 300.0f, 0.0f, 300.0f };
			const BodyHandle body{ Physics::CreateBody(desc) };

			// 真上5から下へ 中心までの距離5から半径0.5を引いた4.5で当たる
			RaycastResult ray{};
			check("query created: raycast hit", Physics::Raycast({ 300.0f, 5.0f, 300.0f }, down, 10.0f, ray));
			check("query created: raycast body", ray.body == body);
			check("query created: raycast distance", std::abs(ray.distance - 4.5f) < TOLERANCE);

			// 中心が1離れた半径1の球は重なる
			OverlapResult overlap{};
			check("query created: overlap hit", Physics::Overlap(Sphere{ { 301.0f, 0.0f, 300.0f }, 1.0f }, overlap));
			check("query created: overlap count", overlap.bodyCount == 1);
			check("query created: overlap body", overlap.bodies[0] == body);

			// 中心(297,0,300) 半径0.5の球を+Xへ 中心同士の距離3から半径の合計1を引いた2で当たる
			RaycastResult sweep{};
			check("query created: sweep hit", Physics::Sweep(Sphere{ { 297.0f, 0.0f, 300.0f }, 0.5f }, right, 10.0f, sweep));
			check("query created: sweep body", sweep.body == body);
			check("query created: sweep distance", std::abs(sweep.distance - 2.0f) < TOLERANCE);

			// 項目2 動かないBodyをSetPositionで動かした直後(Stepを挟まない) 元の位置は外れて新しい位置(300,0,320)で当たる
			check("query static moved: set position", Physics::SetPosition(body, { 300.0f, 0.0f, 320.0f }));
			check("query static moved: raycast misses old", !Physics::Raycast({ 300.0f, 5.0f, 300.0f }, down, 10.0f, ray));
			check("query static moved: raycast hits new", Physics::Raycast({ 300.0f, 5.0f, 320.0f }, down, 10.0f, ray) && ray.body == body);
			check("query static moved: overlap misses old", !Physics::Overlap(Sphere{ { 301.0f, 0.0f, 300.0f }, 1.0f }, overlap));
			check("query static moved: overlap hits new", Physics::Overlap(Sphere{ { 301.0f, 0.0f, 320.0f }, 1.0f }, overlap) && overlap.bodies[0] == body);
			check("query static moved: sweep misses old", !Physics::Sweep(Sphere{ { 297.0f, 0.0f, 300.0f }, 0.5f }, right, 10.0f, sweep));
			check("query static moved: sweep hits new", Physics::Sweep(Sphere{ { 297.0f, 0.0f, 320.0f }, 0.5f }, right, 10.0f, sweep) && sweep.body == body);

			// 項目3 消した直後(Stepを挟まない)は外れる
			check("query destroyed: destroyed", Physics::DestroyBody(body));
			check("query destroyed: raycast misses", !Physics::Raycast({ 300.0f, 5.0f, 320.0f }, down, 10.0f, ray));
			check("query destroyed: overlap misses", !Physics::Overlap(Sphere{ { 301.0f, 0.0f, 320.0f }, 1.0f }, overlap));
			check("query destroyed: sweep misses", !Physics::Sweep(Sphere{ { 297.0f, 0.0f, 320.0f }, 0.5f }, right, 10.0f, sweep));
		}

		// 項目4と5 動かせるBody(Kinematic 球 中心(300,0,340) 半径0.5 +Xへ速度)
		{
			constexpr int STEP_COUNT{ 10 };
			constexpr float MOVE_DISTANCE{ 20.0f }; // STEP_COUNT回のStepで進む距離
			BodyDesc desc{};
			desc.shapeData = Sphere{ Vector3::Zero, 0.5f };
			desc.position = { 300.0f, 0.0f, 340.0f };
			desc.motionType = MotionType::Kinematic;
			desc.velocity = { MOVE_DISTANCE / (Time::FixedDeltaTime() * static_cast<float>(STEP_COUNT)), 0.0f, 0.0f };
			const BodyHandle body{ Physics::CreateBody(desc) };

			// 作った直後(Stepを挟まない)は元の位置で当たる
			RaycastResult ray{};
			check("query moving created: raycast hit", Physics::Raycast({ 300.0f, 5.0f, 340.0f }, down, 10.0f, ray) && ray.body == body);

			// 項目4 Stepで進んだ直後 元の位置は外れて進んだ先(320,0,340)で当たる(木はStepの中で位置を進める前に作られる)
			for (int i{ 0 }; i < STEP_COUNT; i++) Physics::Step(Time::FixedDeltaTime());
			OverlapResult overlap{};
			RaycastResult sweep{};
			check("query moving stepped: raycast misses old", !Physics::Raycast({ 300.0f, 5.0f, 340.0f }, down, 10.0f, ray));
			check("query moving stepped: raycast hits new", Physics::Raycast({ 320.0f, 5.0f, 340.0f }, down, 10.0f, ray) && ray.body == body);
			check("query moving stepped: raycast distance", std::abs(ray.distance - 4.5f) < TOLERANCE);
			check("query moving stepped: overlap misses old", !Physics::Overlap(Sphere{ { 300.0f, 0.0f, 340.0f }, 1.0f }, overlap));
			check("query moving stepped: overlap hits new", Physics::Overlap(Sphere{ { 320.0f, 0.0f, 340.0f }, 1.0f }, overlap) && overlap.bodies[0] == body);
			check("query moving stepped: sweep misses old", !Physics::Sweep(Sphere{ { 297.0f, 0.0f, 340.0f }, 0.5f }, right, 10.0f, sweep));
			check("query moving stepped: sweep hits new", Physics::Sweep(Sphere{ { 317.0f, 0.0f, 340.0f }, 0.5f }, right, 10.0f, sweep) && sweep.body == body);
			check("query moving stepped: sweep distance", std::abs(sweep.distance - 2.0f) < TOLERANCE);

			// 項目5 動かせるBodyをSetPositionで動かした直後(Stepを挟まない) 元の位置は外れて新しい位置(300,0,360)で当たる
			check("query moving set: set velocity", Physics::SetVelocity(body, Vector3::Zero));
			check("query moving set: set position", Physics::SetPosition(body, { 300.0f, 0.0f, 360.0f }));
			check("query moving set: raycast misses old", !Physics::Raycast({ 320.0f, 5.0f, 340.0f }, down, 10.0f, ray));
			check("query moving set: raycast hits new", Physics::Raycast({ 300.0f, 5.0f, 360.0f }, down, 10.0f, ray) && ray.body == body);
			check("query moving set: overlap hits new", Physics::Overlap(Sphere{ { 301.0f, 0.0f, 360.0f }, 1.0f }, overlap) && overlap.bodies[0] == body);
			check("query moving set: sweep hits new", Physics::Sweep(Sphere{ { 297.0f, 0.0f, 360.0f }, 0.5f }, right, 10.0f, sweep) && sweep.body == body);

			check("query moving: destroyed", Physics::DestroyBody(body));
		}

		// 項目6 多くのBodyの中から正しい相手だけを返す(半径0.5の球を間隔3で10x10 角は(400,0,400))
		{
			constexpr int GRID_COUNT{ 10 };
			constexpr float SPACING{ 3.0f };
			constexpr float GRID_ORIGIN{ 400.0f };
			std::vector<BodyHandle> grid{}; // grid[z * GRID_COUNT + x]
			for (int z{ 0 }; z < GRID_COUNT; z++)
			{
				for (int x{ 0 }; x < GRID_COUNT; x++)
				{
					BodyDesc desc{};
					desc.shapeData = Sphere{ Vector3::Zero, 0.5f };
					desc.position = { GRID_ORIGIN + SPACING * static_cast<float>(x), 0.0f, GRID_ORIGIN + SPACING * static_cast<float>(z) };
					grid.push_back(Physics::CreateBody(desc));
				}
			}

			// x=4 z=7 の球(412,0,421)の真上5から下へ その球に距離4.5で当たる
			const BodyHandle target{ grid[7 * GRID_COUNT + 4] };
			RaycastResult ray{};
			check("query grid: raycast hit", Physics::Raycast({ 412.0f, 5.0f, 421.0f }, down, 10.0f, ray));
			check("query grid: raycast body", ray.body == target);
			check("query grid: raycast distance", std::abs(ray.distance - 4.5f) < TOLERANCE);

			// z=7 の列の左(394,0,421)から+Xへ 最初の球 x=0 (400,0,421)に距離 6 - 1 = 5 で当たる
			RaycastResult sweep{};
			check("query grid: sweep hit", Physics::Sweep(Sphere{ { 394.0f, 0.0f, 421.0f }, 0.5f }, right, 40.0f, sweep));
			check("query grid: sweep body", sweep.body == grid[7 * GRID_COUNT]);
			check("query grid: sweep distance", std::abs(sweep.distance - 5.0f) < TOLERANCE);

			// 届く距離が4なら最初の球まで届かず外れる
			check("query grid: sweep short misses", !Physics::Sweep(Sphere{ { 394.0f, 0.0f, 421.0f }, 0.5f }, right, 4.0f, sweep));

			// x=4 z=7 を中心に半径2の球は その球1つだけと重なる(隣は 3 - 0.5 = 2.5 離れている)
			OverlapResult overlap{};
			check("query grid: overlap one hit", Physics::Overlap(Sphere{ { 412.0f, 0.0f, 421.0f }, 2.0f }, overlap));
			check("query grid: overlap one count", overlap.bodyCount == 1);
			check("query grid: overlap one body", overlap.bodies[0] == target);

			// 半径2.6なら上下左右の隣4つも重なり5つ(斜めは 4.24 - 0.5 = 3.74 離れている)
			check("query grid: overlap five hit", Physics::Overlap(Sphere{ { 412.0f, 0.0f, 421.0f }, 2.6f }, overlap));
			check("query grid: overlap five count", overlap.bodyCount == 5);

			// 真ん中を無視すると隣4つ
			check("query grid: overlap ignore hit", Physics::Overlap(Sphere{ { 412.0f, 0.0f, 421.0f }, 2.6f }, overlap, 0xFFFFFFFF, target));
			check("query grid: overlap ignore count", overlap.bodyCount == 4);

			for (const BodyHandle body : grid)
			{
				check("query grid: destroyed", Physics::DestroyBody(body));
			}
		}

		// 項目7 動かないBodyが多い時のSweep一回の時間(半径0.5の球を間隔3で45x45の2025個 角は(500,0,500))
		// 時間はログへ出すだけで合否には使わない(基準を決めるのは本人)
		{
			constexpr int GRID_COUNT{ 45 };
			constexpr float SPACING{ 3.0f };
			constexpr float GRID_ORIGIN{ 500.0f };
			constexpr int SWEEP_COUNT{ 1000 };
			std::vector<BodyHandle> grid{};
			for (int z{ 0 }; z < GRID_COUNT; z++)
			{
				for (int x{ 0 }; x < GRID_COUNT; x++)
				{
					BodyDesc desc{};
					desc.shapeData = Sphere{ Vector3::Zero, 0.5f };
					desc.position = { GRID_ORIGIN + SPACING * static_cast<float>(x), 0.0f, GRID_ORIGIN + SPACING * static_cast<float>(z) };
					grid.push_back(Physics::CreateBody(desc));
				}
			}

			// 球の真上へ置いたカプセルを下へ動かす 1回ごとに隣の球の上へずらす(下の端点の高さ3 半径0.4 球の上の端0.5まで 2.1 で当たる)
			int hitCount{ 0 };
			const auto startTime{ std::chrono::steady_clock::now() };
			for (int i{ 0 }; i < SWEEP_COUNT; i++)
			{
				const Vector3 lower{ GRID_ORIGIN + SPACING * static_cast<float>(i % GRID_COUNT), 3.0f, GRID_ORIGIN + SPACING * static_cast<float>((i / GRID_COUNT) % GRID_COUNT) };
				RaycastResult sweep{};
				if (Physics::Sweep(Capsule{ lower, lower + Vector3{ 0.0f, 1.0f, 0.0f }, 0.4f }, down, 5.0f, sweep) && std::abs(sweep.distance - 2.1f) < TOLERANCE) hitCount++;
			}
			const std::chrono::duration<double, std::milli> elapsed{ std::chrono::steady_clock::now() - startTime };
			result.manyBodySweepMilliseconds = elapsed.count() / static_cast<double>(SWEEP_COUNT);
			check("query many: all hit at 2.1", hitCount == SWEEP_COUNT);

			for (const BodyHandle body : grid)
			{
				check("query many: destroyed", Physics::DestroyBody(body));
			}
		}
	}

	// 接触の通知 項目はIssueの完了条件7つ 組み立てはAIが書いた
	// 押し戻しで位置が変わらないよう トリガーをSetPositionで動かして触れる 離れるを作る(数は形の大きさと置いた位置から決まる)
	{
		constexpr std::uint64_t USER_DATA_TRIGGER{ 7001 }; // 動かすトリガーに付ける値
		constexpr std::uint64_t USER_DATA_TARGET{ 7002 }; // 動かない球に付ける値
		constexpr std::uint64_t USER_DATA_MESH{ 7003 }; // 三角形の集まりに付ける値
		const Vector3 TOUCH_POSITION{ 300.0f, 0.0f, 0.0f }; // 動かない球と重なる位置(中心の距離0.6 半径の合計1.0)
		const Vector3 AWAY_POSITION{ 310.0f, 0.0f, 0.0f }; // 動かない球から離れた位置

		// 溜まっている通知のうち 種類とuserDataの組が合う物を数える(AとBの並びはどちらでもよい)
		const auto countEvents = [](ContactEventKind _type, std::uint64_t _userData1, std::uint64_t _userData2)
			{
				int count{ 0 };
				for (const ContactEvent& contactEvent : Physics::GetContactEvents())
				{
					if (contactEvent.type != _type) continue;
					const bool isSameOrder{ contactEvent.userDataA == _userData1 && contactEvent.userDataB == _userData2 };
					const bool isSwappedOrder{ contactEvent.userDataA == _userData2 && contactEvent.userDataB == _userData1 };
					if (isSameOrder || isSwappedOrder) count++;
				}
				return count;
			};

		// 前のテストで触れていた組の「離れた」を先に出し切ってから空にする
		Physics::SetContactStayEventEnabled(true);
		Physics::Step(Time::FixedDeltaTime());
		Physics::ClearContactEvents();

		// 動かない球(Static 半径0.5)
		BodyDesc targetDesc{};
		targetDesc.shapeData = Sphere{ Vector3::Zero, 0.5f };
		targetDesc.position = { 300.6f, 0.0f, 0.0f };
		targetDesc.motionType = MotionType::Static;
		targetDesc.userData = USER_DATA_TARGET;
		BodyHandle target{ Physics::CreateBody(targetDesc) };

		// 動かすトリガー(Kinematic 半径0.5) どちらもDynamicでない組になる
		BodyDesc triggerDesc{};
		triggerDesc.shapeData = Sphere{ Vector3::Zero, 0.5f };
		triggerDesc.position = TOUCH_POSITION;
		triggerDesc.motionType = MotionType::Kinematic;
		triggerDesc.isTrigger = true;
		triggerDesc.userData = USER_DATA_TRIGGER;
		const BodyHandle trigger{ Physics::CreateBody(triggerDesc) };
		check("event: bodies created", target.IsValid() && trigger.IsValid());

		// 条件1と5 触れ始めたStepでBeginが1回だけ出る(片方がトリガーなら どちらもDynamicでなくても出る)
		Physics::Step(Time::FixedDeltaTime());
		check("event: begin once", countEvents(ContactEventKind::Begin, USER_DATA_TRIGGER, USER_DATA_TARGET) == 1);
		check("event: no stay on begin step", countEvents(ContactEventKind::Stay, USER_DATA_TRIGGER, USER_DATA_TARGET) == 0);
		check("event: no end on begin step", countEvents(ContactEventKind::End, USER_DATA_TRIGGER, USER_DATA_TARGET) == 0);
		Physics::ClearContactEvents();

		// 条件2 触れ続けている間はStayが毎Step出る Beginは2回目以降出ない
		Physics::Step(Time::FixedDeltaTime());
		check("event: stay each step", countEvents(ContactEventKind::Stay, USER_DATA_TRIGGER, USER_DATA_TARGET) == 1);
		check("event: begin not repeated", countEvents(ContactEventKind::Begin, USER_DATA_TRIGGER, USER_DATA_TARGET) == 0);
		Physics::ClearContactEvents();

		// 条件2 SetContactStayEventEnabled(false)でStayが出なくなる(触れたままなのでBeginとEndも出ない)
		Physics::SetContactStayEventEnabled(false);
		Physics::Step(Time::FixedDeltaTime());
		check("event: stay disabled", countEvents(ContactEventKind::Stay, USER_DATA_TRIGGER, USER_DATA_TARGET) == 0);
		check("event: no begin while stay disabled", countEvents(ContactEventKind::Begin, USER_DATA_TRIGGER, USER_DATA_TARGET) == 0);
		check("event: no end while stay disabled", countEvents(ContactEventKind::End, USER_DATA_TRIGGER, USER_DATA_TARGET) == 0);
		Physics::SetContactStayEventEnabled(true);
		Physics::ClearContactEvents();

		// 条件7 空にするまで溜まる Stepを2回呼ぶと1回目の分も残って2つになる
		Physics::Step(Time::FixedDeltaTime());
		Physics::Step(Time::FixedDeltaTime());
		check("event: accumulated over two steps", countEvents(ContactEventKind::Stay, USER_DATA_TRIGGER, USER_DATA_TARGET) == 2);
		Physics::ClearContactEvents();
		check("event: cleared", Physics::GetContactEvents().empty());

		// 条件3 離れたStepでEndが1回だけ出る 次のStepでは出ない
		Physics::SetPosition(trigger, AWAY_POSITION);
		Physics::Step(Time::FixedDeltaTime());
		check("event: end once", countEvents(ContactEventKind::End, USER_DATA_TRIGGER, USER_DATA_TARGET) == 1);
		check("event: no stay on end step", countEvents(ContactEventKind::Stay, USER_DATA_TRIGGER, USER_DATA_TARGET) == 0);
		Physics::ClearContactEvents();
		Physics::Step(Time::FixedDeltaTime());
		check("event: end not repeated", countEvents(ContactEventKind::End, USER_DATA_TRIGGER, USER_DATA_TARGET) == 0);
		Physics::ClearContactEvents();

		// 条件4 触れているBodyをDestroyBodyすると 次のStepでEndが出て userDataで見分けられる
		Physics::SetPosition(trigger, TOUCH_POSITION);
		Physics::Step(Time::FixedDeltaTime());
		check("event: begin again", countEvents(ContactEventKind::Begin, USER_DATA_TRIGGER, USER_DATA_TARGET) == 1);
		Physics::ClearContactEvents();
		check("event: target destroyed", Physics::DestroyBody(target));
		check("event: no end before step", Physics::GetContactEvents().empty()); // 消した時点ではまだ出ない
		Physics::Step(Time::FixedDeltaTime());
		check("event: end after destroy with userData", countEvents(ContactEventKind::End, USER_DATA_TRIGGER, USER_DATA_TARGET) == 1);
		Physics::ClearContactEvents();

		// 条件4の続き 消してすぐ同じ番号で作り直しても 前のBodyとのStayにならず EndとBeginが1つずつ出る(世代で見分ける)
		target = Physics::CreateBody(targetDesc);
		Physics::Step(Time::FixedDeltaTime());
		Physics::ClearContactEvents();
		Physics::DestroyBody(target);
		target = Physics::CreateBody(targetDesc); // Stepを挟まずに作り直すので消した番号が使い回される
		Physics::Step(Time::FixedDeltaTime());
		check("event: reused slot ends", countEvents(ContactEventKind::End, USER_DATA_TRIGGER, USER_DATA_TARGET) == 1);
		check("event: reused slot begins", countEvents(ContactEventKind::Begin, USER_DATA_TRIGGER, USER_DATA_TARGET) == 1);
		check("event: reused slot no stay", countEvents(ContactEventKind::Stay, USER_DATA_TRIGGER, USER_DATA_TARGET) == 0);
		Physics::DestroyBody(target);
		Physics::Step(Time::FixedDeltaTime());
		Physics::ClearContactEvents();

		// 条件6 三角形の集まりと何枚も触れていても 同じ組の通知は1つ
		// 一辺4の平らな四角を三角形2枚で作る(面は y=0 対角線は x=z) トリガーを対角線の真上(高さ0.3)へ置くと2枚の両方に触れる
		const std::vector<Vector3> vertices{ { -2.0f, 0.0f, -2.0f }, { -2.0f, 0.0f, 2.0f }, { 2.0f, 0.0f, 2.0f }, { 2.0f, 0.0f, -2.0f } };
		const std::vector<std::uint32_t> indices{ 0, 1, 2,  0, 2, 3 };
		const TriangleMeshHandle mesh{ Physics::CreateTriangleMesh(vertices, indices) };
		BodyDesc meshDesc{};
		meshDesc.shapeData = TriangleMeshShape{ mesh };
		meshDesc.position = { 330.0f, 0.0f, 0.0f };
		meshDesc.motionType = MotionType::Static;
		meshDesc.userData = USER_DATA_MESH;
		const BodyHandle meshBody{ Physics::CreateBody(meshDesc) };
		check("event: mesh body created", meshBody.IsValid());

		Physics::SetPosition(trigger, { 330.0f, 0.3f, 0.0f });
		Physics::Step(Time::FixedDeltaTime());
		// 接触の一覧には三角形ごとに1行ずつ入る(2枚に触れている事の確認)
		int meshContactCount{ 0 };
		for (const BodyToBodyResult& contact : Physics::GetContacts())
		{
			if (contact.bodyA == trigger || contact.bodyB == trigger) meshContactCount++;
		}
		check("event: mesh two triangles touched", meshContactCount == 2);
		check("event: mesh begin once", countEvents(ContactEventKind::Begin, USER_DATA_TRIGGER, USER_DATA_MESH) == 1);
		Physics::ClearContactEvents();
		Physics::Step(Time::FixedDeltaTime());
		check("event: mesh stay once", countEvents(ContactEventKind::Stay, USER_DATA_TRIGGER, USER_DATA_MESH) == 1);
		Physics::ClearContactEvents();

		// 片付け 消した後のStepでEndを出し切ってから空にする(画面のテストへ持ち越さない)
		Physics::DestroyBody(trigger);
		Physics::DestroyBody(meshBody);
		check("event: mesh destroyed", Physics::DestroyTriangleMesh(mesh));
		Physics::Step(Time::FixedDeltaTime());
		Physics::ClearContactEvents();
		Physics::SetContactStayEventEnabled(false); // 画面では普段切っておく(F8で出す)
	}

	// Boxの接触点と回転(床の上面は y=0)
	// この項目と期待値はAIが置いた(Issueの完了条件と 形の大きさから機械的に決まる確認だけ)
	{
		constexpr int STEP_COUNT{ 180 }; // 3秒分進める
		constexpr float POSITION_TOLERANCE{ 0.03f }; // 止まる高さの許す誤差
		constexpr float SPEED_TOLERANCE{ 0.05f }; // 止まったとみなす速さ
		constexpr float UPRIGHT_MIN{ 0.999f }; // 上向きの軸がこれ以上上を向いていれば傾いていないとみなす
		constexpr float BOX_HALF{ 0.4f }; // 落とす箱の半分の大きさ(止まる高さもこの値)
		constexpr int FACE_POINT_MIN{ 3 }; // 面で支えているとみなす接触の行の数
		constexpr float FLOOR_EDGE_X{ 510.0f }; // 1つ目の床の +X の端
		constexpr float SPHERE_SPEED{ 3.0f }; // 球の初速
		constexpr float ROLLING_SPEED{ SPHERE_SPEED * 5.0f / 7.0f }; // 滑り出した球が転がりへ移った後の速さ(初速の 5/7)
		constexpr float ROLLING_SPEED_TOLERANCE{ 0.4f }; // 転がりの速さの許す誤差
		constexpr float ROLLED_MAX{ 0.9f }; // 上向きの軸が一度でもこれより傾けば回ったとみなす

		// 箱が全部起きている最後のStepの接触の行(眠ったBodyの行は無くなるので 眠る前に写しておく)
		std::vector<BodyToBodyResult> awakeContacts{};

		// 2つのBodyの間の接触の行を数え 接触点の平均の位置を返す
		const auto collectContacts = [&awakeContacts](BodyHandle _bodyA, BodyHandle _bodyB, Vector3& _outAverage)
			{
				int count{ 0 };
				Vector3 sum{ Vector3::Zero };
				for (const BodyToBodyResult& contact : awakeContacts)
				{
					const bool isPair{ (contact.bodyA == _bodyA && contact.bodyB == _bodyB) || (contact.bodyA == _bodyB && contact.bodyB == _bodyA) };
					if (!isPair) continue;
					sum += contact.shapeToShapeResult.points[0].worldPosition;
					count++;
				}
				_outAverage = count > 0 ? sum / static_cast<float>(count) : Vector3::Zero;
				return count;
			};
		// 接触の行で _first がA側(番号が小さい側)に入っているか
		const auto isContactBodyA = [&awakeContacts](BodyHandle _first, BodyHandle _second)
			{
				for (const BodyToBodyResult& contact : awakeContacts)
				{
					if (contact.bodyA == _first && contact.bodyB == _second) return true;
				}
				return false;
			};
		// Bodyの上向きの軸が どれだけ上を向いているか(1なら傾いていない)
		const auto getUpright = [](BodyHandle _body)
			{
				return Vector3::Dot(Physics::GetRotation(_body).RotateVector(Vector3::Up), Vector3::Up);
			};

		BodyDesc floorDesc{};
		floorDesc.shapeData = Box{ Vector3::Zero, { 10.0f, 0.5f, 10.0f } };
		floorDesc.motionType = MotionType::Static;
		floorDesc.friction = 0.6f;
		BodyDesc boxDesc{};
		boxDesc.shapeData = Box{ Vector3::Zero, { BOX_HALF, BOX_HALF, BOX_HALF } };
		boxDesc.motionType = MotionType::Dynamic;
		boxDesc.friction = 0.6f;

		// 条件1 床の箱の上で箱が止まり傾かない(床 -> 箱 の順で作る)
		floorDesc.position = { 500.0f, -0.5f, 0.0f };
		const BodyHandle floorFirst{ Physics::CreateBody(floorDesc) };
		boxDesc.position = { 500.0f, 1.0f, 0.0f };
		const BodyHandle boxSecond{ Physics::CreateBody(boxDesc) };

		// 条件2 作る順が逆(箱 -> 床)でも同じ結果になる
		boxDesc.position = { 540.0f, 1.0f, 0.0f };
		const BodyHandle boxFirst{ Physics::CreateBody(boxDesc) };
		floorDesc.position = { 540.0f, -0.5f, 0.0f };
		const BodyHandle floorSecond{ Physics::CreateBody(floorDesc) };

		// 条件3 床の端からはみ出した箱(中心は端から0.2内側なので落ちない 接触点は床の端までで切られる)
		boxDesc.position = { FLOOR_EDGE_X - 0.2f, 1.0f, 5.0f };
		const BodyHandle edgeBox{ Physics::CreateBody(boxDesc) };

		// 条件4 三角形の集まりの上の箱が止まり傾かない(一辺4の平らな四角 面は y=0 対角線は x=z 箱は片方の三角形の中へ置く)
		const std::vector<Vector3> vertices{ { -2.0f, 0.0f, -2.0f }, { -2.0f, 0.0f, 2.0f }, { 2.0f, 0.0f, 2.0f }, { 2.0f, 0.0f, -2.0f } };
		const std::vector<std::uint32_t> indices{ 0, 1, 2,  0, 2, 3 };
		const TriangleMeshHandle mesh{ Physics::CreateTriangleMesh(vertices, indices) };
		BodyDesc meshDesc{};
		meshDesc.shapeData = TriangleMeshShape{ mesh };
		meshDesc.position = { 580.0f, 0.0f, 0.0f };
		meshDesc.motionType = MotionType::Static;
		meshDesc.friction = 0.6f;
		const BodyHandle meshBody{ Physics::CreateBody(meshDesc) };
		boxDesc.position = { 581.0f, 1.0f, -1.0f };
		const BodyHandle meshBox{ Physics::CreateBody(boxDesc) };

		// 条件5 滑り出した球が転がる / 条件6 isRotationEnabled が false の球は回らずに摩擦で止まる(1つ目の床の上)
		BodyDesc sphereDesc{};
		sphereDesc.shapeData = Sphere{ Vector3::Zero, 0.5f };
		sphereDesc.motionType = MotionType::Dynamic;
		sphereDesc.friction = 0.6f;
		sphereDesc.velocity = { SPHERE_SPEED, 0.0f, 0.0f };
		sphereDesc.position = { 492.0f, 0.5f, -5.0f };
		const BodyHandle rollingSphere{ Physics::CreateBody(sphereDesc) };
		sphereDesc.position = { 492.0f, 0.5f, -7.0f };
		sphereDesc.isRotationEnabled = false;
		const BodyHandle fixedSphere{ Physics::CreateBody(sphereDesc) };

		float rollingUprightMin{ 1.0f }; // 転がる球の上向きの軸が いちばん傾いた時の値
		for (int i{ 0 }; i < STEP_COUNT; i++)
		{
			Physics::Step(Time::FixedDeltaTime());
			rollingUprightMin = (std::min)(rollingUprightMin, getUpright(rollingSphere));

			// 4つの箱のどれかが眠ったら写すのを止める
			if (Physics::IsSleeping(boxSecond) || Physics::IsSleeping(boxFirst) || Physics::IsSleeping(edgeBox) || Physics::IsSleeping(meshBox)) continue;
			const std::span<const BodyToBodyResult> contacts{ Physics::GetContacts() };
			awakeContacts.assign(contacts.begin(), contacts.end());
		}

		// 条件1
		Vector3 averageSecond{ Vector3::Zero };
		const int rowCountSecond{ collectContacts(floorFirst, boxSecond, averageSecond) };
		const BodyState boxSecondState{ Physics::GetState(boxSecond) };
		check("box contact: rests on floor", std::abs(boxSecondState.position.y - BOX_HALF) < POSITION_TOLERANCE);
		check("box contact: stopped", boxSecondState.velocity.Length() < SPEED_TOLERANCE);
		check("box contact: stays upright", getUpright(boxSecond) > UPRIGHT_MIN);
		check("box contact: supported by face points", rowCountSecond >= FACE_POINT_MIN);
		// 接触点の平均は箱の底の面の真ん中に来る(床の角など箱から離れた所に点が出ていない事の確認)
		const Vector3 offsetSecond{ averageSecond - boxSecondState.position };
		check("box contact: points under the box", (offsetSecond - Vector3{ 0.0f, -BOX_HALF, 0.0f }).Length() < POSITION_TOLERANCE);

		// 条件2
		Vector3 averageFirst{ Vector3::Zero };
		const int rowCountFirst{ collectContacts(floorSecond, boxFirst, averageFirst) };
		const BodyState boxFirstState{ Physics::GetState(boxFirst) };
		const Vector3 offsetFirst{ averageFirst - boxFirstState.position };
		check("box contact swapped: order is really swapped", isContactBodyA(floorFirst, boxSecond) != isContactBodyA(floorSecond, boxFirst));
		check("box contact swapped: same height", std::abs(boxFirstState.position.y - boxSecondState.position.y) < POSITION_TOLERANCE);
		check("box contact swapped: stays upright", getUpright(boxFirst) > UPRIGHT_MIN);
		check("box contact swapped: same point count", rowCountFirst == rowCountSecond);
		check("box contact swapped: same points", (offsetFirst - offsetSecond).Length() < POSITION_TOLERANCE);

		// 条件3
		Vector3 averageEdge{ Vector3::Zero };
		const int rowCountEdge{ collectContacts(floorFirst, edgeBox, averageEdge) };
		float edgePointMaxX{ -std::numeric_limits<float>::infinity() }; // 接触点のうち いちばん +X にある点
		for (const BodyToBodyResult& contact : awakeContacts)
		{
			if (contact.bodyA != edgeBox && contact.bodyB != edgeBox) continue;
			edgePointMaxX = (std::max)(edgePointMaxX, contact.shapeToShapeResult.points[0].worldPosition.x);
		}
		check("box contact edge: rests on floor", std::abs(Physics::GetPosition(edgeBox).y - BOX_HALF) < POSITION_TOLERANCE);
		check("box contact edge: stays upright", getUpright(edgeBox) > UPRIGHT_MIN);
		check("box contact edge: supported by face points", rowCountEdge >= FACE_POINT_MIN);
		check("box contact edge: points clipped at floor edge", edgePointMaxX <= FLOOR_EDGE_X + POSITION_TOLERANCE);

		// 条件4
		Vector3 averageMesh{ Vector3::Zero };
		const int rowCountMesh{ collectContacts(meshBody, meshBox, averageMesh) };
		check("box contact mesh: rests on mesh", std::abs(Physics::GetPosition(meshBox).y - BOX_HALF) < POSITION_TOLERANCE);
		check("box contact mesh: stays upright", getUpright(meshBox) > UPRIGHT_MIN);
		check("box contact mesh: supported by face points", rowCountMesh >= FACE_POINT_MIN);

		// 条件5 回ったこと と 転がりへ移った後の速さ(滑らずに転がる球は初速の 5/7 になる)
		const BodyState rollingState{ Physics::GetState(rollingSphere) };
		check("rotation: sliding sphere rotates", rollingUprightMin < ROLLED_MAX);
		check("rotation: sliding sphere becomes rolling", std::abs(rollingState.velocity.x - ROLLING_SPEED) < ROLLING_SPEED_TOLERANCE);
		check("rotation: rolling sphere stays on floor", std::abs(rollingState.position.y - 0.5f) < POSITION_TOLERANCE);

		// 条件6
		const BodyState fixedState{ Physics::GetState(fixedSphere) };
		check("rotation disabled: sphere does not rotate", getUpright(fixedSphere) > UPRIGHT_MIN);
		check("rotation disabled: sphere stopped by friction", std::abs(fixedState.velocity.x) < SPEED_TOLERANCE);

		// 片付け 消した後のStepでEndを出し切ってから空にする(画面のテストへ持ち越さない)
		Physics::DestroyBody(floorFirst);
		Physics::DestroyBody(boxSecond);
		Physics::DestroyBody(boxFirst);
		Physics::DestroyBody(floorSecond);
		Physics::DestroyBody(edgeBox);
		Physics::DestroyBody(meshBody);
		Physics::DestroyBody(meshBox);
		Physics::DestroyBody(rollingSphere);
		Physics::DestroyBody(fixedSphere);
		check("box contact mesh: destroyed", Physics::DestroyTriangleMesh(mesh));
		Physics::Step(Time::FixedDeltaTime());
		Physics::ClearContactEvents();
	}

	return result;
}

// 画面に置くBodyの設定を作る(置く物を変えるときはここを書き換える)
std::vector<TestBody> MakeTestBodies()
{
	std::vector<TestBody> bodies{};

	// 動かない床
	BodyDesc floorDesc{};
	floorDesc.shapeData = Box{ Vector3::Zero, { 5.0f, 0.5f, 5.0f } };
	floorDesc.position = { 0.0f, -0.5f, 0.0f };
	floorDesc.motionType = MotionType::Static;
	floorDesc.friction = 0.6f;
	bodies.push_back({ "Static Box", floorDesc, { 0.6f, 0.6f, 0.6f, 1.0f } });

	// 重力で落ちる球
	BodyDesc sphereDesc{};
	sphereDesc.shapeData = Sphere{ Vector3::Zero, 0.5f };
	sphereDesc.position = { -2.0f, 5.0f, 0.0f };
	sphereDesc.motionType = MotionType::Dynamic;
	sphereDesc.friction = 0.6f; // 摩擦がないと力積が回転へ伝わらず滑るだけになる
	bodies.push_back({ "Dynamic Sphere", sphereDesc, { 0.2f, 1.0f, 0.3f, 1.0f } });

	// 重力を切って初速だけで動く箱
	BodyDesc boxDesc{};
	boxDesc.shapeData = Box{ Vector3::Zero, { 0.5f, 0.5f, 0.5f } };
	boxDesc.position = { -4.0f, 3.0f, 0.0f };
	boxDesc.motionType = MotionType::Dynamic;
	boxDesc.velocity = { 1.0f, 0.0f, 0.0f };
	boxDesc.isGravityEnabled = false;
	bodies.push_back({ "Dynamic Box (no gravity)", boxDesc, { 1.0f, 0.8f, 0.2f, 1.0f } });

	// 速度だけで動くカプセル(重力は受けない)
	BodyDesc capsuleDesc{};
	capsuleDesc.shapeData = Capsule{ { 0.0f, -0.5f, 0.0f }, { 0.0f, 0.5f, 0.0f }, 0.3f };
	capsuleDesc.position = { 2.0f, 1.0f, 0.0f };
	capsuleDesc.motionType = MotionType::Kinematic;
	capsuleDesc.velocity = { 0.0f, 0.5f, 0.0f };
	bodies.push_back({ "Kinematic Capsule", capsuleDesc, { 0.2f, 0.6f, 1.0f, 1.0f } });

	// 床に少しめり込ませて置く球(重力なし 接触の点と法線を止まった状態で見るため)
	BodyDesc restingDesc{};
	restingDesc.shapeData = Sphere{ Vector3::Zero, 0.5f };
	restingDesc.position = { 0.0f, 0.4f, 0.0f };
	restingDesc.motionType = MotionType::Dynamic;
	restingDesc.isGravityEnabled = false;
	bodies.push_back({ "Resting Sphere (no gravity)", restingDesc, { 1.0f, 0.4f, 0.8f, 1.0f } });

	// 落ちるカプセル(球以外の形が床で止まるかを見る)
	BodyDesc fallingCapsuleDesc{};
	fallingCapsuleDesc.shapeData = Capsule{ { 0.0f, -0.5f, 0.0f }, { 0.0f, 0.5f, 0.0f }, 0.3f };
	fallingCapsuleDesc.position = { 1.5f, 4.0f, 3.0f };
	fallingCapsuleDesc.motionType = MotionType::Dynamic;
	bodies.push_back({ "Falling Capsule", fallingCapsuleDesc, { 0.3f, 0.9f, 0.9f, 1.0f } });

	// 落ちる箱
	BodyDesc fallingBoxDesc{};
	fallingBoxDesc.shapeData = Box{ Vector3::Zero, { 0.5f, 0.5f, 0.5f } };
	fallingBoxDesc.position = { -1.5f, 4.0f, 3.0f };
	fallingBoxDesc.motionType = MotionType::Dynamic;
	bodies.push_back({ "Falling Box", fallingBoxDesc, { 0.9f, 0.6f, 0.3f, 1.0f } });

	// 摩擦ありで滑る箱(床の上で止まるはず)
	BodyDesc roughBoxDesc{};
	roughBoxDesc.shapeData = Box{ Vector3::Zero, { 0.5f, 0.5f, 0.5f } };
	roughBoxDesc.position = { -4.0f, 0.5f, -2.5f };
	roughBoxDesc.motionType = MotionType::Dynamic;
	roughBoxDesc.velocity = { 3.0f, 0.0f, 0.0f };
	roughBoxDesc.friction = 0.6f;
	bodies.push_back({ "Sliding Box (friction 0.6)", roughBoxDesc, { 0.8f, 0.3f, 0.3f, 1.0f } });

	// 摩擦なしで滑る箱(同じ速さのまま進み、床の端から落ちるはず)
	BodyDesc smoothBoxDesc{ roughBoxDesc };
	smoothBoxDesc.position = { -4.0f, 0.5f, -4.0f };
	smoothBoxDesc.friction = 0.0f;
	bodies.push_back({ "Sliding Box (friction 0)", smoothBoxDesc, { 0.5f, 0.5f, 1.0f, 1.0f } });

	// 山の下に置く動かない床(山から落ちた球を受ける)
	BodyDesc tentFloorDesc{};
	tentFloorDesc.shapeData = Box{ Vector3::Zero, { 3.0f, 0.5f, 3.5f } };
	tentFloorDesc.position = { TENT_POSITION.x, -0.5f, TENT_POSITION.z };
	tentFloorDesc.motionType = MotionType::Static;
	tentFloorDesc.friction = 0.6f;
	bodies.push_back({ "Static Box (under mesh)", tentFloorDesc, { 0.6f, 0.6f, 0.6f, 1.0f } });

	// 三角形の集まりで作った動かない山
	BodyDesc tentDesc{};
	tentDesc.shapeData = TriangleMeshShape{ Physics::CreateTriangleMesh(TENT_VERTICES, TENT_INDICES) };
	tentDesc.position = TENT_POSITION;
	tentDesc.motionType = MotionType::Static;
	tentDesc.friction = 0.6f; // 斜面の上の球が転がるように摩擦を付ける(組の摩擦は2つの値から決まるので山にも要る)
	bodies.push_back({ "Static Mesh", tentDesc, { 0.9f, 0.9f, 0.5f, 1.0f } });

	// 左の斜面へ落ちる球(面に当たる 法線が斜面の向きを向くかを見る)
	BodyDesc faceSphereDesc{};
	faceSphereDesc.shapeData = Sphere{ Vector3::Zero, 0.4f };
	faceSphereDesc.position = { TENT_POSITION.x - 1.0f, 4.0f, -1.0f };
	faceSphereDesc.motionType = MotionType::Dynamic;
	faceSphereDesc.friction = 0.6f; // 斜面を転がるように摩擦を付ける(下の2つの球はこの設定を写すので同じになる)
	bodies.push_back({ "Sphere on mesh face", faceSphereDesc, { 0.4f, 1.0f, 0.6f, 1.0f } });

	// 稜線の真上から落ちる球(辺に当たる)
	BodyDesc edgeSphereDesc{ faceSphereDesc };
	edgeSphereDesc.position = { TENT_POSITION.x, 4.0f, 0.5f };
	bodies.push_back({ "Sphere on mesh edge", edgeSphereDesc, { 1.0f, 0.6f, 0.4f, 1.0f } });

	// 稜線の端の少し外へ落ちる球(頂点に当たる)
	BodyDesc vertexSphereDesc{ faceSphereDesc };
	vertexSphereDesc.position = { TENT_POSITION.x, 4.0f, 2.2f };
	bodies.push_back({ "Sphere on mesh vertex", vertexSphereDesc, { 0.7f, 0.5f, 1.0f, 1.0f } });

	// 右の斜面へ落ちるカプセル
	BodyDesc meshCapsuleDesc{};
	meshCapsuleDesc.shapeData = Capsule{ { 0.0f, -0.5f, 0.0f }, { 0.0f, 0.5f, 0.0f }, 0.3f };
	meshCapsuleDesc.position = { TENT_POSITION.x + 1.0f, 4.0f, -1.0f };
	meshCapsuleDesc.motionType = MotionType::Dynamic;
	bodies.push_back({ "Capsule on mesh", meshCapsuleDesc, { 0.3f, 0.8f, 1.0f, 1.0f } });

	// 右の斜面へ落ちる箱
	BodyDesc meshBoxDesc{};
	meshBoxDesc.shapeData = Box{ Vector3::Zero, { 0.4f, 0.4f, 0.4f } };
	meshBoxDesc.position = { TENT_POSITION.x + 1.0f, 4.0f, 1.0f };
	meshBoxDesc.motionType = MotionType::Dynamic;
	bodies.push_back({ "Box on mesh", meshBoxDesc, { 1.0f, 0.9f, 0.3f, 1.0f } });


	// 高さの格子で作った動かない坂
	BodyDesc fieldDesc{};
	fieldDesc.shapeData = HeightFieldShape{ Physics::CreateHeightField(FIELD_COUNT_X, FIELD_COUNT_Z, FIELD_CELL_SIZE, FIELD_HEIGHTS) };
	fieldDesc.position = FIELD_POSITION;
	fieldDesc.motionType = MotionType::Static;
	fieldDesc.friction = 0.6f;
	bodies.push_back({ "Static Height Field", fieldDesc, { 0.5f, 0.9f, 0.6f, 1.0f } });

	// 坂の上へ落ちる球
	BodyDesc fieldSphereDesc{};
	fieldSphereDesc.shapeData = Sphere{ Vector3::Zero, 0.4f };
	fieldSphereDesc.position = { FIELD_POSITION.x + 3.0f, 4.0f, FIELD_POSITION.z + 6.5f };
	fieldSphereDesc.motionType = MotionType::Dynamic;
	fieldSphereDesc.friction = 0.6f; // 坂を転がるように摩擦を付ける
	bodies.push_back({ "Sphere on field", fieldSphereDesc, { 0.4f, 1.0f, 0.6f, 1.0f } });

	// 坂の上へ落ちるカプセル
	BodyDesc fieldCapsuleDesc{};
	fieldCapsuleDesc.shapeData = Capsule{ { 0.0f, -0.5f, 0.0f }, { 0.0f, 0.5f, 0.0f }, 0.3f };
	fieldCapsuleDesc.position = { FIELD_POSITION.x + 5.0f, 4.0f, FIELD_POSITION.z + 5.0f };
	fieldCapsuleDesc.motionType = MotionType::Dynamic;
	bodies.push_back({ "Capsule on field", fieldCapsuleDesc, { 0.3f, 0.8f, 1.0f, 1.0f } });

	// 平らな所へ落ちる箱
	BodyDesc fieldBoxDesc{};
	fieldBoxDesc.shapeData = Box{ Vector3::Zero, { 0.4f, 0.4f, 0.4f } };
	fieldBoxDesc.position = { FIELD_POSITION.x + 6.9f, 4.0f, FIELD_POSITION.z + 1.0f };
	fieldBoxDesc.motionType = MotionType::Dynamic;
	bodies.push_back({ "Box on field", fieldBoxDesc, { 1.0f, 0.9f, 0.3f, 1.0f } });

	// 床に立てかけた急な板(傾き55度 奥へ向かって上がる キャラクターが登れる角度45度では登れず60度では登れる)
	constexpr float BOARD_ANGLE{ 55.0f * Math::DEG_TO_RAD };
	constexpr float BOARD_HALF_LENGTH{ 1.5f }; // 坂に沿った長さの半分
	constexpr float BOARD_HALF_THICKNESS{ 0.1f }; // 厚みの半分
	BodyDesc boardDesc{};
	boardDesc.shapeData = Box{ Vector3::Zero, { 1.0f, BOARD_HALF_THICKNESS, BOARD_HALF_LENGTH } };
	// 板の上の面の法線を 真上から手前へ55度倒した向きへ合わせる(手前から歩くと上り坂になる)
	boardDesc.rotation = Quaternion::FromToRotation(Vector3::Up, { 0.0f, std::cos(BOARD_ANGLE), -std::sin(BOARD_ANGLE) });
	// 板の下の端が床(y=0)に着く高さへ置く
	boardDesc.position = { 3.5f, BOARD_HALF_LENGTH * std::sin(BOARD_ANGLE) + BOARD_HALF_THICKNESS * std::cos(BOARD_ANGLE), 4.0f };
	boardDesc.motionType = MotionType::Static;
	boardDesc.friction = 0.6f;
	bodies.push_back({ "Static Board (55 deg)", boardDesc, { 1.0f, 0.5f, 0.2f, 1.0f } });

	// 床の上に浮かせた天井の板(下の面 y=2.5 立ったキャラクターの頭 y=1.82 との間は0.68 跳ぶと当たる)
	BodyDesc ceilingDesc{};
	ceilingDesc.shapeData = Box{ Vector3::Zero, { 1.0f, 0.1f, 1.0f } };
	ceilingDesc.position = { 4.0f, 2.6f, 0.0f };
	ceilingDesc.motionType = MotionType::Static;
	bodies.push_back({ "Static Ceiling", ceilingDesc, { 0.8f, 0.4f, 1.0f, 1.0f } });

	// 広い地面(最初の床の奥の端 z=5 へ続けて置く 上面は y=0 xは-15〜15 zは5〜35)
	BodyDesc wideGroundDesc{};
	wideGroundDesc.shapeData = Box{ Vector3::Zero, { 15.0f, 0.5f, 15.0f } };
	wideGroundDesc.position = { 0.0f, -0.5f, 20.0f };
	wideGroundDesc.motionType = MotionType::Static;
	wideGroundDesc.friction = 0.6f;
	bodies.push_back({ "Static Wide Ground", wideGroundDesc, { 0.5f, 0.55f, 0.6f, 1.0f } });

	// 広い地面の上に置く キャラクターで押せる箱
	BodyDesc pushBoxDesc{};
	pushBoxDesc.shapeData = Box{ Vector3::Zero, { 0.5f, 0.5f, 0.5f } };
	pushBoxDesc.position = { -3.0f, 0.5f, 12.0f };
	pushBoxDesc.motionType = MotionType::Dynamic;
	pushBoxDesc.friction = 0.6f;
	bodies.push_back({ "Pushable Box", pushBoxDesc, { 1.0f, 0.7f, 0.2f, 1.0f } });

	// キャラクターで押せるカプセル(軸の半分0.5 半径0.3 なので立つ高さは0.8)
	BodyDesc pushCapsuleDesc{};
	pushCapsuleDesc.shapeData = Capsule{ { 0.0f, -0.5f, 0.0f }, { 0.0f, 0.5f, 0.0f }, 0.3f };
	pushCapsuleDesc.position = { 0.0f, 0.8f, 12.0f };
	pushCapsuleDesc.motionType = MotionType::Dynamic;
	pushCapsuleDesc.friction = 0.6f;
	bodies.push_back({ "Pushable Capsule", pushCapsuleDesc, { 0.2f, 0.8f, 1.0f, 1.0f } });

	// キャラクターで押せる球
	BodyDesc pushSphereDesc{};
	pushSphereDesc.shapeData = Sphere{ Vector3::Zero, 0.5f };
	pushSphereDesc.position = { 3.0f, 0.5f, 12.0f };
	pushSphereDesc.motionType = MotionType::Dynamic;
	pushSphereDesc.friction = 0.6f;
	bodies.push_back({ "Pushable Sphere", pushSphereDesc, { 0.3f, 1.0f, 0.4f, 1.0f } });

	// 段を登る確かめに使う階段(1段0.2 奥行き0.6)と 高い箱(0.6)
	constexpr int STAIR_COUNT{ 4 }; // 段の数
	constexpr float STAIR_HEIGHT{ 0.2f }; // 1段の高さ
	constexpr float STAIR_DEPTH{ 0.6f }; // 1段の奥行き
	for (int i = 0; i < STAIR_COUNT; i++)
	{
		const float halfHeight{ STAIR_HEIGHT * static_cast<float>(i + 1) * 0.5f };
		BodyDesc stairDesc{};
		stairDesc.shapeData = Box{ Vector3::Zero, { 1.5f, halfHeight, STAIR_DEPTH * 0.5f } };
		stairDesc.position = { -2.0f, halfHeight, 18.0f + STAIR_DEPTH * static_cast<float>(i) };
		bodies.push_back({ "Static Stair", stairDesc, { 0.7f, 0.7f, 0.9f, 1.0f } });
	}
	BodyDesc highStepDesc{};
	highStepDesc.shapeData = Box{ Vector3::Zero, { 1.5f, 0.3f, 1.0f } };
	highStepDesc.position = { 2.0f, 0.3f, 18.5f };
	bodies.push_back({ "Static High Step", highStepDesc, { 0.9f, 0.4f, 0.4f, 1.0f } });

	return bodies;
}

// 設定からBodyを作成する
void CreateBodies(std::vector<TestBody>& _bodies)
{
	for (TestBody& body : _bodies)
	{
		body.handle = Physics::CreateBody(body.desc);
	}
}

// 作成したBodyを全て破棄する
void DestroyBodies(std::vector<TestBody>& _bodies)
{
	for (TestBody& body : _bodies)
	{
		if (body.handle.IsValid()) Physics::DestroyBody(body.handle);
		body.handle = BodyHandle{};
	}
}

// 形状ごとの描画(形状の中の位置はBodyの位置からの相対なのでワールドへ直してから描く)
void DrawShape(const Box& _box, const BodyState& _state, Vector4 _color)
{
	const Vector3 center{ _state.position + _state.rotation.RotateVector(_box.center) };
	Gfx::DrawBox3D(Box{ center, _box.halfSize, _state.rotation * _box.rotation }, _color);
}

void DrawShape(const Sphere& _sphere, const BodyState& _state, Vector4 _color)
{
	// 始点と終点が同じCapsuleは球として描かれる
	const Vector3 center{ _state.position + _state.rotation.RotateVector(_sphere.center) };
	Gfx::DrawCapsule3D(center, center, _sphere.radius, _color, Primitive3DStyle::DebugLine);

	// 球は回っても形が変わらないので Bodyの向きに合わせた3本の線を中へ描いて 回っているのが見えるようにする
	const Vector3 axisX{ _state.rotation.RotateVector(Vector3::Right) * _sphere.radius };
	const Vector3 axisY{ _state.rotation.RotateVector(Vector3::Up) * _sphere.radius };
	const Vector3 axisZ{ _state.rotation.RotateVector(Vector3::Forward) * _sphere.radius };
	Gfx::DrawLine3D(center - axisX, center + axisX, { 1.0f, 0.3f, 0.3f, 1.0f });
	Gfx::DrawLine3D(center - axisY, center + axisY, { 0.3f, 1.0f, 0.3f, 1.0f });
	Gfx::DrawLine3D(center - axisZ, center + axisZ, { 0.3f, 0.5f, 1.0f, 1.0f });
}

void DrawShape(const Capsule& _capsule, const BodyState& _state, Vector4 _color)
{
	const Vector3 start{ _state.position + _state.rotation.RotateVector(_capsule.startPos) };
	const Vector3 end{ _state.position + _state.rotation.RotateVector(_capsule.endPos) };
	Gfx::DrawCapsule3D(start, end, _capsule.radius, _color, Primitive3DStyle::DebugLine);
}

void DrawShape(const TriangleMeshShape& _mesh, const BodyState& _state, Vector4 _color)
{
	// 登録した中身はPhysicsから取り出せないのでテスト側で覚えている頂点と番号から三角形の辺を線で描く
	for (std::size_t i = 0; i + 2 < TENT_INDICES.size(); i += 3)
	{
		const Vector3 a{ _state.position + _state.rotation.RotateVector(TENT_VERTICES[TENT_INDICES[i]]) };
		const Vector3 b{ _state.position + _state.rotation.RotateVector(TENT_VERTICES[TENT_INDICES[i + 1]]) };
		const Vector3 c{ _state.position + _state.rotation.RotateVector(TENT_VERTICES[TENT_INDICES[i + 2]]) };
		Gfx::DrawLine3D(a, b, _color);
		Gfx::DrawLine3D(b, c, _color);
		Gfx::DrawLine3D(c, a, _color);
	}
}

void DrawShape(const HeightFieldShape& _heightField, const BodyState& _state, Vector4 _color)
{
	// 登録した中身はPhysicsから取り出せないのでテスト側で覚えている高さから升の辺と対角線を線で描く
	const auto corner = [&_state](int _x, int _z)
		{
			const Vector3 local{ static_cast<float>(_x) * FIELD_CELL_SIZE, FIELD_HEIGHTS[_z * FIELD_COUNT_X + _x], static_cast<float>(_z) * FIELD_CELL_SIZE };
			return _state.position + _state.rotation.RotateVector(local);
		};
	for (int z = 0; z < FIELD_COUNT_Z; z++)
	{
		for (int x = 0; x < FIELD_COUNT_X; x++)
		{
			if (x + 1 < FIELD_COUNT_X) Gfx::DrawLine3D(corner(x, z), corner(x + 1, z), _color);
			if (z + 1 < FIELD_COUNT_Z) Gfx::DrawLine3D(corner(x, z), corner(x, z + 1), _color);
			if (x + 1 < FIELD_COUNT_X && z + 1 < FIELD_COUNT_Z) Gfx::DrawLine3D(corner(x, z), corner(x + 1, z + 1), _color);
		}
	}
}

// 形がXとZの向きに占める範囲(F7の升の表示で使う ライブラリの中と同じ計算をテスト側でやり直している)
struct TestRangeXZ
{
	bool isValid{ false }; // 範囲を持つ形か(動かない形は持たない)
	float minX{ 0.0f }; // Xの最小
	float maxX{ 0.0f }; // Xの最大
	float minZ{ 0.0f }; // Zの最小
	float maxZ{ 0.0f }; // Zの最大
};

TestRangeXZ GetTestRangeXZ(const Sphere& _sphere, const BodyState& _state)
{
	const Vector3 center{ _state.position + _state.rotation.RotateVector(_sphere.center) };
	return TestRangeXZ{ true, center.x - _sphere.radius, center.x + _sphere.radius, center.z - _sphere.radius, center.z + _sphere.radius };
}

TestRangeXZ GetTestRangeXZ(const Capsule& _capsule, const BodyState& _state)
{
	const Vector3 start{ _state.position + _state.rotation.RotateVector(_capsule.startPos) };
	const Vector3 end{ _state.position + _state.rotation.RotateVector(_capsule.endPos) };
	return TestRangeXZ{ true,
		(std::min)(start.x, end.x) - _capsule.radius, (std::max)(start.x, end.x) + _capsule.radius,
		(std::min)(start.z, end.z) - _capsule.radius, (std::max)(start.z, end.z) + _capsule.radius };
}

TestRangeXZ GetTestRangeXZ(const Box& _box, const BodyState& _state)
{
	const Vector3 center{ _state.position + _state.rotation.RotateVector(_box.center) };
	const Quaternion rotation{ _state.rotation * _box.rotation };
	const Vector3 axisX{ rotation.RotateVector(Vector3::Right) };
	const Vector3 axisY{ rotation.RotateVector(Vector3::Up) };
	const Vector3 axisZ{ rotation.RotateVector(Vector3::Forward) };
	const float radiusX{ _box.halfSize.x * std::abs(axisX.x) + _box.halfSize.y * std::abs(axisY.x) + _box.halfSize.z * std::abs(axisZ.x) };
	const float radiusZ{ _box.halfSize.x * std::abs(axisX.z) + _box.halfSize.y * std::abs(axisY.z) + _box.halfSize.z * std::abs(axisZ.z) };
	return TestRangeXZ{ true, center.x - radiusX, center.x + radiusX, center.z - radiusZ, center.z + radiusZ };
}

TestRangeXZ GetTestRangeXZ(const TriangleMeshShape& _mesh, const BodyState& _state)
{
	return TestRangeXZ{};
}

TestRangeXZ GetTestRangeXZ(const HeightFieldShape& _heightField, const BodyState& _state)
{
	return TestRangeXZ{};
}

// 画面の高さの格子の上で 形の範囲が重なっている升を枠と対角線で描く(格子は回転させずに置いている前提)
void DrawOverlappedFieldCells(const TestRangeXZ& _range, Vector4 _color)
{
	if (!_range.isValid) return;

	// ワールドの範囲を格子の角からの位置へ直す
	const float minX{ _range.minX - FIELD_POSITION.x };
	const float maxX{ _range.maxX - FIELD_POSITION.x };
	const float minZ{ _range.minZ - FIELD_POSITION.z };
	const float maxZ{ _range.maxZ - FIELD_POSITION.z };
	const float fieldSizeX{ static_cast<float>(FIELD_COUNT_X - 1) * FIELD_CELL_SIZE };
	const float fieldSizeZ{ static_cast<float>(FIELD_COUNT_Z - 1) * FIELD_CELL_SIZE };
	if (maxX < 0.0f || minX > fieldSizeX || maxZ < 0.0f || minZ > fieldSizeZ) return; // 格子の外

	// 位置を升の大きさで割って切り捨てると升の番号になる
	const int cellMinX{ std::clamp(static_cast<int>(std::floor(minX / FIELD_CELL_SIZE)), 0, FIELD_COUNT_X - 2) };
	const int cellMaxX{ std::clamp(static_cast<int>(std::floor(maxX / FIELD_CELL_SIZE)), 0, FIELD_COUNT_X - 2) };
	const int cellMinZ{ std::clamp(static_cast<int>(std::floor(minZ / FIELD_CELL_SIZE)), 0, FIELD_COUNT_Z - 2) };
	const int cellMaxZ{ std::clamp(static_cast<int>(std::floor(maxZ / FIELD_CELL_SIZE)), 0, FIELD_COUNT_Z - 2) };

	constexpr float LIFT{ 0.03f }; // 格子の線と重ならないよう少し浮かせる
	const auto corner = [LIFT](int _x, int _z)
		{
			return FIELD_POSITION + Vector3{ static_cast<float>(_x) * FIELD_CELL_SIZE, FIELD_HEIGHTS[_z * FIELD_COUNT_X + _x] + LIFT, static_cast<float>(_z) * FIELD_CELL_SIZE };
		};
	for (int z = cellMinZ; z <= cellMaxZ; z++)
	{
		for (int x = cellMinX; x <= cellMaxX; x++)
		{
			const Vector3 corner00{ corner(x, z) };
			const Vector3 corner10{ corner(x + 1, z) };
			const Vector3 corner01{ corner(x, z + 1) };
			const Vector3 corner11{ corner(x + 1, z + 1) };
			Gfx::DrawLine3D(corner00, corner10, _color);
			Gfx::DrawLine3D(corner10, corner11, _color);
			Gfx::DrawLine3D(corner11, corner01, _color);
			Gfx::DrawLine3D(corner01, corner00, _color);
			Gfx::DrawLine3D(corner00, corner11, _color); // 三角形2枚に割る対角線
		}
	}
}

// 画面の高さの格子の上で 渡した点が乗っている三角形の3辺を描く(格子は回転させずに置いている前提 点が格子の面から離れていれば描かない)
void DrawHitFieldTriangle(const Vector3& _worldPosition, Vector4 _color)
{
	// ワールドの点を格子の角からの位置へ直す
	const Vector3 local{ _worldPosition - FIELD_POSITION };
	const float fieldSizeX{ static_cast<float>(FIELD_COUNT_X - 1) * FIELD_CELL_SIZE };
	const float fieldSizeZ{ static_cast<float>(FIELD_COUNT_Z - 1) * FIELD_CELL_SIZE };
	if (local.x < 0.0f || local.x > fieldSizeX || local.z < 0.0f || local.z > fieldSizeZ) return; // 格子の外

	// 位置を升の大きさで割って切り捨てると升の番号になる
	const int cellX{ std::clamp(static_cast<int>(std::floor(local.x / FIELD_CELL_SIZE)), 0, FIELD_COUNT_X - 2) };
	const int cellZ{ std::clamp(static_cast<int>(std::floor(local.z / FIELD_CELL_SIZE)), 0, FIELD_COUNT_Z - 2) };
	const float x0{ static_cast<float>(cellX) * FIELD_CELL_SIZE };
	const float x1{ static_cast<float>(cellX + 1) * FIELD_CELL_SIZE };
	const float z0{ static_cast<float>(cellZ) * FIELD_CELL_SIZE };
	const float z1{ static_cast<float>(cellZ + 1) * FIELD_CELL_SIZE };
	const float height00{ FIELD_HEIGHTS[cellZ * FIELD_COUNT_X + cellX] };
	const float height10{ FIELD_HEIGHTS[cellZ * FIELD_COUNT_X + cellX + 1] };
	const float height01{ FIELD_HEIGHTS[(cellZ + 1) * FIELD_COUNT_X + cellX] };
	const float height11{ FIELD_HEIGHTS[(cellZ + 1) * FIELD_COUNT_X + cellX + 1] };

	// 升の中での位置を0から1で表す 対角線のどちら側かで三角形が決まる(ライブラリの中と同じ割り方)
	const float rateX{ (local.x - x0) / FIELD_CELL_SIZE };
	const float rateZ{ (local.z - z0) / FIELD_CELL_SIZE };
	const bool isFirstTriangle{ rateZ >= rateX }; // corner00 corner01 corner11 の側か

	// 点の真下の面の高さ(三角形の上では高さが位置に比例して変わる)
	const float surfaceHeight{ isFirstTriangle
		? height00 + (height01 - height00) * rateZ + (height11 - height01) * rateX
		: height00 + (height10 - height00) * rateX + (height11 - height10) * rateZ };
	constexpr float SURFACE_TOLERANCE{ 0.05f }; // 面の上とみなす高さの差
	if (std::abs(local.y - surfaceHeight) > SURFACE_TOLERANCE) return; // 格子の上にある別の形に当たっている

	constexpr float LIFT{ 0.05f }; // 格子の線と赤い枠に重ならないよう少し浮かせる
	const Vector3 corner00{ FIELD_POSITION + Vector3{ x0, height00 + LIFT, z0 } };
	const Vector3 corner11{ FIELD_POSITION + Vector3{ x1, height11 + LIFT, z1 } };
	const Vector3 corner01{ FIELD_POSITION + Vector3{ x0, height01 + LIFT, z1 } };
	const Vector3 corner10{ FIELD_POSITION + Vector3{ x1, height10 + LIFT, z0 } };
	const Vector3 thirdCorner{ isFirstTriangle ? corner01 : corner10 };
	Gfx::DrawLine3D(corner00, corner11, _color);
	Gfx::DrawLine3D(corner11, thirdCorner, _color);
	Gfx::DrawLine3D(thirdCorner, corner00, _color);
}

// 絞り込みを通したSweepだけを見る画面にするか(falseにすると元の画面のテストへ戻る)
constexpr bool IS_QUERY_VIEW_ONLY{ false };

// 絞り込みを通したSweepだけを見る画面 動かないBodyを並べて動かす形が木へ聞く箱と重なるBodyだけ色を変える(組み立てはAIが書いた)
// 動かす形はMoveCharacterで動かすので並べた球と床にぶつかる 白い形から伸びる線はGで選んだ向きへのSweep
// 矢印 : 動かす形を水平に動かす  U O : 上下に動かす  G : Sweepの向きの切り替え  W A S D E Q : 注視点  Shift : 注視点を速く  右ドラッグ : カメラ  F1 F4 F5 : Debug Overlay  ESC : 終了
// 色 : 暗い灰色は木が飛ばすBody  橙は箱と重なって細かく調べるBody  緑は当たったBody  水色の箱は木へ聞く箱
int RunQueryView(const TestResult& _tests, DebugChannelID _channelID)
{
	constexpr int GRID_COUNT{ 30 }; // 一辺に並べる数(30x30の900個)
	constexpr float SPACING{ 3.0f }; // 並べる間隔
	constexpr float BODY_RADIUS{ 0.5f }; // 並べる球の半径
	constexpr float SHAPE_RADIUS{ 0.4f }; // 動かす形の半径
	constexpr float SHAPE_HALF_HEIGHT{ 0.5f }; // カプセルの中心から端点までの長さ
	constexpr float SHAPE_MAX_DISTANCE{ 8.0f }; // 進める最大距離
	constexpr float SHAPE_MOVE_SPEED{ 6.0f }; // キーで動かす速さ(1秒あたり)
	constexpr float BOUNDS_MARGIN{ 0.01f }; // 木へ聞く箱を広げる長さ(PhysicsInternalConstant.hのQUERY_BOUNDS_MARGINと同じ値)
	constexpr float MAX_DELTA_TIME{ 1.0f / 30.0f }; // 1フレームで進める時間の上限(止まった後に飛びすぎないため)
	constexpr float FLOOR_TOP{ -BODY_RADIUS }; // 床の上の面の高さ
	constexpr float FLOOR_HALF_HEIGHT{ 0.5f }; // 床の厚みの半分
	constexpr float FLOOR_MARGIN{ 5.0f }; // 床を並べた範囲より外へ広げる長さ
	constexpr float HIT_POINT_RADIUS{ 0.06f }; // 当たった点を表す球の半径
	constexpr float HIT_NORMAL_LENGTH{ 0.6f }; // 法線を表す線の長さ
	constexpr float CAMERA_DISTANCE{ 14.0f };
	constexpr float CAMERA_MOVE_SPEED{ 8.0f }; // 注視点を動かす速さ(1秒あたり)
	constexpr float CAMERA_FAST_MOVE_SPEED{ 24.0f }; // Shiftを押している間の速さ
	constexpr float MOUSE_SENSITIVITY{ 0.2f * Math::DEG_TO_RAD };
	constexpr float MIN_PITCH{ -30.0f * Math::DEG_TO_RAD };
	constexpr float MAX_PITCH{ 75.0f * Math::DEG_TO_RAD };
	const Vector4 SKIPPED_COLOR{ 0.25f, 0.25f, 0.28f, 1.0f }; // 木が飛ばすBody
	const Vector4 CANDIDATE_COLOR{ 1.0f, 0.6f, 0.1f, 1.0f }; // 箱と重なって細かく調べるBody
	const Vector4 HIT_COLOR{ 0.2f, 1.0f, 0.2f, 1.0f }; // 当たったBody
	const Vector4 BOUNDS_COLOR{ 0.3f, 0.8f, 1.0f, 1.0f }; // 木へ聞く箱

	// Debug Overlayへ出す値(画面の文字の代わり)
	const DebugMetricID sweepCpuMetricID{ Debug::RegisterMetric({ "Sweep CPU", _channelID, DebugMetricUnit::Milliseconds, DebugMetricAggregation::Set, DebugMetricDisplayMode::WindowStatistics }) };
	const DebugMetricID moveCpuMetricID{ Debug::RegisterMetric({ "MoveCharacter CPU", _channelID, DebugMetricUnit::Milliseconds, DebugMetricAggregation::Set, DebugMetricDisplayMode::WindowStatistics }) };
	const DebugMetricID bodyCountMetricID{ Debug::RegisterMetric({ "Sweep All Bodies", _channelID, DebugMetricUnit::Count, DebugMetricAggregation::Set, DebugMetricDisplayMode::Current }) };
	const DebugMetricID candidateCountMetricID{ Debug::RegisterMetric({ "Sweep Candidates", _channelID, DebugMetricUnit::Count, DebugMetricAggregation::Set, DebugMetricDisplayMode::Current }) };
	const DebugMetricID startupSweepMetricID{ Debug::RegisterMetric({ "Sweep 2025 Static (startup)", _channelID, DebugMetricUnit::Milliseconds, DebugMetricAggregation::Set, DebugMetricDisplayMode::Current }) };

	// 動かないBodyを原点の周りへ並べる(描くためにテスト側でも中心を覚える)
	std::vector<Vector3> centers{};
	std::vector<BodyHandle> handles{};
	for (int z{ 0 }; z < GRID_COUNT; z++)
	{
		for (int x{ 0 }; x < GRID_COUNT; x++)
		{
			BodyDesc desc{};
			desc.shapeData = Sphere{ Vector3::Zero, BODY_RADIUS };
			desc.position = { SPACING * (static_cast<float>(x) - static_cast<float>(GRID_COUNT - 1) * 0.5f), 0.0f, SPACING * (static_cast<float>(z) - static_cast<float>(GRID_COUNT - 1) * 0.5f) };
			centers.push_back(desc.position);
			handles.push_back(Physics::CreateBody(desc));
		}
	}

	// 並べた球の下へ床を置く(上の面の高さは球の一番下と同じ)
	const float floorHalfSize{ SPACING * static_cast<float>(GRID_COUNT) * 0.5f + FLOOR_MARGIN };
	BodyDesc floorDesc{};
	floorDesc.shapeData = Box{ Vector3::Zero, { floorHalfSize, FLOOR_HALF_HEIGHT, floorHalfSize } };
	floorDesc.position = { 0.0f, FLOOR_TOP - FLOOR_HALF_HEIGHT, 0.0f };
	const BodyHandle floorBody{ Physics::CreateBody(floorDesc) };

	Vector3 shapePosition{ 1.5f, 3.0f, 1.5f }; // 動かす形の中心(球と球の間の上から始める)
	const Vector3 halfAxis{ 0.0f, SHAPE_HALF_HEIGHT, 0.0f }; // カプセルの中心から端点への向きと長さ
	CharacterMoveSetting moveSetting{}; // MoveCharacterへ渡す設定
	int directionIndex{ 0 }; // TEST_SWEEP_DIRECTIONSの番号
	bool wasHit{ false }; // 前のフレームで当たっていたか(変わったときだけログへ出す)
	BodyHandle lastHitBody{}; // 前のフレームで当たった相手
	bool isFirstFrame{ true }; // 最初のフレームは必ずログへ出す

	Camera camera{};
	float cameraYaw{ 0.0f };
	float cameraPitch{ 25.0f * Math::DEG_TO_RAD };
	Vector3 cameraTarget{ 0.0f, 1.0f, 0.0f };

	while (TSLib::ProcessMessage() && !Input::IsKeyPushed(KeyCode::Button::ESC))
	{
		TSLib::BeginFrame();

		if (Input::IsKeyPushed(KeyCode::Button::F1)) Debug::SetOverlayVisible(!Debug::IsOverlayVisible());
		if (Input::IsKeyPushed(KeyCode::Button::F4)) Debug::SelectNextOverlayChannel();
		if (Input::IsKeyPushed(KeyCode::Button::F5)) Debug::SelectPreviousOverlayChannel();

		// 右ドラッグでカメラを回す
		if (Input::IsMousePress(MouseCode::Click::RIGHT))
		{
			const Vector2Int delta{ Input::GetMouseDelta() };
			cameraYaw = Math::NormalizeAngle(cameraYaw + static_cast<float>(delta.x) * MOUSE_SENSITIVITY);
			cameraPitch = std::clamp(cameraPitch + static_cast<float>(delta.y) * MOUSE_SENSITIVITY, MIN_PITCH, MAX_PITCH);
		}

		// カメラの左右の向きに合わせて 画面の奥と右へ動くようにする
		const Quaternion yawRotation{ Quaternion::FromEuler(0.0f, cameraYaw, 0.0f) };
		const Vector3 moveForward{ yawRotation.RotateVector(Vector3::Forward) };
		const Vector3 moveRight{ yawRotation.RotateVector(Vector3::Right) };

		// W A S D : 注視点を水平に動かす  E Q : 上下に動かす  Shift : 速く動かす
		{
			Vector3 moveDirection{ Vector3::Zero };
			if (Input::IsKeyPress(KeyCode::Button::W)) moveDirection += moveForward;
			if (Input::IsKeyPress(KeyCode::Button::S)) moveDirection -= moveForward;
			if (Input::IsKeyPress(KeyCode::Button::D)) moveDirection += moveRight;
			if (Input::IsKeyPress(KeyCode::Button::A)) moveDirection -= moveRight;
			if (Input::IsKeyPress(KeyCode::Button::E)) moveDirection += Vector3::Up;
			if (Input::IsKeyPress(KeyCode::Button::Q)) moveDirection -= Vector3::Up;
			const float moveSpeed{ Input::IsKeyPress(KeyCode::Button::SHIFT) ? CAMERA_FAST_MOVE_SPEED : CAMERA_MOVE_SPEED };
			cameraTarget += moveDirection * (moveSpeed * Time::DeltaTime());
		}

		// 矢印 : 動かす形を水平に動かす  U O : 上下に動かす  G : 進む向きの切り替え
		{
			Vector3 moveDirection{ Vector3::Zero };
			if (Input::IsKeyPress(KeyCode::Button::UP)) moveDirection += moveForward;
			if (Input::IsKeyPress(KeyCode::Button::DOWN)) moveDirection -= moveForward;
			if (Input::IsKeyPress(KeyCode::Button::RIGHT)) moveDirection += moveRight;
			if (Input::IsKeyPress(KeyCode::Button::LEFT)) moveDirection -= moveRight;
			if (Input::IsKeyPress(KeyCode::Button::U)) moveDirection += Vector3::Up;
			if (Input::IsKeyPress(KeyCode::Button::O)) moveDirection -= Vector3::Up;
			if (Input::IsKeyPushed(KeyCode::Button::G)) directionIndex = (directionIndex + 1) % static_cast<int>(TEST_SWEEP_DIRECTIONS.size());

			// 動かしたい量をMoveCharacterへ渡して実際に動けた量だけ動く(並べた球と床にぶつかり面に沿って進む 重力は掛けない)
			const float deltaTime{ (std::min)(Time::DeltaTime(), MAX_DELTA_TIME) };
			const Vector3 move{ moveDirection * (SHAPE_MOVE_SPEED * deltaTime) };
			if (move.LengthSquared() > Math::EPSILON * Math::EPSILON)
			{
				const Capsule moveCapsule{ shapePosition - halfAxis, shapePosition + halfAxis, SHAPE_RADIUS };
				CharacterMoveResult moveResult{};
				const auto timing{ Debug::BeginCPUTiming(moveCpuMetricID) };
				if (Physics::MoveCharacter(moveCapsule, move, moveSetting, moveResult)) shapePosition += moveResult.movement;
			}
		}

		// Sweepを呼んで一回の時間を測る
		const TestSweepDirection& sweepDirection{ TEST_SWEEP_DIRECTIONS[directionIndex] };
		const Vector3 direction{ Vector3::Normalized(sweepDirection.direction) };
		const Capsule capsule{ shapePosition - halfAxis, shapePosition + halfAxis, SHAPE_RADIUS };
		RaycastResult hit{};
		bool isHit{ false };
		double sweepMilliseconds{ 0.0 };
		{
			const auto timing{ Debug::BeginCPUTiming(sweepCpuMetricID) };
			const auto startTime{ std::chrono::steady_clock::now() };
			isHit = Physics::Sweep(capsule, direction, SHAPE_MAX_DISTANCE, hit);
			const std::chrono::duration<double, std::milli> elapsed{ std::chrono::steady_clock::now() - startTime };
			sweepMilliseconds = elapsed.count();
		}

		// ライブラリが木へ聞く箱と同じ箱をテスト側で作る(動く前の形を囲む箱を 届く端まで動いた先も入るように広げて さらに少し広げる)
		const Vector3 shapeExtent{ SHAPE_RADIUS, SHAPE_HALF_HEIGHT + SHAPE_RADIUS, SHAPE_RADIUS };
		const Vector3 sweepMove{ direction * SHAPE_MAX_DISTANCE };
		const Vector3 margin{ BOUNDS_MARGIN, BOUNDS_MARGIN, BOUNDS_MARGIN };
		const Vector3 startMin{ shapePosition - shapeExtent };
		const Vector3 startMax{ shapePosition + shapeExtent };
		const Vector3 boundsMin{ Vector3{ (std::min)(startMin.x, startMin.x + sweepMove.x), (std::min)(startMin.y, startMin.y + sweepMove.y), (std::min)(startMin.z, startMin.z + sweepMove.z) } - margin };
		const Vector3 boundsMax{ Vector3{ (std::max)(startMax.x, startMax.x + sweepMove.x), (std::max)(startMax.y, startMax.y + sweepMove.y), (std::max)(startMax.z, startMax.z + sweepMove.z) } + margin };

		// カメラ
		const Quaternion cameraRotation{ Quaternion::FromEuler(cameraPitch, cameraYaw, 0.0f) };
		const Vector3 cameraForward{ cameraRotation.RotateVector(Vector3::Forward) };
		camera.transform.SetRotation(cameraRotation);
		camera.transform.SetPosition(cameraTarget - cameraForward * CAMERA_DISTANCE);
		Gfx::SetCamera(camera);
		Gfx::ClearScreen();

		// 並べたBodyの描画 囲む箱が木へ聞く箱と重なるBodyを数えて色を変える(1つの軸でも離れていれば重ならない)
		// 床は格子の線で描く 床を囲む箱は上の面より下にあるので 木へ聞く箱の下の端が上の面まで届いていれば候補に数える
		Gfx::DrawGrid3D({ 0.0f, FLOOR_TOP, 0.0f }, Quaternion::Identity, static_cast<unsigned int>(floorHalfSize / SPACING), SPACING, SKIPPED_COLOR);
		int candidateCount{ boundsMin.y <= FLOOR_TOP ? 1 : 0 };
		for (std::size_t i = 0; i < centers.size(); i++)
		{
			const Vector3& center{ centers[i] };
			const bool isOverlapped{
				center.x + BODY_RADIUS >= boundsMin.x && center.x - BODY_RADIUS <= boundsMax.x &&
				center.y + BODY_RADIUS >= boundsMin.y && center.y - BODY_RADIUS <= boundsMax.y &&
				center.z + BODY_RADIUS >= boundsMin.z && center.z - BODY_RADIUS <= boundsMax.z };
			if (isOverlapped) candidateCount++;
			Vector4 color{ isOverlapped ? CANDIDATE_COLOR : SKIPPED_COLOR };
			if (isHit && handles[i] == hit.body) color = HIT_COLOR;
			Gfx::DrawCapsule3D(center, center, BODY_RADIUS, color, Primitive3DStyle::DebugLine);
		}

		// 木へ聞く箱と動かす形の描画 動かす前の形は白 当たれば触れた位置の形を緑 外れたら最大距離の位置の形を灰色 当たった点に赤い球と法線
		{
			Gfx::DrawBox3D(Box{ (boundsMin + boundsMax) * 0.5f, (boundsMax - boundsMin) * 0.5f, Quaternion::Identity }, BOUNDS_COLOR);
			const Vector3 offset{ direction * (isHit ? hit.distance : SHAPE_MAX_DISTANCE) };
			const Vector4 movedColor{ isHit ? HIT_COLOR : Vector4{ 0.5f, 0.5f, 0.5f, 1.0f } };
			Gfx::DrawCapsule3D(capsule.startPos, capsule.endPos, SHAPE_RADIUS, { 1.0f, 1.0f, 1.0f, 1.0f }, Primitive3DStyle::DebugLine);
			Gfx::DrawCapsule3D(capsule.startPos + offset, capsule.endPos + offset, SHAPE_RADIUS, movedColor, Primitive3DStyle::DebugLine);
			Gfx::DrawLine3D(shapePosition, shapePosition + offset, movedColor);
			if (isHit)
			{
				Gfx::DrawCapsule3D(hit.worldPosition, hit.worldPosition, HIT_POINT_RADIUS, { 1.0f, 0.2f, 0.2f, 1.0f }, Primitive3DStyle::Fill);
				Gfx::DrawLine3D(hit.worldPosition, hit.worldPosition + hit.normal * HIT_NORMAL_LENGTH, { 1.0f, 1.0f, 0.2f, 1.0f });
			}
		}

		// Debug Overlayへ出す値
		Debug::SubmitMetric(bodyCountMetricID, static_cast<double>(centers.size() + 1)); // 並べた球と床
		Debug::SubmitMetric(candidateCountMetricID, static_cast<double>(candidateCount));
		Debug::SubmitMetric(startupSweepMetricID, _tests.manyBodySweepMilliseconds);

		// 当たったかと相手が変わったときだけログへ出す(毎フレームは出さない)
		if (isFirstFrame || isHit != wasHit || hit.body != lastHitBody)
		{
			if (isHit)
			{
				DEBUG_LOG("Sweep 向き {} : HIT  距離 {}  全Body {}  箱と重なる候補 {}  一回 {} ms\n", sweepDirection.name, hit.distance, centers.size(), candidateCount, sweepMilliseconds);
			}
			else
			{
				DEBUG_LOG("Sweep 向き {} : MISS  全Body {}  箱と重なる候補 {}  一回 {} ms\n", sweepDirection.name, centers.size(), candidateCount, sweepMilliseconds);
			}
			wasHit = isHit;
			lastHitBody = hit.body;
			isFirstFrame = false;
		}

		TSLib::EndFrame();
	}

	for (const BodyHandle handle : handles)
	{
		Physics::DestroyBody(handle);
	}
	Physics::DestroyBody(floorBody);
	TSLib::Finish();

	// 数値テストが失敗した場合は終了コードも失敗にする
	return _tests.failedCount == 0 ? 0 : 1;
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
	if (!TSLib::Initialize(L"PhysicsTest", 1280, 720)) return -1;
	Time::SetTargetFPS(60);
	App::SetCursorMode(App::CursorMode::Normal);

	// 起動時の数値テスト
	const TestResult tests{ RunPhysicsTests() };

	// Step一回の時間をDebug Overlayへ出す
	const DebugChannelID physicsChannelID{ Debug::RegisterChannel("Physics") };
	const DebugMetricID stepCpuMetricID{ Debug::RegisterMetric({ "Physics Step CPU", physicsChannelID, DebugMetricUnit::Milliseconds, DebugMetricAggregation::Set, DebugMetricDisplayMode::WindowStatistics }) };

	// 数値テストの結果はログへ出す(画面の文字は描ける量を超えるので使わない)
	if (tests.failedCount == 0)
	{
		DEBUG_LOG("STARTUP TESTS : PASS\n");
	}
	else
	{
		DEBUG_LOG_ERROR("STARTUP TESTS : FAIL {} 件  最初の失敗 {}\n", tests.failedCount, tests.firstFailure);
	}
	DEBUG_LOG("広い高さの格子(129x129) Step一回の平均 {} ms\n", tests.largeFieldStepMilliseconds);

	// 絞り込みを通したSweepだけを見る画面(trueの間は下の画面のテストを作らず描かずログも出さない)
	if (IS_QUERY_VIEW_ONLY) return RunQueryView(tests, physicsChannelID);

	std::vector<TestBody> bodies{ MakeTestBodies() };
	CreateBodies(bodies);

	bool isPaused{ false }; // Stepを止めているか
	bool isFieldCellVisible{ false }; // 高さの格子で調べている升を描くか
	int stepCount{ 0 }; // 作り直してからStepを呼んだ回数
	double lastStepMilliseconds{ 0.0 }; // 直近のStep一回の時間
	double maxStepMilliseconds{ 0.0 }; // 作り直してからの最大
	int lastContactCount{ -1 }; // 前のフレームの接触の数(変わったときだけログへ出す)
	constexpr float CONTACT_POINT_RADIUS{ 0.06f }; // 接触の点を表す球の半径
	constexpr float CONTACT_NORMAL_LENGTH{ 0.6f }; // 法線を表す線の長さ

	// 画面で動かせるSweepの形(矢印とU Oで動かす Tで球とカプセルを切り替える Gで進む向きを切り替える)
	Vector3 sweepPosition{ -3.0f, 1.5f, 3.5f }; // 動かす形の中心
	bool isSweepCapsule{ true }; // 動かす形がカプセルか(falseなら球)
	int sweepDirectionIndex{ 0 }; // TEST_SWEEP_DIRECTIONSの番号
	constexpr float SWEEP_SHAPE_RADIUS{ 0.4f }; // 動かす形の半径
	constexpr float SWEEP_SHAPE_HALF_HEIGHT{ 0.5f }; // カプセルの中心から端点までの長さ
	constexpr float SWEEP_SHAPE_MAX_DISTANCE{ 8.0f }; // 進める最大距離
	constexpr float SWEEP_SHAPE_MOVE_SPEED{ 3.0f }; // キーで動かす速さ(1秒あたり)

	// 画面で動かせるキャラクター(MoveCharacterで動かす ゲーム側がやる事をここで再現する)
	const Vector3 CHARACTER_START_POSITION{ 4.0f, 2.0f, 1.5f }; // 最初の位置(Rキーでここへ戻す)
	constexpr float CHARACTER_RADIUS{ 0.4f }; // カプセルの半径
	constexpr float CHARACTER_HALF_HEIGHT{ 0.5f }; // カプセルの中心から端点までの長さ
	constexpr float CHARACTER_MOVE_SPEED{ 3.0f }; // 歩く速さと飛ぶ速さ(1秒あたり)
	constexpr float CHARACTER_JUMP_SPEED{ 6.0f }; // 跳んだ瞬間の上向きの速さ
	constexpr float CHARACTER_MAX_DELTA_TIME{ 1.0f / 30.0f }; // 1フレームで進める時間の上限(止まった後に飛びすぎないため)
	const std::vector<float> CHARACTER_SLOPE_LIMIT_DEGREES{ 45.0f, 60.0f, 30.0f }; // Bキーで順に切り替える登れる角度
	Vector3 characterPosition{ CHARACTER_START_POSITION }; // カプセルの中心
	float characterUpVelocity{ 0.0f }; // 上向きの速さ(重力と跳ぶ力はゲーム側が持つ)
	bool isCharacterFlying{ false }; // 飛行中か(飛行中は重力を掛けない)
	int characterSlopeLimitIndex{ 0 }; // CHARACTER_SLOPE_LIMIT_DEGREESの番号
	CharacterMoveSetting characterSetting{}; // キャラクターごとに持つ設定
	CharacterMoveResult characterResult{}; // 直近のMoveCharacterの結果
	constexpr float CHARACTER_CEILING_COLOR_TIME{ 0.5f }; // 天井に当たった後に赤く描く時間(一瞬だと見えないので残す)
	float characterCeilingTimer{ 0.0f }; // 赤く描く残り時間
	bool wasCharacterGrounded{ false }; // 前のフレームで接地していたか(変わったときだけログへ出す)
	bool wasSweepHit{ false }; // 前のフレームでSweepが当たっていたか(変わったときだけログへ出す)
	BodyHandle lastSweepBody{}; // 前のフレームでSweepが当たった相手

	// 画面で動かせる通知用のトリガー(Sweepの形と同じ位置へ毎フレーム動かす 触れている相手がいる間は黄色で描く)
	constexpr float EVENT_TRIGGER_RADIUS{ 0.6f }; // トリガーの球の半径
	constexpr std::uint64_t EVENT_TRIGGER_USER_DATA{ 9001 }; // 通知の中でトリガーを見分ける値
	BodyDesc eventTriggerDesc{};
	eventTriggerDesc.shapeData = Sphere{ Vector3::Zero, EVENT_TRIGGER_RADIUS };
	eventTriggerDesc.position = sweepPosition;
	eventTriggerDesc.motionType = MotionType::Kinematic;
	eventTriggerDesc.isTrigger = true;
	eventTriggerDesc.userData = EVENT_TRIGGER_USER_DATA;
	const BodyHandle eventTrigger{ Physics::CreateBody(eventTriggerDesc) };
	int eventTriggerTouchCount{ 0 }; // トリガーに今触れている相手の数(Beginで増やしEndで減らす)

	// キャラクターが物を押すためのBody(MoveCharacterは問い合わせだけでBodyを持たないので Dynamicからはキャラクターが見えない)
	// キャラクターと同じ位置へ毎フレーム動かすKinematicのカプセルを置き 動いた速さを持たせると 触れたDynamicが押される
	constexpr float CHARACTER_PUSH_MARGIN{ 0.05f }; // 押すBodyの半径をキャラクターより大きくする量(skinWidthの隙間を越えて相手に触れるため)
	BodyDesc characterPushDesc{};
	characterPushDesc.shapeData = Capsule{ { 0.0f, -CHARACTER_HALF_HEIGHT, 0.0f }, { 0.0f, CHARACTER_HALF_HEIGHT, 0.0f }, CHARACTER_RADIUS + CHARACTER_PUSH_MARGIN };
	characterPushDesc.position = characterPosition;
	characterPushDesc.motionType = MotionType::Kinematic;
	const BodyHandle characterPushBody{ Physics::CreateBody(characterPushDesc) };
	characterSetting.ignoreBody = characterPushBody; // 自分の押すBodyを壁として調べない
	constexpr std::array<float, 3> CHARACTER_STEP_HEIGHTS{ 0.3f, 0.6f, 0.0f }; // Cキーで切り替える登れる段の高さ(0は段を登る処理をしない)
	int characterStepHeightIndex{ 0 }; // 今使っている段の高さの番号
	characterSetting.stepHeight = CHARACTER_STEP_HEIGHTS[characterStepHeightIndex];
	bool isStayLogEnabled{ false }; // 触れ続けている通知を出してログへ書くか(毎Step出るので普段は切る)

	// 注視点の周りを回るカメラ(注視点はキーで動かせる)
	Camera camera{};
	float cameraYaw{ 0.0f };
	float cameraPitch{ 15.0f * Math::DEG_TO_RAD };
	Vector3 cameraTarget{ 0.0f, 2.0f, 0.0f };
	constexpr float CAMERA_DISTANCE{ 14.0f };
	constexpr float CAMERA_MOVE_SPEED{ 8.0f }; // 注視点を動かす速さ(1秒あたり)
	constexpr float CAMERA_FAST_MOVE_SPEED{ 24.0f }; // Shiftを押している間の速さ
	constexpr float MOUSE_SENSITIVITY{ 0.2f * Math::DEG_TO_RAD };
	constexpr float MIN_PITCH{ -30.0f * Math::DEG_TO_RAD };
	constexpr float MAX_PITCH{ 75.0f * Math::DEG_TO_RAD };

	while (TSLib::ProcessMessage() && !Input::IsKeyPushed(KeyCode::Button::ESC))
	{
		TSLib::BeginFrame();

		// 右ドラッグでカメラを回す
		if (Input::IsMousePress(MouseCode::Click::RIGHT))
		{
			const Vector2Int delta{ Input::GetMouseDelta() };
			cameraYaw = Math::NormalizeAngle(cameraYaw + static_cast<float>(delta.x) * MOUSE_SENSITIVITY);
			cameraPitch = std::clamp(cameraPitch + static_cast<float>(delta.y) * MOUSE_SENSITIVITY, MIN_PITCH, MAX_PITCH);
		}

		// W A S D : 注視点を水平に動かす  E Q : 上下に動かす  Shift : 速く動かす
		{
			// カメラの左右の向きだけを使い 見上げていても水平に進むようにする
			const Quaternion yawRotation{ Quaternion::FromEuler(0.0f, cameraYaw, 0.0f) };
			const Vector3 moveForward{ yawRotation.RotateVector(Vector3::Forward) };
			const Vector3 moveRight{ yawRotation.RotateVector(Vector3::Right) };

			Vector3 moveDirection{ Vector3::Zero };
			if (Input::IsKeyPress(KeyCode::Button::W)) moveDirection += moveForward;
			if (Input::IsKeyPress(KeyCode::Button::S)) moveDirection -= moveForward;
			if (Input::IsKeyPress(KeyCode::Button::D)) moveDirection += moveRight;
			if (Input::IsKeyPress(KeyCode::Button::A)) moveDirection -= moveRight;
			if (Input::IsKeyPress(KeyCode::Button::E)) moveDirection += Vector3::Up;
			if (Input::IsKeyPress(KeyCode::Button::Q)) moveDirection -= Vector3::Up;

			const float moveSpeed{ Input::IsKeyPress(KeyCode::Button::SHIFT) ? CAMERA_FAST_MOVE_SPEED : CAMERA_MOVE_SPEED };
			cameraTarget += moveDirection * (moveSpeed * Time::DeltaTime());
		}

		// 矢印 : Sweepの形を水平に動かす  U O : 上下に動かす  T : 球とカプセルの切り替え  G : 進む向きの切り替え
		{
			// カメラの左右の向きに合わせて 画面の奥と右へ動くようにする
			const Quaternion yawRotation{ Quaternion::FromEuler(0.0f, cameraYaw, 0.0f) };
			const Vector3 moveForward{ yawRotation.RotateVector(Vector3::Forward) };
			const Vector3 moveRight{ yawRotation.RotateVector(Vector3::Right) };

			Vector3 moveDirection{ Vector3::Zero };
			if (Input::IsKeyPress(KeyCode::Button::UP)) moveDirection += moveForward;
			if (Input::IsKeyPress(KeyCode::Button::DOWN)) moveDirection -= moveForward;
			if (Input::IsKeyPress(KeyCode::Button::RIGHT)) moveDirection += moveRight;
			if (Input::IsKeyPress(KeyCode::Button::LEFT)) moveDirection -= moveRight;
			if (Input::IsKeyPress(KeyCode::Button::U)) moveDirection += Vector3::Up;
			if (Input::IsKeyPress(KeyCode::Button::O)) moveDirection -= Vector3::Up;
			sweepPosition += moveDirection * (SWEEP_SHAPE_MOVE_SPEED * Time::DeltaTime());

			if (Input::IsKeyPushed(KeyCode::Button::T)) isSweepCapsule = !isSweepCapsule;
			if (Input::IsKeyPushed(KeyCode::Button::G)) sweepDirectionIndex = (sweepDirectionIndex + 1) % static_cast<int>(TEST_SWEEP_DIRECTIONS.size());
		}

		// I J K L : キャラクターを水平に動かす  M : 跳ぶ  F : 飛行の切り替え(飛行中は Y H で上下)
		// B : 登れる角度の切り替え  V : 坂の制限を使うかの切り替え
		{
			// カメラの左右の向きに合わせて 画面の奥と右へ動くようにする
			const Quaternion yawRotation{ Quaternion::FromEuler(0.0f, cameraYaw, 0.0f) };
			const Vector3 moveForward{ yawRotation.RotateVector(Vector3::Forward) };
			const Vector3 moveRight{ yawRotation.RotateVector(Vector3::Right) };
			const float deltaTime{ (std::min)(Time::DeltaTime(), CHARACTER_MAX_DELTA_TIME) };

			// 登れる段の高さを切り替える
			if (Input::IsKeyPushed(KeyCode::Button::C))
			{
				characterStepHeightIndex = (characterStepHeightIndex + 1) % static_cast<int>(CHARACTER_STEP_HEIGHTS.size());
				characterSetting.stepHeight = CHARACTER_STEP_HEIGHTS[characterStepHeightIndex];
				DEBUG_LOG("登れる段の高さ : {}\n", characterSetting.stepHeight);
			}
			const bool isSettingKeyPushed{ Input::IsKeyPushed(KeyCode::Button::F) || Input::IsKeyPushed(KeyCode::Button::V) || Input::IsKeyPushed(KeyCode::Button::B) };
			if (Input::IsKeyPushed(KeyCode::Button::F))
			{
				isCharacterFlying = !isCharacterFlying;
				characterUpVelocity = 0.0f;
			}
			if (Input::IsKeyPushed(KeyCode::Button::V)) characterSetting.isSlopeLimitEnabled = !characterSetting.isSlopeLimitEnabled;
			if (Input::IsKeyPushed(KeyCode::Button::B))
			{
				characterSlopeLimitIndex = (characterSlopeLimitIndex + 1) % static_cast<int>(CHARACTER_SLOPE_LIMIT_DEGREES.size());
				characterSetting.slopeLimit = CHARACTER_SLOPE_LIMIT_DEGREES[characterSlopeLimitIndex] * Math::DEG_TO_RAD;
			}
			// 設定を変えたときだけ今の設定をログへ出す(画面の文字は描ける量を超えるので使わない)
			if (isSettingKeyPushed)
			{
				DEBUG_LOG("Character 設定 : {}  登れる角度 {} 度  坂の制限 {}\n", isCharacterFlying ? "FLY" : "WALK",
					CHARACTER_SLOPE_LIMIT_DEGREES[characterSlopeLimitIndex], characterSetting.isSlopeLimitEnabled ? "ON" : "OFF");
			}

			Vector3 moveDirection{ Vector3::Zero };
			if (Input::IsKeyPress(KeyCode::Button::I)) moveDirection += moveForward;
			if (Input::IsKeyPress(KeyCode::Button::K)) moveDirection -= moveForward;
			if (Input::IsKeyPress(KeyCode::Button::L)) moveDirection += moveRight;
			if (Input::IsKeyPress(KeyCode::Button::J)) moveDirection -= moveRight;

			if (isCharacterFlying)
			{
				// 飛行中は重力を掛けず キーで上下に動く
				if (Input::IsKeyPress(KeyCode::Button::Y)) moveDirection += Vector3::Up;
				if (Input::IsKeyPress(KeyCode::Button::H)) moveDirection -= Vector3::Up;
			}
			else
			{
				// 接地している時だけ跳べる 重力はMoveCharacterが掛けないのでここで速さへ足す
				if (characterResult.isGrounded && Input::IsKeyPushed(KeyCode::Button::M)) characterUpVelocity = CHARACTER_JUMP_SPEED;
				characterUpVelocity += Physics::GetGravity().y * deltaTime;
			}

			// このフレームで動きたい量(水平の移動と 上向きの速さの分)
			Vector3 characterMove{ moveDirection * (CHARACTER_MOVE_SPEED * deltaTime) };
			if (!isCharacterFlying) characterMove += Vector3::Up * (characterUpVelocity * deltaTime);

			// 今の位置のカプセルと動きたい量を渡し 返ってきた動けた量だけ位置を進める
			const Vector3 characterHalfAxis{ 0.0f, CHARACTER_HALF_HEIGHT, 0.0f };
			const Capsule characterCapsule{ characterPosition - characterHalfAxis, characterPosition + characterHalfAxis, CHARACTER_RADIUS };
			const bool isCharacterMoved{ Physics::MoveCharacter(characterCapsule, characterMove, characterSetting, characterResult) };
			if (isCharacterMoved) characterPosition += characterResult.movement;

			// 押すBodyをキャラクターの位置へ合わせ このフレームで動けた速さを持たせる(速さがないと相手へ力積が伝わらず 位置の押し戻しだけになる)
			Physics::SetPosition(characterPushBody, characterPosition);
			Physics::SetVelocity(characterPushBody, isCharacterMoved && deltaTime > 0.0f ? characterResult.movement / deltaTime : Vector3::Zero);

			// 接地したら落ちる速さを0へ戻す(戻さないと立っている間も速さが増え続ける)
			if (characterResult.isGrounded && characterUpVelocity < 0.0f) characterUpVelocity = 0.0f;

			// 天井に当たったら上向きの速さを0へ戻す(戻さないと重力で速さが尽きるまで天井に張り付く)
			characterCeilingTimer = (std::max)(characterCeilingTimer - deltaTime, 0.0f);
			if (characterResult.isCeilingHit)
			{
				if (characterUpVelocity > 0.0f)
				{
					DEBUG_LOG("Character : 天井に当たった  上向きの速さ {} を0へ戻す\n", characterUpVelocity);
					characterUpVelocity = 0.0f;
				}
				characterCeilingTimer = CHARACTER_CEILING_COLOR_TIME;
			}

			// 接地が変わったときだけログへ出す
			if (characterResult.isGrounded != wasCharacterGrounded)
			{
				DEBUG_LOG("Character : {}  位置({}, {}, {})  地面の法線({}, {}, {})\n", characterResult.isGrounded ? "接地" : "空中",
					characterPosition.x, characterPosition.y, characterPosition.z,
					characterResult.groundNormal.x, characterResult.groundNormal.y, characterResult.groundNormal.z);
				wasCharacterGrounded = characterResult.isGrounded;
			}
		}

		// Space : 一時停止の切り替え
		if (Input::IsKeyPushed(KeyCode::Button::SPACE)) isPaused = !isPaused;
		// N : 一時停止中に一回だけ進める
		bool isStepOnceRequested{ isPaused && Input::IsKeyPushed(KeyCode::Button::N) };
		// F1 : Debug Overlayの切り替え
		if (Input::IsKeyPushed(KeyCode::Button::F1)) Debug::SetOverlayVisible(!Debug::IsOverlayVisible());
		if (Input::IsKeyPushed(KeyCode::Button::F4)) Debug::SelectNextOverlayChannel();
		if (Input::IsKeyPushed(KeyCode::Button::F5)) Debug::SelectPreviousOverlayChannel();
		// F7 : 高さの格子で調べている升の表示の切り替え
		if (Input::IsKeyPushed(KeyCode::Button::F7)) isFieldCellVisible = !isFieldCellVisible;
		// F8 : 触れ続けている通知を出すかの切り替え(出している間はログにも出す)
		if (Input::IsKeyPushed(KeyCode::Button::F8))
		{
			isStayLogEnabled = !isStayLogEnabled;
			Physics::SetContactStayEventEnabled(isStayLogEnabled);
			DEBUG_LOG("通知 : Stay {}\n", isStayLogEnabled ? "ON" : "OFF");
		}
		// R : 全て破棄して作り直す(破棄と番号の再利用も通る)
		if (Input::IsKeyPushed(KeyCode::Button::R))
		{
			DestroyBodies(bodies);
			CreateBodies(bodies);
			stepCount = 0;
			lastStepMilliseconds = 0.0;
			maxStepMilliseconds = 0.0;
			// キャラクターも最初の位置へ戻す
			characterPosition = CHARACTER_START_POSITION;
			characterUpVelocity = 0.0f;
		}

		// 通知用のトリガーをSweepの形と同じ位置へ動かす
		Physics::SetPosition(eventTrigger, sweepPosition);

		// 固定更新(ゲーム側がStepを呼ぶ形をそのまま再現する)
		while (Time::IsFixedUpdateRequired())
		{
			if (!isPaused || isStepOnceRequested)
			{
				const auto timing{ Debug::BeginCPUTiming(stepCpuMetricID) };
				const auto startTime{ std::chrono::steady_clock::now() };
				Physics::Step(Time::FixedDeltaTime());
				const std::chrono::duration<double, std::milli> elapsed{ std::chrono::steady_clock::now() - startTime };

				lastStepMilliseconds = elapsed.count();
				maxStepMilliseconds = (std::max)(maxStepMilliseconds, lastStepMilliseconds);
				stepCount++;
				isStepOnceRequested = false;
			}
			Time::ConsumeFixedTime();
		}

		// 溜まった通知を読む(Stepが1フレームに何回呼ばれても全部ここで受け取れる) 読み終わったら空にする
		for (const ContactEvent& contactEvent : Physics::GetContactEvents())
		{
			// 名前は画面に置いたBodyから探す(作り直す前のBodyは見つからないので userData も出す)
			const char* nameA{ contactEvent.userDataA == EVENT_TRIGGER_USER_DATA ? "trigger" : "-" };
			const char* nameB{ contactEvent.userDataB == EVENT_TRIGGER_USER_DATA ? "trigger" : "-" };
			for (const TestBody& body : bodies)
			{
				if (body.handle == contactEvent.bodyA) nameA = body.name;
				if (body.handle == contactEvent.bodyB) nameB = body.name;
			}

			// トリガーに触れている相手の数を数える
			const bool isTriggerEvent{ contactEvent.userDataA == EVENT_TRIGGER_USER_DATA || contactEvent.userDataB == EVENT_TRIGGER_USER_DATA };
			if (isTriggerEvent && contactEvent.type == ContactEventKind::Begin) eventTriggerTouchCount++;
			if (isTriggerEvent && contactEvent.type == ContactEventKind::End) eventTriggerTouchCount--;

			if (contactEvent.type == ContactEventKind::Begin)
			{
				DEBUG_LOG("通知 Begin : {} と {}  (userData {} と {})\n", nameA, nameB, contactEvent.userDataA, contactEvent.userDataB);
			}
			if (contactEvent.type == ContactEventKind::End)
			{
				DEBUG_LOG("通知 End   : {} と {}  (userData {} と {})\n", nameA, nameB, contactEvent.userDataA, contactEvent.userDataB);
			}
			if (contactEvent.type == ContactEventKind::Stay && isStayLogEnabled)
			{
				DEBUG_LOG("通知 Stay  : {} と {}\n", nameA, nameB);
			}
		}
		Physics::ClearContactEvents();

		// カメラ
		const Quaternion cameraRotation{ Quaternion::FromEuler(cameraPitch, cameraYaw, 0.0f) };
		const Vector3 cameraForward{ cameraRotation.RotateVector(Vector3::Forward) };
		camera.transform.SetRotation(cameraRotation);
		camera.transform.SetPosition(cameraTarget - cameraForward * CAMERA_DISTANCE);

		Gfx::SetCamera(camera);
		Gfx::ClearScreen();

		// 形状の描画
		for (const TestBody& body : bodies)
		{
			const BodyState state{ Physics::GetState(body.handle) };
			const Vector4 color{ body.color };
			std::visit([&state, color](const auto& _shape) { DrawShape(_shape, state, color); }, body.desc.shapeData);
		}

		// F7 : 形の範囲が重なっている升(高さの格子が実際に調べる升)を赤い枠で描く
		if (isFieldCellVisible)
		{
			for (const TestBody& body : bodies)
			{
				const BodyState state{ Physics::GetState(body.handle) };
				const TestRangeXZ range{ std::visit([&state](const auto& _shape) { return GetTestRangeXZ(_shape, state); }, body.desc.shapeData) };
				DrawOverlappedFieldCells(range, { 1.0f, 0.2f, 0.2f, 1.0f });
			}
		}

		// 接触の点(赤い球)と法線(黄色い線 A->B)の描画 Stepの後に一覧を読む
		const std::span<const BodyToBodyResult> contacts{ Physics::GetContacts() };
		for (const BodyToBodyResult& contact : contacts)
		{
			const ShapeToShapeResult& shapeResult{ contact.shapeToShapeResult };
			for (int i = 0; i < shapeResult.pointCount; i++)
			{
				const Vector3 point{ shapeResult.points[i].worldPosition };
				Gfx::DrawCapsule3D(point, point, CONTACT_POINT_RADIUS, { 1.0f, 0.2f, 0.2f, 1.0f }, Primitive3DStyle::Fill);
				Gfx::DrawLine3D(point, point + shapeResult.normal * CONTACT_NORMAL_LENGTH, { 1.0f, 1.0f, 0.2f, 1.0f });
			}
		}

		// Rayの描画 当たれば始点から当たった点まで緑 外れたら最大距離まで灰色 当たった点に球と法線(黄色い線)
		for (const TestRay& ray : TEST_RAYS)
		{
			const Vector3 rayDirection{ Vector3::Normalized(ray.direction) };
			const Vector3 rayEnd{ ray.origin + rayDirection * ray.maxDistance };
			RaycastResult rayHit{};
			const bool isRayHit{ Physics::Raycast(ray.origin, ray.direction, ray.maxDistance, rayHit) };
			if (isRayHit)
			{
				Gfx::DrawLine3D(ray.origin, rayHit.worldPosition, { 0.2f, 1.0f, 0.2f, 1.0f });
				Gfx::DrawCapsule3D(rayHit.worldPosition, rayHit.worldPosition, CONTACT_POINT_RADIUS, { 0.2f, 1.0f, 0.2f, 1.0f }, Primitive3DStyle::Fill);
				Gfx::DrawLine3D(rayHit.worldPosition, rayHit.worldPosition + rayHit.normal * CONTACT_NORMAL_LENGTH, { 1.0f, 1.0f, 0.2f, 1.0f });
			}
			else
			{
				Gfx::DrawLine3D(ray.origin, rayEnd, { 0.5f, 0.5f, 0.5f, 1.0f });
			}

			// F7 : Rayが最大距離まで進む間に調べる升を赤い枠で 当たった三角形を黄色で描く
			if (isFieldCellVisible)
			{
				constexpr float RANGE_MARGIN{ FIELD_CELL_SIZE * 0.001f }; // ライブラリの中と同じ広げ方
				const TestRangeXZ rayRange{ true,
					(std::min)(ray.origin.x, rayEnd.x) - RANGE_MARGIN, (std::max)(ray.origin.x, rayEnd.x) + RANGE_MARGIN,
					(std::min)(ray.origin.z, rayEnd.z) - RANGE_MARGIN, (std::max)(ray.origin.z, rayEnd.z) + RANGE_MARGIN };
				DrawOverlappedFieldCells(rayRange, { 1.0f, 0.2f, 0.2f, 1.0f });
				if (isRayHit) DrawHitFieldTriangle(rayHit.worldPosition, { 1.0f, 1.0f, 0.2f, 1.0f });
			}
		}

		// Sweepの描画 動かす前の形は白 当たれば触れた位置の形を緑 外れたら最大距離の位置の形を灰色 当たった点に赤い球と法線(黄色い線)
		const TestSweepDirection& sweepDirection{ TEST_SWEEP_DIRECTIONS[sweepDirectionIndex] };
		const Vector3 sweepHalfAxis{ 0.0f, isSweepCapsule ? SWEEP_SHAPE_HALF_HEIGHT : 0.0f, 0.0f }; // 球は端点を中心に重ねる
		const Capsule sweepCapsule{ sweepPosition - sweepHalfAxis, sweepPosition + sweepHalfAxis, SWEEP_SHAPE_RADIUS };
		RaycastResult sweepHit{};
		bool isSweepHit{ false };
		if (isSweepCapsule) isSweepHit = Physics::Sweep(sweepCapsule, sweepDirection.direction, SWEEP_SHAPE_MAX_DISTANCE, sweepHit);
		else isSweepHit = Physics::Sweep(Sphere{ sweepPosition, SWEEP_SHAPE_RADIUS }, sweepDirection.direction, SWEEP_SHAPE_MAX_DISTANCE, sweepHit);
		{
			// 当たれば触れた距離まで 外れたら最大距離まで進めた位置
			const Vector3 sweepOffset{ Vector3::Normalized(sweepDirection.direction) * (isSweepHit ? sweepHit.distance : SWEEP_SHAPE_MAX_DISTANCE) };
			const Vector4 sweepColor{ isSweepHit ? Vector4{ 0.2f, 1.0f, 0.2f, 1.0f } : Vector4{ 0.5f, 0.5f, 0.5f, 1.0f } };

			Gfx::DrawCapsule3D(sweepCapsule.startPos, sweepCapsule.endPos, SWEEP_SHAPE_RADIUS, { 1.0f, 1.0f, 1.0f, 1.0f }, Primitive3DStyle::DebugLine);
			Gfx::DrawCapsule3D(sweepCapsule.startPos + sweepOffset, sweepCapsule.endPos + sweepOffset, SWEEP_SHAPE_RADIUS, sweepColor, Primitive3DStyle::DebugLine);
			Gfx::DrawLine3D(sweepPosition, sweepPosition + sweepOffset, sweepColor);
			if (isSweepHit)
			{
				Gfx::DrawCapsule3D(sweepHit.worldPosition, sweepHit.worldPosition, CONTACT_POINT_RADIUS, { 1.0f, 0.2f, 0.2f, 1.0f }, Primitive3DStyle::Fill);
				Gfx::DrawLine3D(sweepHit.worldPosition, sweepHit.worldPosition + sweepHit.normal * CONTACT_NORMAL_LENGTH, { 1.0f, 1.0f, 0.2f, 1.0f });
			}
		}

		// 通知用のトリガーの描画 触れている相手がいる間は黄色 いない間は紫
		{
			const Vector4 eventTriggerColor{ eventTriggerTouchCount > 0 ? Vector4{ 1.0f, 1.0f, 0.2f, 1.0f } : Vector4{ 0.8f, 0.4f, 1.0f, 1.0f } };
			Gfx::DrawCapsule3D(sweepPosition, sweepPosition, EVENT_TRIGGER_RADIUS, eventTriggerColor, Primitive3DStyle::DebugLine);
		}

		// キャラクターの描画 天井に当たった後しばらくは赤 接地している時は緑 空中は水色 接地している時は足元に地面の法線(黄色い線)
		{
			const Vector3 characterHalfAxis{ 0.0f, CHARACTER_HALF_HEIGHT, 0.0f };
			Vector4 characterColor{ characterResult.isGrounded ? Vector4{ 0.2f, 1.0f, 0.2f, 1.0f } : Vector4{ 0.3f, 0.8f, 1.0f, 1.0f } };
			if (characterCeilingTimer > 0.0f) characterColor = { 1.0f, 0.2f, 0.2f, 1.0f };
			Gfx::DrawCapsule3D(characterPosition - characterHalfAxis, characterPosition + characterHalfAxis, CHARACTER_RADIUS, characterColor, Primitive3DStyle::DebugLine);
			if (characterResult.isGrounded)
			{
				// カプセルの一番下の点
				const Vector3 characterFoot{ characterPosition - characterHalfAxis - Vector3::Up * CHARACTER_RADIUS };
				Gfx::DrawLine3D(characterFoot, characterFoot + characterResult.groundNormal * CONTACT_NORMAL_LENGTH, { 1.0f, 1.0f, 0.2f, 1.0f });
			}
		}

		// 接触の数が変わったときだけログへ出す(毎フレームは出さない)
		const int contactCount{ static_cast<int>(contacts.size()) };
		if (contactCount != lastContactCount)
		{
			DEBUG_LOG("接触の数 : {}\n", contactCount);
			for (const BodyToBodyResult& contact : contacts)
			{
				const ShapeToShapeResult& shapeResult{ contact.shapeToShapeResult };
				if (shapeResult.pointCount <= 0) continue;
				const CollisionPoint& point{ shapeResult.points[0] };
				DEBUG_LOG("  法線({}, {}, {})  深さ {}  点({}, {}, {})\n",
					shapeResult.normal.x, shapeResult.normal.y, shapeResult.normal.z, point.depth,
					point.worldPosition.x, point.worldPosition.y, point.worldPosition.z);
			}
			lastContactCount = contactCount;
		}

		// Sweepの結果は 当たったかと相手が変わったときだけログへ出す(画面の文字は描ける量を超えるので使わない)
		if (isSweepHit != wasSweepHit || sweepHit.body != lastSweepBody)
		{
			// 当たった相手の名前は画面に置いたBodyから探す
			const char* sweepBodyName{ "-" };
			for (const TestBody& body : bodies)
			{
				if (isSweepHit && body.handle == sweepHit.body) sweepBodyName = body.name;
			}
			if (isSweepHit)
			{
				DEBUG_LOG("Sweep {} 向き {} : HIT  距離 {}  法線({}, {}, {})  相手 {}\n", isSweepCapsule ? "capsule" : "sphere", sweepDirection.name,
					sweepHit.distance, sweepHit.normal.x, sweepHit.normal.y, sweepHit.normal.z, sweepBodyName);
			}
			else
			{
				DEBUG_LOG("Sweep {} 向き {} : MISS\n", isSweepCapsule ? "capsule" : "sphere", sweepDirection.name);
			}
			wasSweepHit = isSweepHit;
			lastSweepBody = sweepHit.body;
		}

		TSLib::EndFrame();
	}

	DestroyBodies(bodies);
	Physics::DestroyBody(eventTrigger);
	TSLib::Finish();

	// 数値テストが失敗した場合は終了コードも失敗にする
	return tests.failedCount == 0 ? 0 : 1;
}
