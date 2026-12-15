#include <string>
#include <vector>
#include "../Src/Facade/TSLib.h"
#include "../Src/File/JSONParser.h" // テストの中でJSONを文字列から作るために内部の部品を直接使う
#include "../Src/AI/BlackboardLoader.h" // 部品だけのテストのために直接使う
#include "../Src/AI/BehaviorTreeLoader.h" // 部品だけのテストのために直接使う

namespace
{
	int passedCount{ 0 }; // 通ったテストの数
	int failedCount{ 0 }; // 落ちたテストの数

	// テスト結果を統一した形式でログへ出して数える
	void Check(bool _condition, const char* _testName)
	{
		if (_condition)
		{
			passedCount++;
			DEBUG_LOG("[PASS] {}\n", _testName);
			return;
		}

		failedCount++;
		DEBUG_LOG_ERROR("[FAIL] {}\n", _testName);
	}

	// ゲーム側の敵の代わり 呼ばれた行動を記録する
	struct Enemy
	{
		std::vector<std::string> calls{};
		BehaviorStatus moveResult{ BehaviorStatus::Running };
		BehaviorStatus attackResult{ BehaviorStatus::Success };
		BehaviorStatus patrolResult{ BehaviorStatus::Running };
		bool reportOnPatrol{ false };
		BehaviorAgentHandle self{};
		bool destroyResult{ true };
		bool updateResult{ true };
	};
	// 敵のポインタを個体へ渡す値へ変える
	std::uint64_t ToUserData(Enemy* _enemy) { return reinterpret_cast<std::uint64_t>(_enemy); }
	// 行動の関数に渡された値から敵を取り出す
	Enemy* ToEnemy(const BehaviorActionContext& _context) { return reinterpret_cast<Enemy*>(_context.userData); }

	// 呼ばれた行動の記録を,でつないで1つの文字列にする
	std::string Join(const std::vector<std::string>& _calls)
	{
		std::string text{};
		for (const std::string& call : _calls) { if (!text.empty()) text += ","; text += call; }
		return text;
	}

	// JSONの文字列を文書へ変える
	bool MakeDocument(const char* _text, JSONDocument& _outDocument)
	{
		std::string error{};
		if (!JSONParser::Parse(_text, _outDocument, error))
		{
			DEBUG_LOG_ERROR("テスト用のJSONの解析に失敗しました Reason : {}\n", error);
			return false;
		}
		return true;
	}

	// このJSONから木を作ると失敗するかを調べる
	bool CreateFails(const char* _text)
	{
		JSONDocument d{};
		if (!MakeDocument(_text, d)) return false;
		return !AI::CreateBehaviorTree(d).IsValid();
	}

	// 見えたら追って攻撃し見えていなければ巡回する基本の木
	const char* MAIN_TREE{ R"({
		"blackboard" : { "canSeeTarget" : false, "distance" : 100.0, "targetPosition" : [ 1, 2, 3 ] },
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

	// 群れで発見を共有する木 自分が見えていなくても群れの誰かが見つけていれば追う
	const char* PACK_TREE{ R"({
		"blackboard" : { "distance" : 100.0 },
		"root" : {
			"type" : "Selector",
			"children" : [
				{
					"type" : "Action", "name" : "Attack",
					"condition" : { "key" : "distance", "compare" : "<=", "value" : 3.0, "abort" : "Both" }
				},
				{
					"type" : "Action", "name" : "MoveToTarget",
					"condition" : { "scope" : "Shared", "key" : "targetFound", "compare" : "==", "value" : true, "abort" : "Both" }
				},
				{ "type" : "Action", "name" : "Patrol" }
			]
		}
	})" };
	// 群れで共有するBlackboardの並び
	const char* PACK_BLACKBOARD{ R"({ "alertLevel" : 0.0, "targetFound" : false, "targetPosition" : [ 0, 0, 0 ] })" };

