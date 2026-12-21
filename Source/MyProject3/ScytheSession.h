#pragma once

#include "CoreMinimal.h"

// Run-wide settings that survive level reloads (restart = reopen the level).
struct FScytheSettings
{
	float Sensitivity = 1.f;
	float Fov = 90.f;
	bool bGore = true;
	float Volume = 1.f;
};

namespace ScytheSession
{
	extern int32 Difficulty;        // 0 Easy, 1 Normal, 2 Hard, 3 Nightmare
	extern bool bWeekly;            // weekly challenge run
	extern int32 WeeklySeed;        // yyyyww
	extern bool bAutoStart;         // true right after a restart: skip the main menu
	extern FScytheSettings Settings;

	// Weekly modifiers
	extern bool bNoHeal;
	extern bool bGlass;
	extern bool bBloodDecay;
	extern bool bFrenzy;

	inline float EnemyHp()      { static const float V[4] = { 0.7f, 1.f, 1.35f, 1.8f }; return V[FMath::Clamp(Difficulty, 0, 3)]; }
	inline float EnemyDamage()  { static const float V[4] = { 0.6f, 1.f, 1.4f, 2.0f }; return V[FMath::Clamp(Difficulty, 0, 3)]; }
	inline float Telegraph()    { static const float V[4] = { 1.3f, 1.f, 0.9f, 0.8f }; return V[FMath::Clamp(Difficulty, 0, 3)]; }
	inline float BloodGain()    { static const float V[4] = { 1.3f, 1.f, 0.9f, 0.8f }; return V[FMath::Clamp(Difficulty, 0, 3)]; }
	inline float ScoreMult()    { static const float V[4] = { 0.5f, 1.f, 1.5f, 2.5f }; return V[FMath::Clamp(Difficulty, 0, 3)]; }
	inline const TCHAR* DifficultyName() { static const TCHAR* N[4] = { TEXT("EASY"), TEXT("NORMAL"), TEXT("HARD"), TEXT("NIGHTMARE") }; return N[FMath::Clamp(Difficulty, 0, 3)]; }

	// Picks this week's modifiers from the seed (same for every player).
	void ApplyWeekly();
	void ClearWeekly();
	FString BoardKey();
	FString WeeklyDescription();
	int32 CurrentWeekSeed();
}
