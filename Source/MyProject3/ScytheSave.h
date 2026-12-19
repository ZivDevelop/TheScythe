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

	// Returns the 0-based placement on the board, or -1 if the score did not make the top 10.
	static int32 SubmitScore(const FString& Key, const FScytheScoreEntry& Entry);
	static TArray<FScytheScoreEntry> GetBoard(const FString& Key);

	static void LoadSettings();
	static void SaveSettings();

private:
	static UScytheSave* Get();
	static void Flush();
};