	// ビヘイビアツリーとBlackboardの機能をまとめて検証する
	void RunAITests()
	{
		// 行動の登録 持ち主はuserDataから取り出す
		Check(AI::RegisterAction("MoveToTarget", [](const BehaviorActionContext& _context)
			{
				Enemy* enemy{ ToEnemy(_context) };
				enemy->calls.push_back(_context.isAborted ? "Move(abort)" : "Move");
				return enemy->moveResult;
			}), "行動MoveToTargetを登録できる");
		Check(AI::RegisterAction("Attack", [](const BehaviorActionContext& _context)
			{
				Enemy* enemy{ ToEnemy(_context) };
				enemy->calls.push_back(_context.isAborted ? "Attack(abort)" : "Attack");
				return enemy->attackResult;
			}), "行動Attackを登録できる");
		Check(AI::RegisterAction("Patrol", [](const BehaviorActionContext& _context)
			{
				Enemy* enemy{ ToEnemy(_context) };
				enemy->calls.push_back(_context.isAborted ? "Patrol(abort)" : "Patrol");
				// 巡回中に見つけた事を群れ用のBlackboardへ書く
				if (enemy->reportOnPatrol && !_context.isAborted)
				{
					AI::SetBlackboardBool(_context.sharedBlackboard, AI::FindBlackboardKey(_context.sharedBlackboard, "targetFound"), true);
				}
				return enemy->patrolResult;
			}), "行動Patrolを登録できる");
		Check(!AI::RegisterAction("Patrol", [](const BehaviorActionContext&) { return BehaviorStatus::Success; }), "同じ名前の2回目の登録は断る");
		Check(!AI::RegisterAction("", [](const BehaviorActionContext&) { return BehaviorStatus::Success; }), "空の名前の登録は断る");

		// 部品だけのテスト 台帳もFacadeも通さずに理由が返る
		{
			JSONDocument d{};
			BlackboardLayoutData layout{};
			std::string error{};
			MakeDocument(R"({ "a" : true, "b" : 1.5, "c" : [ 1, 2, 3 ] })", d);
			Check(BlackboardLoader::Load(d, 0, layout, error) && layout.keyNames.size() == 3 && layout.defaultValues[1].index() == 1, "Blackboardの読み込みが並びを作る");
			MakeDocument(R"({ "a" : true, "a" : false })", d);
			BlackboardLayoutData kept{ layout };
			Check(!BlackboardLoader::Load(d, 0, layout, error) && !error.empty() && layout.keyNames.size() == kept.keyNames.size(), "同じ名前のキーは断り出力を変えない");
			MakeDocument(R"({ "a" : [ 1, 2 ] })", d);
			Check(!BlackboardLoader::Load(d, 0, layout, error), "要素2つの配列の値は断る");
			MakeDocument(R"({ "a" : "text" })", d);
			Check(!BlackboardLoader::Load(d, 0, layout, error), "文字列の値は断る");

			std::vector<BehaviorAction> actions{};
			actions.push_back({ "A", [](const BehaviorActionContext&) { return BehaviorStatus::Success; } });
			BehaviorTreeData tree{};
			MakeDocument(R"({ "root" : { "type" : "Sequence", "children" : [ { "type" : "Action", "name" : "A" }, { "type" : "Action", "name" : "A" } ] } })", d);
			error.clear();
			Check(BehaviorTreeLoader::Load(d, BlackboardLayoutData{}, actions, tree, error) && tree.nodes.size() == 3 && tree.nodes[0].firstChild == 1 && tree.nodes[1].nextSibling == 2 && tree.nodes[2].parent == 0, "木の読み込みが親が先の1本の配列を作る");
			MakeDocument(R"({ "root" : { "type" : "Action", "name" : "B" } })", d);
			Check(!BehaviorTreeLoader::Load(d, BlackboardLayoutData{}, actions, tree, error) && error.find("B") != std::string::npos && tree.nodes.size() == 3, "木の読み込みは理由を返し出力を変えない");
		}

		// 読み込みで止める物
		Check(CreateFails(R"({ "root" : { "type" : "Action", "name" : "Patorl" } })"), "登録していない行動の名前は断る");
		Check(CreateFails(R"({ "root" : { "type" : "Loop", "children" : [] } })"), "知らないtypeは断る");
		Check(CreateFails(R"({ "blackboard" : { "a" : true }, "root" : { "type" : "Action", "name" : "Patrol", "condition" : { "key" : "b", "compare" : "==", "value" : true } } })"), "並びに無いキーは断る");
		Check(CreateFails(R"({ "blackboard" : { "a" : true }, "root" : { "type" : "Action", "name" : "Patrol", "condition" : { "key" : "a", "compare" : "<", "value" : true } } })"), "真偽に大小の比較は断る");
		Check(CreateFails(R"({ "blackboard" : { "a" : true }, "root" : { "type" : "Action", "name" : "Patrol", "condition" : { "key" : "a", "compare" : "==", "value" : 1 } } })"), "キーの型と比べる値の型が違えば断る");
		Check(CreateFails(R"({ "blackboard" : { "a" : true }, "root" : { "type" : "Sequence", "children" : [ { "type" : "Action", "name" : "Patrol", "condition" : { "key" : "a", "compare" : "==", "value" : true, "abort" : "LowerPriority" } } ] } })"), "Sequenceの下のLowerPriorityは断る");
		Check(CreateFails(R"({ "blackboard" : { "a" : [ 1, 2 ] }, "root" : { "type" : "Action", "name" : "Patrol" } })"), "blackboardの要素2つの配列は断る");
		Check(CreateFails(R"({ "blackboard" : { "a" : true }, "root" : { "type" : "Action", "name" : "Patrol", "condition" : { "key" : "a", "compare" : "==", "value" : true, "abort" : "Sometimes" } } })"), "知らないabortは断る");
		Check(CreateFails(R"({ "blackboard" : { "a" : true }, "root" : { "type" : "Action", "name" : "Patrol", "condition" : { "scope" : "Team", "key" : "a", "compare" : "==", "value" : true } } })"), "知らないscopeは断る");
		Check(CreateFails(R"({ "root" : { "type" : "Selector", "children" : [ { "type" : "Action", "name" : "Patrol", "condition" : { "scope" : "Shared", "key" : "a", "compare" : "==", "value" : true } }, { "type" : "Action", "name" : "Attack", "condition" : { "scope" : "Shared", "key" : "a", "compare" : "<", "value" : 1.0 } } ] } })"), "群れ用の同じキーを2つの型で求めたら断る");
		Check(CreateFails(R"([ 1 ])"), "一番外側がObjectでない文書は断る");
		Check(!AI::CreateBehaviorTree(JSONDocument{}).IsValid(), "空の文書は断る");

		JSONDocument document{};
		Check(MakeDocument(MAIN_TREE, document), "基本の木のJSONを解析できる");
		const BehaviorTreeHandle tree{ AI::CreateBehaviorTree(document) };
		Check(tree.IsValid(), "基本の木を作れる");

		Enemy enemyA{};
		Enemy enemyB{};
		const BehaviorAgentHandle agentA{ AI::CreateAgent(tree, ToUserData(&enemyA)) };
		const BehaviorAgentHandle agentB{ AI::CreateAgent(tree, ToUserData(&enemyB)) };
		Check(agentA.IsValid() && agentB.IsValid() && agentA != agentB, "同じ木から個体を2体作れる");
		const BlackboardHandle boardA{ AI::GetAgentBlackboard(agentA) };
		const BlackboardHandle boardB{ AI::GetAgentBlackboard(agentB) };
		Check(boardA.IsValid() && boardB.IsValid() && boardA != boardB, "個体ごとに自分用のBlackboardを持つ");

		const int canSeeKey{ AI::FindBlackboardKey(boardA, "canSeeTarget") };
		const int distanceKey{ AI::FindBlackboardKey(boardA, "distance") };
		const int positionKey{ AI::FindBlackboardKey(boardA, "targetPosition") };
		Check(canSeeKey == 0 && distanceKey == 1 && positionKey == 2, "キーの番号はJSONに書いた順");
		Check(AI::FindBlackboardKey(boardA, "none") == -1, "無いキーは-1");
		Check(AI::FindBlackboardKey(boardB, "distance") == distanceKey, "同じ木の個体はキーの番号が同じ");

		// Blackboardの初期値と読み書き
		{
			bool b{ true }; float f{ 0.0f }; Vector3 v{};
			Check(AI::GetBlackboardBool(boardA, canSeeKey, b) && b == false, "真偽の初期値を読める");
			Check(AI::GetBlackboardFloat(boardA, distanceKey, f) && f == 100.0f, "数の初期値を読める");
			Check(AI::GetBlackboardVector3(boardA, positionKey, v) && v.x == 1.0f && v.y == 2.0f && v.z == 3.0f, "位置の初期値を読める");
			f = 5.0f;
			Check(!AI::GetBlackboardFloat(boardA, canSeeKey, f) && f == 5.0f, "型が違う読み出しは失敗し出力を変えない");
			Check(!AI::GetBlackboardFloat(boardA, 99, f) && f == 5.0f, "範囲外のキーの読み出しは失敗し出力を変えない");
			Check(!AI::SetBlackboardFloat(boardA, canSeeKey, 1.0f), "型が違う書き込みは断る");
			Check(!AI::SetBlackboardBool(boardA, -1, true), "キー-1への書き込みは断る");
			Check(AI::SetBlackboardFloat(boardA, distanceKey, 7.5f) && AI::GetBlackboardFloat(boardA, distanceKey, f) && f == 7.5f, "数を書いて読める");
			Check(AI::GetBlackboardFloat(boardB, distanceKey, f) && f == 100.0f, "個体ごとに値は別");
			Check(AI::SetBlackboardVector3(boardA, positionKey, Vector3{ 4.0f, 5.0f, 6.0f }) && AI::GetBlackboardVector3(boardA, positionKey, v) && v.z == 6.0f, "位置を書いて読める");
			Check(!AI::DestroyBlackboard(boardA), "自分用のBlackboardは外から破棄できない");
		}

		// 1 見えていない間は巡回
		Check(AI::UpdateAgent(agentA, 0.016f), "1 更新が成功する");
		Check(Join(enemyA.calls) == "Patrol", "1 見えていない間は巡回");
		enemyA.calls.clear();

		// 2 何も変わらなければ実行中の行動だけ
		AI::UpdateAgent(agentA, 0.016f);
		Check(Join(enemyA.calls) == "Patrol", "2 変化が無ければ実行中の行動だけ呼ぶ");
		enemyA.calls.clear();

		// 3 同じ値を書いても中断しない
		AI::SetBlackboardBool(boardA, canSeeKey, false);
		AI::UpdateAgent(agentA, 0.016f);
		Check(Join(enemyA.calls) == "Patrol", "3 同じ値を書いても中断しない");
		enemyA.calls.clear();

		// 4 見えた 優先度の高い枝へ切り替える(巡回は中断の合図を受ける)
		AI::SetBlackboardBool(boardA, canSeeKey, true);
		AI::UpdateAgent(agentA, 0.016f);
		Check(Join(enemyA.calls) == "Patrol(abort),Move", "4 見えたら巡回を中断して追う");
		enemyA.calls.clear();
		Check(enemyB.calls.empty(), "4 別の個体には影響しない");

		// 5 移動が終わったら同じ更新の中で攻撃まで進む
		enemyA.moveResult = BehaviorStatus::Success;
		AI::UpdateAgent(agentA, 0.016f);
		Check(Join(enemyA.calls) == "Move,Attack", "5 移動が終わると同じ更新で攻撃へ進む");
		enemyA.calls.clear();

		// 6 根が終わったので次は根から
		enemyA.moveResult = BehaviorStatus::Running;
		AI::UpdateAgent(agentA, 0.016f);
		Check(Join(enemyA.calls) == "Move", "6 根が終わると次は根から");
		enemyA.calls.clear();

		// 7 見失った 自分の下を中断して巡回へ落ちる
		AI::SetBlackboardBool(boardA, canSeeKey, false);
		AI::UpdateAgent(agentA, 0.016f);
		Check(Join(enemyA.calls) == "Move(abort),Patrol", "7 見失うと中断して巡回へ落ちる");
		enemyA.calls.clear();

		// 8 条件に関係ないキーの書き換えでは中断しない
		AI::SetBlackboardFloat(boardA, distanceKey, 1.0f);
		AI::UpdateAgent(agentA, 0.016f);
		Check(Join(enemyA.calls) == "Patrol", "8 条件に関係ないキーでは中断しない");
		enemyA.calls.clear();

		// 9 Sequenceの途中の失敗は次の兄弟へ
		AI::SetBlackboardBool(boardA, canSeeKey, true);
		enemyA.moveResult = BehaviorStatus::Failure;
		AI::UpdateAgent(agentA, 0.016f);
		Check(Join(enemyA.calls) == "Patrol(abort),Move,Patrol", "9 Sequenceの途中の失敗は次の兄弟へ");
		enemyA.calls.clear();

		// 10 abortがNoneの条件は入る時だけ調べる 数の比較
		{
			JSONDocument d{};
			MakeDocument(R"({
				"blackboard" : { "distance" : 100.0 },
				"root" : { "type" : "Selector", "children" : [
					{ "type" : "Action", "name" : "Attack", "condition" : { "key" : "distance", "compare" : "<=", "value" : 3.0 } },
					{ "type" : "Action", "name" : "MoveToTarget" }
				] }
			})", d);
			const BehaviorTreeHandle noneTree{ AI::CreateBehaviorTree(d) };
			Check(noneTree.IsValid(), "10 木を作れる");
			Enemy enemy{};
			const BehaviorAgentHandle agent{ AI::CreateAgent(noneTree, ToUserData(&enemy)) };
			const BlackboardHandle board{ AI::GetAgentBlackboard(agent) };
			const int key{ AI::FindBlackboardKey(board, "distance") };
			AI::UpdateAgent(agent, 0.016f);
			Check(Join(enemy.calls) == "Move", "10 遠いので移動");
			enemy.calls.clear();
			AI::SetBlackboardFloat(board, key, 2.0f);
			AI::UpdateAgent(agent, 0.016f);
			Check(Join(enemy.calls) == "Move", "10 abortがNoneなら実行中の移動を中断しない");
			enemy.calls.clear();
			enemy.moveResult = BehaviorStatus::Success;
			AI::UpdateAgent(agent, 0.016f);
			AI::UpdateAgent(agent, 0.016f);
			Check(Join(enemy.calls) == "Move,Attack", "10 次に根から入る時に条件を見る");
			Check(!AI::DestroyBehaviorTree(noneTree), "10 個体が使っている木は破棄できない");
			Check(AI::DestroyAgent(agent), "10 個体を破棄できる");
			Check(!AI::UpdateAgent(agent, 0.016f), "10 破棄した個体のハンドルは断る");
			Check(!AI::SetBlackboardFloat(board, key, 1.0f), "10 自分用のBlackboardは個体と一緒に破棄される");
			Check(AI::DestroyBehaviorTree(noneTree), "10 個体がいなくなれば木を破棄できる");
			Check(!AI::CreateAgent(noneTree, 0).IsValid(), "10 破棄した木のハンドルは断る");
		}

