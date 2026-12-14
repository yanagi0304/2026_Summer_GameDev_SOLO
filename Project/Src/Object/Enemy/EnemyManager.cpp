#include "EnemyManager.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include "../../pch.h"

#include "../../Manager/TimeScale/TimeScale.h"

#include "Navigation/NavGrid.h"
#include "Navigation/NavManager.h"

#include "../Common/DataLoad/ParameterLoad.h"
#include "../Common/DataLoad/BattleParameter.h"
#include "../Common/Effect/SmokeBurst/SmokeBurst.h"
#include "../Common/Effect/BailOut/BailOut.h"
#include "../Weapon/Asteroid/Asteroid.h"
#include "../Weapon/Manager/AsteroidSwarm.h"


namespace
{
	// 単位はcm

	// 最初のウェーブが始まるまで / ウェーブ間の休憩(フレーム)
	constexpr float START_DELAY_FRAMES = 120.0f;
	constexpr float REST_FRAMES = 180.0f;

	// ウェーブの内容(敵の数, 1体ずつ出す間隔[フレーム])。最後のウェーブはボス1体
	const std::vector<WaveController::Wave> WAVES =
	{
		{ 2, 60.0f },
		{ 4, 45.0f },
		{ 6, 30.0f },
		{ 1, 60.0f },
	};

	// 各ウェーブの敵のうち、射撃型の数(WAVESと同じ順番。残りは近接型)
	const std::vector<int> SHOOTERS_PER_WAVE = { 1, 1, 2, 0 };

	// 出現位置の、目標からの距離の範囲
	constexpr float SPAWN_MIN_DIST = 2000.0f;
	constexpr float SPAWN_MAX_DIST = 4500.0f;

	// 他の敵とこれ以上近い場所には出さない
	constexpr float SPAWN_MIN_GAP = 150.0f;

	// 出現位置の探索回数 / そのうち「目標から見えない場所」だけを探す回数
	constexpr int SPAWN_TRY_COUNT = 40;
	constexpr int SPAWN_HIDDEN_ONLY_TRY_COUNT = 25;

	// 目の高さ(視線の遮蔽判定に使う)
	constexpr float EYE_HEIGHT = 160.0f;
	constexpr float TARGET_AIM_HEIGHT = 120.0f;

	// ステージの一番下よりこれだけ低い所まで落ちた敵は、倒された扱いにする(ウェーブが止まらないように)
	constexpr float FALL_LIMIT = 1000.0f;

	// 読み込み時に作っておく、弾と煙の組の数(同時に出る射撃型の数 + 敵が倒れた後も飛んでいる弾の分)
	constexpr int PREWARM_BULLET_SETS = 3;

	// 1組に入れる煙の数
	constexpr int SMOKE_PER_SET = 6;

	// 読み込み時に作っておく、ベイルアウト演出の数(同時に倒れる敵の最大数)
	constexpr int BAILOUT_NUM = 6;
}

EnemyManager::EnemyManager(const NavGrid& grid, NavManager& nav, const Vector3* targetPos, ActorFunc addActor, ActorFunc removeActor) :
	grid(grid),
	nav(nav),
	targetPos(targetPos),
	addActor(addActor),
	removeActor(removeActor),
	baseModel(MV1LoadModel("Data/Model/Character/Rasenoniumu/Rasenoniumu.mv1")),
	swordModel(MV1LoadModel("Data/Model/Weapon/Kogetsu.mv1")),

	wave(WAVES, START_DELAY_FRAMES, REST_FRAMES),
	enemies(),
	pendingSpawn(0),
	shootersLeft(0),
	shooterWave(0),
	rng(std::random_device{}()),
	lastSpawnMs(0.0)
{
	// 弾の速さとダメージは、敵のパラメーターと同じ値にする
	const ParameterLoad enemyParameter(Enemy::PARAMETER_PATH);
	bulletConfig = ShooterConfig::MakeEnemyAsteroid(
		enemyParameter.GetParameter("Init", "BulletSpeed"),
		BattleParameter::Get("AsteroidDamage"));

	// 弾と煙は、出現のたびに作ると重いので、ここでまとめて作っておく
	for (int i = 0; i < PREWARM_BULLET_SETS; ++i) { bulletSets.push_back(CreateBulletSet(bulletConfig)); }

	// ハウンドは、目標の胴のあたりを追尾する
	houndConfig = ShooterConfig::MakeEnemyHound([targetPos]() -> std::optional<Vector3>
		{
			if (targetPos == nullptr) { return std::nullopt; }
			return *targetPos + Vector3(0.0f, TARGET_AIM_HEIGHT, 0.0f);
		});
	houndSets.push_back(CreateBulletSet(houndConfig));

	for (int i = 0; i < BAILOUT_NUM; ++i)
	{
		BailOut* bailOut = new BailOut();
		addActor(bailOut);
		bailOuts.push_back(bailOut);
	}
}

EnemyManager::~EnemyManager(void)
{
	// 複製した敵のモデルは、シーンがActorを解放する時に消える(複製元は最後まで残す)
	if (baseModel >= 0) { MV1DeleteModel(baseModel); }
	if (swordModel >= 0) { MV1DeleteModel(swordModel); }
}

