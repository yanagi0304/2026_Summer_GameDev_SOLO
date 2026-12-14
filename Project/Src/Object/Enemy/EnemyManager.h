#pragma once

#include <functional>
#include <memory>
#include <random>
#include <vector>

#include "Enemy.h"
#include "WaveController.h"

#include "../Weapon/Manager/ShooterConfig.h"

class NavGrid;
class NavManager;
class ActorBase;
class Asteroid;
class SmokeBurst;
class BailOut;

// 敵の出現・撤去とウェーブの進行を担当する
// シーンのActor管理(AddActor/RemoveActor)は、シーンから関数として渡してもらう
// (出現中にも当たり判定へ登録される必要があるため、シーンを経由する)
class EnemyManager
{
public:

	// シーンのActor追加・削除を呼ぶ関数
	using ActorFunc = std::function<void(ActorBase*)>;

	/// <param name="grid">経路探索グリッド(出現位置の選定に使う)</param>
	/// <param name="nav">経路探索の窓口</param>
	/// <param name="targetPos">敵が追う目標の座標(参照先はこのクラスより長く生きていること)</param>
	/// <param name="addActor">シーンにActorを追加する関数</param>
	/// <param name="removeActor">シーンからActorを外して解放する関数(Update中に呼べない点に注意)</param>
	EnemyManager(const NavGrid& grid, NavManager& nav, const Vector3* targetPos, ActorFunc addActor, ActorFunc removeActor);

	~EnemyManager(void);

	// 目標に隙があるかを返す関数を設定する(出現する敵に渡す)
	void SetTargetVulnerable(const std::function<bool(void)>& func) { isTargetVulnerable = func; }

	// 最後のボスの手前で、ウェーブを止めて待っているか(ボスの前の会話をはさむため)
	bool IsWaitingBoss(void)const;

	// 止めていたウェーブを進めて、ボスを出す
	void ReleaseBoss(void) { bossReleased = true; }

	// 今が、ボスのウェーブか
	bool IsBossWave(void)const { return wave.GetWaveNumber() == wave.GetWaveTotal(); }

	// 毎フレーム、シーンの更新の最後(Actor更新の後)に呼ぶ
	void Update(void);

	// 生きている敵をすべて倒した状態にする(デバッグ用。次のUpdateで撤去される)
	void DefeatAll(void);

	// 生きている敵の数
	int GetAliveCount(void)const;

	const WaveController& GetWave(void)const { return wave; }

	// ベイルアウト演出がまだ出ているか(クリア画面へ移るのを待つのに使う)
	bool IsBailOutPlaying(void)const;

	// 出現中の敵の一覧(ポインタは保持せず、そのフレーム内だけで使うこと)
	const std::vector<Enemy*>& GetEnemies(void)const { return enemies; }

	// 敵の弾の一覧(用意してある弾すべて。飛んでいない弾も含むので、GetState()がFlyingか調べる。敵が倒れた後に飛んでいる弾も含む)
	void CollectBullets(std::vector<Asteroid*>& out)const;

	// 直近の出現(生成?シーンへの追加)にかかった時間(ミリ秒。計測用)
	double GetLastSpawnMs(void)const { return lastSpawnMs; }

	// 全敵のデバッグ描画
	void DrawDebug(void)const;

private:

	// 射撃型の敵1体ぶんの、弾と煙のひと組
	// 作るのが重いので、シーンの読み込み時にまとめて作り、敵に貸し出して使い回す
	// (敵より長く生きる必要があるので、shared_ptrで持つ)
	struct BulletSet
	{
		// 弾(所有はシーン)
		std::vector<Asteroid*> bullets;

		// 煙(所有はシーン)
		std::vector<SmokeBurst*> smokes;
		int nextSmoke = 0;

		// 敵に貸し出し中か
		bool inUse = false;

		// 返されたあと、飛んでいない弾を消す必要があるか
		bool needsCleanup = false;

		// 煙を出す
		void EmitSmoke(const Vector3& pos, const Vector3& normal);
	};

	// 弾と煙のひと組を作る(シーンに追加する)
	std::shared_ptr<BulletSet> CreateBulletSet(const ShooterConfig& config);

	// 貸し出せるひと組を取り出す(なければ増やす)
	std::shared_ptr<BulletSet> AcquireBulletSet(std::vector<std::shared_ptr<BulletSet>>& sets, const ShooterConfig& config);

	// 出現位置を選ぶ。見つからなければfalse
	bool PickSpawnPos(Vector3& out);

	// 敵を1体出現させる
	void Spawn(const Vector3& pos);

	const NavGrid& grid;
	NavManager& nav;
	const Vector3* targetPos;
	ActorFunc addActor;
	ActorFunc removeActor;

	// 敵のモデルの複製元(シーンの読み込み時に1回だけ読み込む)
	int baseModel;

	// 敵が持つ弧月のモデルの複製元(同じく、シーンの読み込み時に1回だけ読み込む)
	int swordModel;

	// ウェーブの進行
	WaveController wave;

	// 出現中の敵(Actorの所有権はシーンにある)
	std::vector<Enemy*> enemies;

	// 弾と煙の組(使い回す)
	std::vector<std::shared_ptr<BulletSet>> bulletSets;

	// ハウンドの弾と煙の組(使い回す)
	std::vector<std::shared_ptr<BulletSet>> houndSets;

	// ベイルアウト演出(使い回す。所有はシーン) / 次に使う番号
	std::vector<BailOut*> bailOuts;
	int nextBailOut = 0;

	// 敵の弾の設定(速さとダメージは、敵のパラメーターと同じ値)
	ShooterConfig bulletConfig;

	// 敵のハウンドの設定
	ShooterConfig houndConfig;

	// 目標に隙があるかを返す関数
	std::function<bool(void)> isTargetVulnerable;

	// ボスのウェーブを始めてよいか
	bool bossReleased = false;

	// 出現させたいのに、位置が見つからず出せていない数
	int pendingSpawn;

	// 今のウェーブで、あと何体を射撃型にするか / 射撃型の数を決めたウェーブ番号
	int shootersLeft;
	int shooterWave;

	std::mt19937 rng;

	double lastSpawnMs;
};
