#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "ScytheSave.generated.h"

USTRUCT()
struct FScytheScoreEntry
{
	GENERATED_BODY()

	UPROPERTY() int64 Score = 0;
	UPROPERTY() int32 Stages = 0;      // stages fully cleared
	UPROPERTY() float Time = 0.f;      // run time in seconds
	UPROPERTY() FString Rank;
	UPROPERTY() FString Date;
	UPROPERTY() bool bVictory = false;
};

USTRUCT()
struct FScytheBoard
{
	GENERATED_BODY()

	UPROPERTY() TArray<FScytheScoreEntry> Entries;
};

// Local leaderboards (top 10 per board key: EASY / NORMAL / HARD / NIGHTMARE / WEEKLY-yyyyww) and settings.
UCLASS()
class MYPROJECT3_API UScytheSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() TMap<FString, FScytheBoard> Boards;

	UPROPERTY() bool bHasSettings = false;
	UPROPERTY() float Sensitivity = 1.f;
	UPROPERTY() float Fov = 90.f;
	UPROPERTY() bool bGore = true;
	UPROPERTY() float Volume = 1.f;

	// ---- meta progression (survives runs) ----
	UPROPERTY() int32 Ashes = 0;                 // currency earned at the end of every run
	UPROPERTY() TArray<int32> UpgradeLevels;     // Vitality, Fury, Bloodlust, Fleet Foot
	UPROPERTY() int32 FormMask = 1;              // bit n = weapon form n unlocked (0 = Twin Sickles)
	UPROPERTY() int32 SelectedForm = 0;
	UPROPERTY() int32 RunsStarted = 0;

	static int32 GetAshes();
	static void AddAshes(int32 Amount);
	static int32 GetUpgradeLevel(int32 Id);
	static int32 UpgradeCost(int32 Id);            // -1 when maxed
	static bool BuyUpgrade(int32 Id);
	static bool IsFormUnlocked(int32 Form);
	static int32 FormCost(int32 Form);
	static bool UnlockOrEquipForm(int32 Form);     // true if something changed
	static int32 GetSelectedForm();

	// Returns the 0-based placement on the board, or -1 if the score did not make the top 10.
	static int32 SubmitScore(const FString& Key, const FScytheScoreEntry& Entry);
	static TArray<FScytheScoreEntry> GetBoard(const FString& Key);

	static void LoadSettings();
	static void SaveSettings();

private:
	static UScytheSave* Get();
	static void Flush();
};