void EnemyManager::Update(void)
{
	if (targetPos == nullptr || !grid.IsBuilt()) { return; }

	// 倒された敵、ステージの外へ落ちた敵を取り除く
	for (size_t i = 0; i < enemies.size();)
	{
		Enemy* enemy = enemies[i];

		// 落下の基準はステージの一番下
		if (!enemy->IsDefeated() && enemy->GetPos().y < grid.GetConfig().minPos.y - FALL_LIMIT)
		{
			enemy->Defeat();
		}

		// 倒されたら、ベイルアウト演出を始める
		if (enemy->IsDefeated() && !enemy->IsBailingOut())
		{
			enemy->StartBailOut();
			bailOuts[nextBailOut]->Play(enemy->GetPos());
			nextBailOut = (nextBailOut + 1) % static_cast<int>(bailOuts.size());
		}

		// 体が弾ける時間になったら撤去する
		if (enemy->IsDefeated() && enemy->IsBodyGone())
		{
			// 先に一覧から外してから解放する
			enemies.erase(enemies.begin() + i);
			removeActor(enemy);
		}
		else
		{
			++i;
		}
	}

	// 返された弾の組のうち、飛んでいない弾を消す
	// (敵が解放される時に弾へ触るとシーンの解放順で危ないので、ここで行う。飛んでいる弾はそのまま飛ばす)
	for (const auto* sets : { &bulletSets, &houndSets })
	{
		for (const std::shared_ptr<BulletSet>& set : *sets)
		{
			if (!set->needsCleanup) { continue; }
			set->needsCleanup = false;

			for (Asteroid* bullet : set->bullets)
			{
				if (bullet->GetState() != Asteroid::STATE::Flying) { bullet->Disappear(); }
			}
		}
	}

	// ウェーブを進めて、出現させる数を受け取る(出現待ちも「生きている」数に含める)
	// ボスの手前では、シーンが会話を終えるまで止めておく
	if (!IsWaitingBoss()) { pendingSpawn += wave.Update(static_cast<int>(enemies.size()) + pendingSpawn, TimeScale::Get()); }

	// ウェーブが変わったら、そのウェーブの射撃型の数を決める
	if (wave.GetWaveNumber() != shooterWave)
	{
		shooterWave = wave.GetWaveNumber();
		const int index = shooterWave - 1;
		shootersLeft = (index >= 0 && index < static_cast<int>(SHOOTERS_PER_WAVE.size())) ? SHOOTERS_PER_WAVE[index] : 0;
	}

	// 出現させる。位置が見つからなければ次のフレームにまた試す
	// 出現の準備は重いので、1フレームに1体まで(まとめて出すとそのフレームだけ止まる)
	if (pendingSpawn > 0)
	{
		Vector3 pos;
		if (PickSpawnPos(pos))
		{
			Spawn(pos);
			--pendingSpawn;
		}
	}
}

void EnemyManager::CollectBullets(std::vector<Asteroid*>& out)const
{
	for (const auto* sets : { &bulletSets, &houndSets })
	{
		for (const std::shared_ptr<BulletSet>& set : *sets) { out.insert(out.end(), set->bullets.begin(), set->bullets.end()); }
	}
}

void EnemyManager::BulletSet::EmitSmoke(const Vector3& pos, const Vector3& normal)
{
	if (smokes.empty()) { return; }

	smokes[nextSmoke]->Emit(pos, normal);
	nextSmoke = (nextSmoke + 1) % static_cast<int>(smokes.size());
}

std::shared_ptr<EnemyManager::BulletSet> EnemyManager::CreateBulletSet(const ShooterConfig& config)
{
	// 弾の持ち主は使わないので、どのTransformでもよい(弾より長く生きるものを渡す)
	static Transform bulletOwner;

	std::shared_ptr<BulletSet> set = std::make_shared<BulletSet>();


	for (int i = 0; i < AsteroidSwarm::BULLET_NUM; ++i)
	{
		Asteroid* bullet = new Asteroid(bulletOwner, config);
		addActor(bullet);
		bullet->Disappear();

		// 組が持つ煙を出す(借りた敵が先にいなくなっても、弾は飛び続けるので、敵には頼らない)
		bullet->SetHitCallback([set](const Vector3& pos, const Vector3& normal) { set->EmitSmoke(pos, normal); });

		set->bullets.push_back(bullet);
	}

	for (int i = 0; i < SMOKE_PER_SET; ++i)
	{
		SmokeBurst* smoke = new SmokeBurst();
		addActor(smoke);
		set->smokes.push_back(smoke);
	}

	return set;
}

