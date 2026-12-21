#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "ScytheDirector.generated.h"

class AScythePlayer;
class AScytheFoe;
class AScytheBoss;
class AScytheArena;
class APostProcessVolume;
class AExponentialHeightFog;
class UAudioComponent;

enum class EScytheFlow : uint8
{
	Setup,
	MainMenu,
	DifficultyPick,
	Leaderboard,
	Settings,
	Hub,          // the cellar: spend ashes on permanent upgrades and weapon forms
	Intermission, // between waves / stages (blessing cards when bUpgradePending)
	Active,       // a wave is running
	GateOpen,     // waves cleared - walk into the fog gate
	BossIntro,    // title card
	BossFight,
	StageClear,   // boss slain
	Dying,
	Results
};

struct FScytheRunResult
{
	int64 BaseScore = 0;
	int64 BossBonus = 0;
	int64 TimeBonus = 0;
	int64 Total = 0;
	int32 Ashes = 0;
	int32 Stages = 0;
	bool bVictory = false;
	int32 Placement = -1;
	FString Rank;
	float Time = 0.f;
};

// Runs the whole game in ANY map: menus, the 5-stage run, waves, bosses, results.
// Being a world subsystem it does not depend on the level's GameMode override.
UCLASS()
class MYPROJECT3_API UScytheDirector : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableWhenPaused() const override { return true; }

	// Callbacks from the foes
	void OnEnemyKilled(AScytheFoe* Enemy);
	void OnBossKilled(AScytheBoss* Boss);
	void OnBossPhase(AScytheBoss* Boss, int32 NewPhase);

	// ---- State read by the HUD ----
	EScytheFlow Flow = EScytheFlow::Setup;
	float FlowTime = 0.f;
	bool bPaused = false;
	int32 MenuIndex = 0;
	int32 LbTab = 1;               // 0..3 difficulties, 4 weekly

	int32 StageIndex = 0;
	int32 Wave = 0;                // global wave counter of the run
	int32 WaveInStage = 0;
	int32 EnemiesAlive = 0;
	int32 EnemiesQueued = 0;
	bool bUpgradePending = false;
	int32 UpgradeChoices[3] = { 0, 1, 2 };
	bool bDoorPhase = false;        // after a blessing: pick the next room
	int32 DoorChoices[2] = { 0, 1 };
	int32 WaveMod = 0;              // 0 skirmish, 1 ambush (+foes, +score), 2 sanctum (heal, smaller wave)
	bool bAmbushWave = false;
	static FString DoorName(int32 Id);
	static FString DoorDesc(int32 Id);
	float RunTime = 0.f;
	float LightningFlash = 0.f;
	FString BannerTitle;
	FString BannerSub;
	float BannerAge = 99.f;
	bool bGateOpen = false;
	FScytheRunResult Result;

	// ---- Menu API (keyboard here, mouse from the HUD) ----
	TArray<FString> GetMenuLabels() const;
	FString GetMenuTitle() const;
	FString GetMenuHint(int32 Index) const;
	bool IsMenuVisible() const;     // a list of menu items is on screen (incl. pause)
	void MenuActivate(int32 Index);
	void MenuAdjust(int32 Dir);
	void MenuBack();
	void MenuHover(int32 Index);
	void PickUpgrade(int32 Slot);
	void ChooseDoor(int32 Slot);
	FString LeaderboardKey() const;
	static const TCHAR* LbTabName(int32 Tab);

	static FString UpgradeName(int32 Id);
	static FString UpgradeDesc(int32 Id);
	AScythePlayer* GetPlayer() const { return Player.Get(); }
	AScytheBoss* GetBoss() const;
	FVector GetGateLocation() const;
	// Playable square (centre + half size); false when no arena is built.
	bool GetArenaBounds(FVector& OutCentre, float& OutHalf) const;
	int32 GetWavesInStage() const;
	bool IsRunFlow() const;

	friend class AScytheBoss; // the boss calls its brood through SpawnEnemyAt
private:
	void TrySetup();
	void BuildMood();
	void UpdateMood(float Dt);

	// flow
	void EnterMainMenu();
	void ShowCursor(bool bShow);
	void SetPaused(bool bNewPaused);
	bool CanPause() const;
	void UpdateMenuInput();
	void BeginRun();                // reloads the level so per-run modifiers apply to a fresh player
	void StartRunNow();
	void ReloadLevel(bool bAutoStartRun);
	void QuitGameNow();
	void EnterStage(int32 Index);
	void StartWave();
	void WaveCleared();
	void BeginBossIntro();
	void ShowResults(bool bVictory);
	void ClearFoes(bool bAll);
	void PlacePlayer(const FVector& Loc, float Yaw);
	void SetBanner(const FString& Title, const FString& Sub);

	// Scripted smoke test, only active with the -ScytheAutoTest command-line switch (see RunAutoTest).
	void RunAutoTest();
	void RunAutoPlay();
	// `-ScytheCapture=<scenario>`: films one mechanic frame by frame (fixed 30 fps) into Saved/Capture/<scenario>/.
	void RunCapture();

	void SpawnEnemy(uint8 Type);
	void SpawnEnemyAt(uint8 Type, const FVector& Loc);
	bool EdgePressed(const FKey& Key);

private:
	FTimerHandle SetupTimer;

	TWeakObjectPtr<AScythePlayer> Player;
	TWeakObjectPtr<AScytheBoss> Boss;
	TWeakObjectPtr<AScytheArena> Arena;
	TWeakObjectPtr<AExponentialHeightFog> Fog;

	UPROPERTY()
	TObjectPtr<APostProcessVolume> PostVolume;

	// ---- audio ----
	UPROPERTY()
	TObjectPtr<UAudioComponent> MusicComp;
	UPROPERTY()
	TObjectPtr<UAudioComponent> RainComp;
	FName CurrentMusic;
	void UpdateAudio(float Dt);
	void MarkOutlined(float Dt);
	float MarkTimer = 0.f;
	void SetMusic(const TCHAR* Name);

	TArray<uint8> Queue;
	TMap<FKey, bool> KeyPrev;
	float SpawnTimer = 0.f;
	float NextLightning = 6.f;
	float LightningAge = 99.f;
	float SlowmoRemain = 0.f;
	float PlayerDeathTime = 0.f;
	int32 BestRank = 0;
	bool bMoodBuilt = false;
	bool bAdvanceAfterBlessing = false;
	bool bBossSpawned = false;
	bool bResultsDone = false;
};
