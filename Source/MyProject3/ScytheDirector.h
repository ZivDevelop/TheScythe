#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "ScytheDirector.generated.h"

class AScythePlayer;
class AScytheEnemy;
class APostProcessVolume;

enum class EScythePhase : uint8
{
	Setup,
	Intermission,
	Active,
	GameOver
};

// Runs the arena in ANY map: takes over the player, spawns waves, drives the mood/post-process.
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

	void OnEnemyKilled(AScytheEnemy* Enemy);

	// ---- State read by the HUD ----
	EScythePhase Phase = EScythePhase::Setup;
	int32 Wave = 0;
	float PhaseTime = 0.f;
	int32 EnemiesAlive = 0;
	int32 EnemiesQueued = 0;
	bool bUpgradePending = false;
	int32 UpgradeChoices[3] = { 0, 1, 2 };
	float LightningFlash = 0.f;
	FString BannerTitle;
	FString BannerSub;

	static FString UpgradeName(int32 Id);
	static FString UpgradeDesc(int32 Id);
	AScythePlayer* GetPlayer() const { return Player.Get(); }

private:
	void TrySetup();
	void BuildMood();
	void UpdateMood(float Dt);
	void StartWave();
	void WaveCleared();
	void SpawnEnemy(uint8 Type);
	void PickUpgrade(int32 Slot);
	bool EdgePressed(const FKey& Key);

private:
	FTimerHandle SetupTimer;

	TWeakObjectPtr<AScythePlayer> Player;

	UPROPERTY()
	TObjectPtr<APostProcessVolume> PostVolume;

	TArray<uint8> Queue;
	TMap<FKey, bool> KeyPrev;
	float SpawnTimer = 0.f;
	float NextLightning = 6.f;
	float LightningAge = 99.f;
	bool bMoodBuilt = false;
};