std::shared_ptr<EnemyManager::BulletSet> EnemyManager::AcquireBulletSet(std::vector<std::shared_ptr<BulletSet>>& sets, const ShooterConfig& config)
{
	// 貸し出していなくて、飛んでいる弾もない組を使い回す
	for (const std::shared_ptr<BulletSet>& set : sets)
	{
		if (set->inUse) { continue; }

		const bool flying = std::any_of(set->bullets.begin(), set->bullets.end(),
			[](const Asteroid* bullet) { return bullet->GetState() == Asteroid::STATE::Flying; });
		if (flying) { continue; }

		set->inUse = true;
		return set;
	}

	// 足りなければ増やす(普段は読み込み時に作った分で足りる)
	sets.push_back(CreateBulletSet(config));
	sets.back()->inUse = true;
	return sets.back();
}
bool EnemyManager::IsWaitingBoss(void)const
{
	// 最後の1つ手前のウェーブを終えて、休憩に入った所で止める
	return !bossReleased && wave.GetWaveTotal() >= 2
		&& wave.GetPhase() == WaveController::Phase::Resting && wave.GetWaveNumber() == wave.GetWaveTotal() - 1;
}

bool EnemyManager::IsBailOutPlaying(void)const
{
	return std::any_of(bailOuts.begin(), bailOuts.end(), [](const BailOut* bailOut) { return bailOut->IsPlaying(); });
}

void EnemyManager::DefeatAll(void)
{
	for (Enemy* enemy : enemies) { enemy->Defeat(); }
}

int EnemyManager::GetAliveCount(void)const
{
	int count = 0;
	for (const Enemy* enemy : enemies)
	{
		if (!enemy->IsDefeated()) { ++count; }
	}
	return count;
}

void EnemyManager::DrawDebug(void)const
{
	for (const Enemy* enemy : enemies) { enemy->DrawDebug(); }
}

bool EnemyManager::PickSpawnPos(Vector3& out)
{
	std::uniform_int_distribution<int> distX(0, grid.GetWidth() - 1);
	std::uniform_int_distribution<int> distY(0, grid.GetHeight() - 1);

	const Vector3 aim = *targetPos + Vector3(0.0f, TARGET_AIM_HEIGHT, 0.0f);

	for (int attempt = 0; attempt < SPAWN_TRY_COUNT; ++attempt)
	{
		const Vector2I cell(distX(rng), distY(rng));
		if (!grid.IsWalkable(cell)) { continue; }

		// 高さはそのセルの床に合わせる(少し浮かせて、重力で床に落とす)
		Vector3 pos = grid.CellToWorld(cell);
		pos.y += 20.0f;

		// 目標からの距離
		const float dx = pos.x - targetPos->x;
		const float dz = pos.z - targetPos->z;
		const float dist = std::sqrt(dx * dx + dz * dz);
		if (dist < SPAWN_MIN_DIST || dist > SPAWN_MAX_DIST) { continue; }

		// 最初のうちは、目標から見えない場所だけを選ぶ(目の前に湧かないように)
		if (attempt < SPAWN_HIDDEN_ONLY_TRY_COUNT &&
			grid.HasLineOfSight(pos + Vector3(0.0f, EYE_HEIGHT, 0.0f), aim))
		{
			continue;
		}

		// 他の敵と重ならない場所
		bool tooClose = false;
		for (const Enemy* other : enemies)
		{
			const float ox = pos.x - other->GetPos().x;
			const float oz = pos.z - other->GetPos().z;
			if (ox * ox + oz * oz < SPAWN_MIN_GAP * SPAWN_MIN_GAP) { tooClose = true; break; }
		}
		if (tooClose) { continue; }

		out = pos;
		return true;
	}

	return false;
}

void EnemyManager::Spawn(const Vector3& pos)
{
	const auto start = std::chrono::high_resolution_clock::now();

	Enemy::Combat combat;
	combat.swordModel = swordModel;
	combat.isTargetVulnerable = isTargetVulnerable;

	// ボスは全部のトリガーを使う。それ以外は近接型か射撃型
	if (IsBossWave()) { combat.type = Enemy::TYPE::Duel; }
	else if (shootersLeft > 0)
	{
		combat.type = Enemy::TYPE::Shooter;
		--shootersLeft;
	}

	// 弾を撃つ敵には、あらかじめ作った弾を貸す(返す時は、印を付けるだけにする)
	if (combat.type != Enemy::TYPE::Melee)
	{
		const std::shared_ptr<BulletSet> set = AcquireBulletSet(bulletSets, bulletConfig);

		combat.bullets = set->bullets;
		combat.releaseBullets = [set]() { set->inUse = false; set->needsCleanup = true; };
	}

	// 1対1用の敵には、ハウンドの弾も貸す
	if (combat.type == Enemy::TYPE::Duel)
	{
		const std::shared_ptr<BulletSet> set = AcquireBulletSet(houndSets, houndConfig);

		combat.houndBullets = set->bullets;
		combat.releaseHound = [set]() { set->inUse = false; set->needsCleanup = true; };
	}

	Enemy* enemy = new Enemy(Enemy::NavContext{ &grid, &nav }, targetPos, pos, &enemies, baseModel, combat);
	enemies.push_back(enemy);

	// シーンに追加する(読み込み・初期化・当たり判定の登録はシーン側で行われる)
	addActor(enemy);

	lastSpawnMs = std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - start).count();
}
