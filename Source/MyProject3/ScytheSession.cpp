#include "ScytheSession.h"
#include "Misc/DateTime.h"
#include "Math/RandomStream.h"

namespace ScytheSession
{
	int32 Difficulty = 1;
	bool bWeekly = false;
	int32 WeeklySeed = 0;
	bool bAutoStart = false;
	FScytheSettings Settings;

	bool bNoHeal = false;
	bool bGlass = false;
	bool bBloodDecay = false;
	bool bFrenzy = false;

	int32 CurrentWeekSeed()
	{
		const FDateTime Now = FDateTime::UtcNow();
		const int32 Week = (Now.GetDayOfYear() - 1) / 7 + 1;
		return Now.GetYear() * 100 + Week;
	}

	void ClearWeekly()
	{
		bWeekly = false;
		bNoHeal = bGlass = bBloodDecay = bFrenzy = false;
	}

	void ApplyWeekly()
	{
		bWeekly = true;
		WeeklySeed = CurrentWeekSeed();
		Difficulty = 2; // weekly is always Hard
		bNoHeal = bGlass = bBloodDecay = bFrenzy = false;

		FRandomStream Rand(WeeklySeed);
		TArray<int32> Pool = { 0, 1, 2, 3 };
		for (int32 i = 0; i < 2; ++i)
		{
			const int32 Idx = Rand.RandRange(0, Pool.Num() - 1);
			switch (Pool[Idx])
			{
			case 0: bNoHeal = true; break;
			case 1: bGlass = true; break;
			case 2: bBloodDecay = true; break;
			default: bFrenzy = true; break;
			}
			Pool.RemoveAt(Idx);
		}
	}

	FString WeeklyDescription()
	{
		FString S;
		if (bNoHeal) S += TEXT("NO HEALING   ");
		if (bGlass) S += TEXT("GLASS CANNON (-60% HP, x2 damage)   ");
		if (bBloodDecay) S += TEXT("BLOOD DECAYS   ");
		if (bFrenzy) S += TEXT("FRENZIED DEVILS (+25% speed)   ");
		return S;
	}

	FString BoardKey()
	{
		if (bWeekly) return FString::Printf(TEXT("WEEKLY-%d"), WeeklySeed);
		return FString(DifficultyName());
	}
}