		// 11 入れ子の中の行動が実行中に外側の条件が偽になる
		{
			JSONDocument d{};
			MakeDocument(R"({
				"blackboard" : { "isAlive" : true, "canSeeTarget" : true },
				"root" : { "type" : "Sequence",
					"condition" : { "key" : "isAlive", "compare" : "==", "value" : true, "abort" : "Self" },
					"children" : [
						{ "type" : "Selector", "children" : [
							{ "type" : "Action", "name" : "MoveToTarget", "condition" : { "key" : "canSeeTarget", "compare" : "==", "value" : true, "abort" : "Both" } },
							{ "type" : "Action", "name" : "Patrol" }
						] },
						{ "type" : "Action", "name" : "Attack" }
					] }
			})", d);
			const BehaviorTreeHandle nestedTree{ AI::CreateBehaviorTree(d) };
			Check(nestedTree.IsValid(), "11 木を作れる");
			Enemy enemy{};
			const BehaviorAgentHandle agent{ AI::CreateAgent(nestedTree, ToUserData(&enemy)) };
			const BlackboardHandle board{ AI::GetAgentBlackboard(agent) };
			const int aliveKey{ AI::FindBlackboardKey(board, "isAlive") };
			const int seeKey{ AI::FindBlackboardKey(board, "canSeeTarget") };
			AI::UpdateAgent(agent, 0.016f);
			Check(Join(enemy.calls) == "Move", "11 見えているので移動");
			enemy.calls.clear();
			AI::SetBlackboardBool(board, seeKey, false);
			AI::UpdateAgent(agent, 0.016f);
			Check(Join(enemy.calls) == "Move(abort),Patrol", "11 内側の条件が偽になり中断して巡回");
			enemy.calls.clear();
			AI::SetBlackboardBool(board, seeKey, true);
			AI::UpdateAgent(agent, 0.016f);
			Check(Join(enemy.calls) == "Patrol(abort),Move", "11 内側の条件が真になり巡回を中断して移動");
			enemy.calls.clear();
			// 外側と内側が同時に変わったら外側が優先 根が失敗で終わるので何も続かない
			AI::SetBlackboardBool(board, aliveKey, false);
			AI::SetBlackboardBool(board, seeKey, false);
			AI::UpdateAgent(agent, 0.016f);
			Check(Join(enemy.calls) == "Move(abort)", "11 外側と内側が同時に変われば外側が優先");
			enemy.calls.clear();
			AI::UpdateAgent(agent, 0.016f);
			Check(enemy.calls.empty(), "11 根の条件が偽なら何も実行しない");
			AI::DestroyAgent(agent);
			AI::DestroyBehaviorTree(nestedTree);
		}

		// 12 行動の中から自分用のBlackboardを書いた分は次の更新で効く 行動の中からの破棄と二重の更新は断る
		{
			Check(AI::RegisterAction("LoseSight", [](const BehaviorActionContext& _context)
				{
					Enemy* enemy{ ToEnemy(_context) };
					enemy->calls.push_back(_context.isAborted ? "Lose(abort)" : "Lose");
					AI::SetBlackboardBool(_context.blackboard, 0, false);
					enemy->destroyResult = AI::DestroyAgent(_context.agent);
					enemy->updateResult = AI::UpdateAgent(_context.agent, 0.0f);
					return BehaviorStatus::Running;
				}), "12 行動LoseSightを登録できる");
			JSONDocument d{};
			MakeDocument(R"({
				"blackboard" : { "canSeeTarget" : true },
				"root" : { "type" : "Selector", "children" : [
					{ "type" : "Action", "name" : "LoseSight", "condition" : { "key" : "canSeeTarget", "compare" : "==", "value" : true, "abort" : "Self" } },
					{ "type" : "Action", "name" : "Patrol" }
				] }
			})", d);
			const BehaviorTreeHandle writeTree{ AI::CreateBehaviorTree(d) };
			Enemy enemy{};
			const BehaviorAgentHandle agent{ AI::CreateAgent(writeTree, ToUserData(&enemy)) };
			AI::UpdateAgent(agent, 0.016f);
			Check(Join(enemy.calls) == "Lose", "12 最初の更新でLoseSightを実行");
			Check(!enemy.destroyResult, "12 更新の途中の破棄は断る");
			Check(!enemy.updateResult, "12 更新の途中の二重の更新は断る");
			enemy.calls.clear();
			AI::UpdateAgent(agent, 0.016f);
			Check(Join(enemy.calls) == "Lose(abort),Patrol", "12 行動の中の書き込みは次の更新で効く");
			Check(AI::DestroyAgent(agent), "12 更新が終われば破棄できる");
			AI::DestroyBehaviorTree(writeTree);
		}

		// 13 群れで発見を共有する
		{
			JSONDocument treeDocument{};
			JSONDocument boardDocument{};
			MakeDocument(PACK_TREE, treeDocument);
			MakeDocument(PACK_BLACKBOARD, boardDocument);
			const BehaviorTreeHandle packTree{ AI::CreateBehaviorTree(treeDocument) };
			Check(packTree.IsValid(), "13 群れの木を作れる");
			const BlackboardHandle packOne{ AI::CreateBlackboard(boardDocument) };
			const BlackboardHandle packTwo{ AI::CreateBlackboard(boardDocument) };
			Check(packOne.IsValid() && packTwo.IsValid() && packOne != packTwo, "13 群れ用のBlackboardを2つ作れる");
			Check(!AI::CreateAgent(packTree, 0).IsValid(), "13 群れ用の条件を持つ木は群れ用なしでは個体を作れない");

			Enemy e1{}; Enemy e2{}; Enemy e3{}; Enemy outsider{};
			const BehaviorAgentHandle a1{ AI::CreateAgent(packTree, ToUserData(&e1), packOne) };
			const BehaviorAgentHandle a2{ AI::CreateAgent(packTree, ToUserData(&e2), packOne) };
			const BehaviorAgentHandle a3{ AI::CreateAgent(packTree, ToUserData(&e3), packOne) };
			const BehaviorAgentHandle aFar{ AI::CreateAgent(packTree, ToUserData(&outsider), packTwo) };
			Check(a1.IsValid() && a2.IsValid() && a3.IsValid() && aFar.IsValid(), "13 群れの個体を作れる");
			Check(!AI::DestroyBlackboard(packOne), "13 個体が使っている群れ用は破棄できない");

			// 全員が巡回から始まる
			for (BehaviorAgentHandle agent : { a1, a2, a3, aFar }) AI::UpdateAgent(agent, 0.016f);
			Check(Join(e1.calls) == "Patrol" && Join(e2.calls) == "Patrol" && Join(e3.calls) == "Patrol" && Join(outsider.calls) == "Patrol", "13 全員が巡回から始まる");
			e1.calls.clear(); e2.calls.clear(); e3.calls.clear(); outsider.calls.clear();

			// 1体目が巡回中に見つけて群れ用へ書く 同じ更新の中で後に回る2体目と3体目はすぐ追い始める
			e1.reportOnPatrol = true;
			for (BehaviorAgentHandle agent : { a1, a2, a3, aFar }) AI::UpdateAgent(agent, 0.016f);
			Check(Join(e1.calls) == "Patrol", "13 見つけた本人は同じ更新では行動を続ける");
			Check(Join(e2.calls) == "Patrol(abort),Move" && Join(e3.calls) == "Patrol(abort),Move", "13 同じ群れの仲間はすぐ追い始める");
			Check(Join(outsider.calls) == "Patrol", "13 同じ木でも別の群れには影響しない");
			e1.calls.clear(); e2.calls.clear(); e3.calls.clear(); outsider.calls.clear();

			// 書いた本人も次の更新で追い始める
			e1.reportOnPatrol = false;
			for (BehaviorAgentHandle agent : { a1, a2, a3, aFar }) AI::UpdateAgent(agent, 0.016f);
			Check(Join(e1.calls) == "Patrol(abort),Move", "13 見つけた本人も次の更新で追い始める");
			Check(Join(e2.calls) == "Move" && Join(e3.calls) == "Move" && Join(outsider.calls) == "Patrol", "13 他の個体はそのまま続ける");
			e1.calls.clear(); e2.calls.clear(); e3.calls.clear(); outsider.calls.clear();

			// 自分用の値は個体ごと 2体目だけ近づいたので2体目だけ攻撃へ
			const BlackboardHandle board2{ AI::GetAgentBlackboard(a2) };
			AI::SetBlackboardFloat(board2, AI::FindBlackboardKey(board2, "distance"), 2.0f);
			e2.attackResult = BehaviorStatus::Running;
			for (BehaviorAgentHandle agent : { a1, a2, a3, aFar }) AI::UpdateAgent(agent, 0.016f);
			Check(Join(e2.calls) == "Move(abort),Attack" && Join(e1.calls) == "Move" && Join(e3.calls) == "Move", "13 自分用の値はその個体だけを変える");
			e1.calls.clear(); e2.calls.clear(); e3.calls.clear(); outsider.calls.clear();

			// ゲーム側が群れ用を外から書く 見失ったら全員が巡回へ戻る(攻撃中の2体目は自分用の条件の枝なのでそのまま)
			const int foundKey{ AI::FindBlackboardKey(packOne, "targetFound") };
			Check(foundKey == 1, "13 群れ用のキーの番号は群れ用のBlackboardの並びで決まる");
			AI::SetBlackboardBool(packOne, foundKey, false);
			for (BehaviorAgentHandle agent : { a1, a2, a3, aFar }) AI::UpdateAgent(agent, 0.016f);
			Check(Join(e1.calls) == "Move(abort),Patrol" && Join(e3.calls) == "Move(abort),Patrol" && Join(e2.calls) == "Attack", "13 見失うと群れが一緒に巡回へ戻る");

			// 後から群れに入った個体は今の値から始める
			Enemy late{};
			AI::SetBlackboardBool(packOne, foundKey, true);
			const BehaviorAgentHandle aLate{ AI::CreateAgent(packTree, ToUserData(&late), packOne) };
			AI::UpdateAgent(aLate, 0.016f);
			Check(Join(late.calls) == "Move", "13 後から入った個体は今の値から始める");

			for (BehaviorAgentHandle agent : { a1, a2, a3, aFar, aLate }) AI::DestroyAgent(agent);
			Check(AI::DestroyBlackboard(packOne) && AI::DestroyBlackboard(packTwo), "13 個体の後なら群れ用を破棄できる");
			Check(!AI::SetBlackboardBool(packOne, foundKey, true), "13 破棄したBlackboardのハンドルは断る");
			Check(AI::DestroyBehaviorTree(packTree), "13 群れの木を破棄できる");
		}

		// 14 群れ用のBlackboardの形が木と合わない時は個体を作る時点で止める 別の種類の木とも共有できる
		{
			JSONDocument treeDocument{};
			JSONDocument d{};
			MakeDocument(PACK_TREE, treeDocument);
			const BehaviorTreeHandle packTree{ AI::CreateBehaviorTree(treeDocument) };
			MakeDocument(R"({ "alertLevel" : 0.0 })", d);
			const BlackboardHandle missing{ AI::CreateBlackboard(d) };
			MakeDocument(R"({ "targetFound" : 0.0 })", d);
			const BlackboardHandle wrongType{ AI::CreateBlackboard(d) };
			Check(missing.IsValid() && wrongType.IsValid(), "14 形の合わないBlackboardを作れる");
			Check(!AI::CreateAgent(packTree, 0, missing).IsValid(), "14 群れ用にキーが無ければ個体を作れない");
			Check(!AI::CreateAgent(packTree, 0, wrongType).IsValid(), "14 群れ用のキーの型が違えば個体を作れない");
			Check(AI::DestroyBlackboard(missing) && AI::DestroyBlackboard(wrongType), "14 断られた個体は使用の数を残さない");
			MakeDocument(R"([ 1 ])", d);
			Check(!AI::CreateBlackboard(d).IsValid(), "14 Objectでない文書からBlackboardは作れない");

			// 弓の敵の木(別の種類の木)と同じ群れ用を共有する 群れ用を見る条件を持たない木にも渡せる
			MakeDocument(R"({ "root" : { "type" : "Selector", "children" : [
				{ "type" : "Action", "name" : "Attack", "condition" : { "scope" : "Shared", "key" : "targetFound", "compare" : "==", "value" : true, "abort" : "Both" } },
				{ "type" : "Action", "name" : "Patrol" } ] } })", d);
			const BehaviorTreeHandle archerTree{ AI::CreateBehaviorTree(d) };
			MakeDocument(PACK_BLACKBOARD, d);
			const BlackboardHandle pack{ AI::CreateBlackboard(d) };
			Enemy sword{}; Enemy archer{}; Enemy plain{};
			archer.attackResult = BehaviorStatus::Running;
			const BehaviorAgentHandle aSword{ AI::CreateAgent(packTree, ToUserData(&sword), pack) };
			const BehaviorAgentHandle aArcher{ AI::CreateAgent(archerTree, ToUserData(&archer), pack) };
			const BehaviorAgentHandle aPlain{ AI::CreateAgent(tree, ToUserData(&plain), pack) };
			Check(aSword.IsValid() && aArcher.IsValid() && aPlain.IsValid(), "14 別の種類の木で1つの群れ用を共有できる");
			for (BehaviorAgentHandle agent : { aSword, aArcher, aPlain }) AI::UpdateAgent(agent, 0.016f);
			AI::SetBlackboardBool(pack, AI::FindBlackboardKey(pack, "targetFound"), true);
			sword.calls.clear(); archer.calls.clear(); plain.calls.clear();
			for (BehaviorAgentHandle agent : { aSword, aArcher, aPlain }) AI::UpdateAgent(agent, 0.016f);
			Check(Join(sword.calls) == "Patrol(abort),Move" && Join(archer.calls) == "Patrol(abort),Attack" && Join(plain.calls) == "Patrol", "14 木ごとに自分の反応をする");
			for (BehaviorAgentHandle agent : { aSword, aArcher, aPlain }) AI::DestroyAgent(agent);
			AI::DestroyBlackboard(pack);
			AI::DestroyBehaviorTree(archerTree);
			AI::DestroyBehaviorTree(packTree);
		}

		// 席の再利用と世代
		Check(AI::DestroyAgent(agentB), "個体Bを破棄できる");
		const BehaviorAgentHandle agentC{ AI::CreateAgent(tree, ToUserData(&enemyB)) };
		Check(agentC.IsValid() && agentC != agentB, "再利用した席は世代が新しい");
		Check(!AI::SetBlackboardBool(boardB, canSeeKey, true), "再利用の後は古いBlackboardのハンドルを断る");
		Check(!AI::DestroyBehaviorTree(tree), "個体が残る木は破棄できない");
		AI::DestroyAgent(agentA);
		AI::DestroyAgent(agentC);
		Check(AI::DestroyBehaviorTree(tree), "個体の後なら木を破棄できる");

		DEBUG_LOG("AITest passed={} failed={}\n", passedCount, failedCount);
	}
}

// エントリーポイント
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
	const Vector2 windowSize{ 1280.0f, 720.0f };

	// 初期化 失敗したら-1を返す(AIの初期化もこの中で行われる)
	if (!TSLib::Initialize(L"AITest", static_cast<int>(windowSize.x), static_cast<int>(windowSize.y))) return -1;
	Time::SetTargetFPS(0);

	// ビヘイビアツリーとBlackboardのテスト(結果は出力ウィンドウに出る)
	RunAITests();

	// ゲームループ
	while (TSLib::ProcessMessage() && !Input::IsKeyPushed(KeyCode::Button::ESC))
	{
		TSLib::BeginFrame(); // フレーム開始処理

		Gfx::ClearScreen(); // 画面クリア(黒)

		TSLib::EndFrame(); // フレーム終了処理
	}

	TSLib::Finish(); // 終了
	return 0;
}
