#include <chrono>
#include <cstdint>
#include <string>
#include <thread>
#include "../Src/Facade/TSLib.h"
#include "../Src/Facade/Param.h"
#include "../Src/File/JSONParser.h" // テストの中でJSONを文字列から作るために内部の部品を直接使う

namespace
{
	constexpr int SAME_LOG_COUNT{ 100 }; // 同じ警告をまとめて出す回数
	constexpr int MANY_LOG_COUNT{ 1200 }; // ログの上限の1000件を超えさせる数
	constexpr int HEAVY_MILLISECONDS{ 100 }; // わざと重くする時間
	constexpr float SEE_INTERVAL{ 4.0f }; // 自動の敵が見つける 見失うを切り替える秒
	constexpr float START_DISTANCE{ 10.0f }; // 自動の敵が見つけた時の距離
	constexpr float ATTACK_SECONDS{ 1.0f }; // 攻撃1回の秒

	// 見えたら追って攻撃し見えていなければ巡回する木
	const char* ENEMY_TREE{ R"({
		"blackboard" : { "canSeeTarget" : false, "distance" : 10.0, "targetPosition" : [ 0, 0, 0 ] },
		"root" : {
			"type" : "Selector",
			"children" : [
				{
					"type" : "Sequence",
					"condition" : { "key" : "canSeeTarget", "compare" : "==", "value" : true, "abort" : "Both" },
					"children" : [
						{ "type" : "Action", "name" : "MoveToTarget" },
						{ "type" : "Action", "name" : "Attack" }
					]
				},
				{ "type" : "Action", "name" : "Patrol" }
			]
		}
	})" };
}

// Paramの画面で値を変えるための敵の代わり
class TestEnemy
{
public:
	TS_CLASS(TestEnemy)

	// 攻撃の強さの選択肢
	enum class Power { Weak, Normal, Strong };

	TestEnemy(const char* _name, const Vector3& _position, bool _isAuto) : name{ _name }, position{ _position }, isAuto{ _isAuto } {}
	~TestEnemy() = default;

	TestEnemy(const TestEnemy& _other) = delete;
	TestEnemy& operator=(const TestEnemy& _other) = delete;

	// 個体を作る 敵のポインタを行動の関数へ渡す値にする
	bool Initialize(BehaviorTreeHandle _tree)
	{
		agent = AI::CreateAgent(_tree, reinterpret_cast<std::uint64_t>(this));
		if (!agent.IsValid()) return false;

		blackboard = AI::GetAgentBlackboard(agent);
		seeKey = AI::FindBlackboardKey(blackboard, "canSeeTarget");
		distanceKey = AI::FindBlackboardKey(blackboard, "distance");
		Param::Register(this);
		return true;
	}

	// 個体と登録を片付ける
	void Finish()
	{
		Param::Unregister(this);
		AI::DestroyAgent(agent);
	}

	// 木を1回進める
	void Update(float _deltaTime)
	{
		// 自動の敵だけ値を書く 手で変える敵は画面から変えた値がそのまま残る
		if (isAuto)
		{
			seeTime += _deltaTime;
			if (seeTime >= SEE_INTERVAL)
			{
				seeTime = 0.0f;
				canSee = !canSee;
				AI::SetBlackboardBool(blackboard, seeKey, canSee);
				AI::SetBlackboardFloat(blackboard, distanceKey, START_DISTANCE);
			}
		}

		AI::UpdateAgent(agent, _deltaTime);
		AI::SetAgentDebugInfo(agent, name, position, radius);
	}

	// 敵の代わりの球を描く
	void Draw() const
	{
		Transform transform{};
		transform.SetPosition(position);
		transform.SetScale(Vector3{ radius, radius, radius });
		Gfx::DrawSphere3D(transform, color);
	}

	// 距離を縮める 攻撃が届く所まで来たら成功
	BehaviorStatus MoveToTarget(float _deltaTime)
	{
		float distance{ 0.0f };
		AI::GetBlackboardFloat(blackboard, distanceKey, distance);
		if (distance <= attackDistance) return BehaviorStatus::Success;

		if (isAuto) AI::SetBlackboardFloat(blackboard, distanceKey, distance - speed * _deltaTime);
		return BehaviorStatus::Running;
	}

	// 決めた秒だけ続いて成功する 中断されたら時間を戻す
	BehaviorStatus Attack(float _deltaTime, bool _isAborted)
	{
		attackTime += _deltaTime;
		if (!_isAborted && attackTime < ATTACK_SECONDS) return BehaviorStatus::Running;

		attackTime = 0.0f;
		return BehaviorStatus::Success;
	}

	// Paramの画面のボタンから呼ばれる
	void WriteLog()
	{
		DEBUG_LOG("{} : speed {} attackDistance {} power {}\n", name, speed, attackDistance, static_cast<int>(power));
	}

private:
	TS_PARAM_RANGE(float, speed, 0.0f, 10.0f, 4.0f)
	TS_PARAM_RANGE(float, radius, 0.2f, 2.0f, 1.0f)
	TS_PARAM(float, attackDistance, 2.0f)
	TS_PARAM_COLOR(color, 1.0f, 0.4f, 0.4f, 1.0f)
	TS_PARAM_ENUM(Power, power, Power::Normal, "弱い", "普通", "強い")
	TS_PARAM(Curve, sizeCurve, CurvePreset::Create(CurvePresetKind::Smooth, { 0.0f, 0.0f }, { 1.0f, 1.0f })) // カーブの編集画面を確かめる欄
	TS_BUTTON(WriteLog)

private:
	BehaviorAgentHandle agent{}; // 木を実行する個体
	BlackboardHandle blackboard{}; // 個体の自分用のBlackboard
	const char* name{ "" }; // 画面に出す名前
	Vector3 position{}; // 球を出す位置
	int seeKey{ -1 }; // 見えているかのキーの番号
	int distanceKey{ -1 }; // 距離のキーの番号
	float seeTime{ 0.0f }; // 最後に切り替えてからの秒
	float attackTime{ 0.0f }; // 攻撃を始めてからの秒
	bool canSee{ false }; // 自動の敵が見つけているか
	bool isAuto{ false }; // 自分でBlackboardへ書くか
};

namespace
{
	// 行動の関数へ渡された値から敵を取り出す
	TestEnemy* ToEnemy(const BehaviorActionContext& _context)
	{
		return reinterpret_cast<TestEnemy*>(_context.userData);
	}

	// 行動の登録と木の作成をまとめて行う
	BehaviorTreeHandle CreateEnemyTree()
	{
		AI::RegisterAction("MoveToTarget", [](const BehaviorActionContext& _context) { return ToEnemy(_context)->MoveToTarget(_context.deltaTime); });
		AI::RegisterAction("Attack", [](const BehaviorActionContext& _context) { return ToEnemy(_context)->Attack(_context.deltaTime, _context.isAborted); });
		AI::RegisterAction("Patrol", [](const BehaviorActionContext&) { return BehaviorStatus::Running; });

		JSONDocument document{};
		std::string error{};
		if (!JSONParser::Parse(ENEMY_TREE, document, error))
		{
			DEBUG_LOG_ERROR("木のJSONの解析に失敗しました Reason : {}\n", error);
			return {};
		}
		return AI::CreateBehaviorTree(document);
	}

	// ConsoleとProfilerを試すボタンの窓を出す
	void DrawTestWindow(bool& _isRepeating, bool& _isGraphicsWarning, int& _logNumber)
	{
		DebugUI::Window("テスト用のボタン", [&_isRepeating, &_isGraphicsWarning, &_logNumber]()
			{
				if (DebugUI::Button("情報を1件")) DEBUG_LOG("情報のログ {}\n", ++_logNumber);
				if (DebugUI::Button("警告を1件")) DEBUG_LOG_WARNING("警告のログ {}\n", ++_logNumber);
				if (DebugUI::Button("エラーを1件")) DEBUG_LOG_ERROR("エラーのログ {}\n", ++_logNumber);
				if (DebugUI::Button("同じ警告を100回"))
				{
					for (int i{ 0 }; i < SAME_LOG_COUNT; i++)
					{
						DEBUG_LOG_WARNING("同じ警告\n");
					}
				}
				if (DebugUI::Button("違うログを1200件"))
				{
					for (int i{ 0 }; i < MANY_LOG_COUNT; i++)
					{
						DEBUG_LOG("大量のログ {}\n", i);
					}
				}
				DebugUI::Edit("毎フレーム同じ警告を出す", _isRepeating);
				DebugUI::Edit("D3D12の警告を出す", _isGraphicsWarning);
				if (DebugUI::Button("1回だけ重くする")) std::this_thread::sleep_for(std::chrono::milliseconds(HEAVY_MILLISECONDS));
			});
		if (_isRepeating) DEBUG_LOG_WARNING("毎フレーム出る警告\n");
	}
}

// エントリーポイント
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
	// 初期化 失敗したら-1を返す
	if (!TSLib::Initialize(L"DebugUITest", 1280, 720)) return -1;

	const BehaviorTreeHandle tree{ CreateEnemyTree() };
	TestEnemy autoEnemy{ "自動の敵", Vector3{ -2.5f, 0.0f, 0.0f }, true };
	TestEnemy manualEnemy{ "手で変える敵", Vector3{ 2.5f, 0.0f, 0.0f }, false };
	if (!autoEnemy.Initialize(tree) || !manualEnemy.Initialize(tree))
	{
		DEBUG_LOG_ERROR("テスト用の敵の作成に失敗しました\n");
		TSLib::Finish();
		return -1;
	}

	Camera camera{};
	camera.transform.SetPosition(Vector3{ 0.0f, 1.0f, -10.0f });

	int logNumber{ 0 }; // ボタンで出したログの数
	bool isRepeating{ false }; // 毎フレーム同じ警告を出すか
	bool isGraphicsWarning{ false }; // D3D12の警告をわざと出すか

	// 起動した時からConsoleに3種類が並ぶようにする
	DEBUG_LOG("起動しました\n");
	DEBUG_LOG_WARNING("これは見本の警告です\n");
	DEBUG_LOG_ERROR("これは見本のエラーです\n");

	// ゲームループ
	while (TSLib::ProcessMessage() && !Input::IsKeyPushed(KeyCode::Button::ESC))
	{
		TSLib::BeginFrame(); // フレーム開始処理

		// 画面を作った時に決めた色(黒)と違う色で消すとD3D12が遅くなると警告する
		if (isGraphicsWarning) Gfx::ClearScreen(0.1f, 0.1f, 0.15f);
		else Gfx::ClearScreen();
		Gfx::SetCamera(camera);

		DrawTestWindow(isRepeating, isGraphicsWarning, logNumber);
		autoEnemy.Update(Time::DeltaTime());
		manualEnemy.Update(Time::DeltaTime());
		Gfx::DrawGrid3D(Vector3{ 0.0f, -1.0f, 0.0f });
		autoEnemy.Draw();
		manualEnemy.Draw();

		TSLib::EndFrame(); // フレーム終了処理
	}

	manualEnemy.Finish();
	autoEnemy.Finish();
	AI::DestroyBehaviorTree(tree);
	TSLib::Finish(); // 終了
	return 0;
}
