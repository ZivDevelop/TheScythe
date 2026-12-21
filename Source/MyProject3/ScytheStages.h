#pragma once

#include "CoreMinimal.h"

struct FScytheStageDef
{
	const TCHAR* Name;
	const TCHAR* Subtitle;
	uint8 Layout;      // see AScytheArena::Build
	uint8 BossId;      // see AScytheBoss
	int32 Waves;       // wave count before the gate opens
	float FogDensity;
	FLinearColor LightColor;
	FLinearColor FloorColor;
	FLinearColor WallColor;
};

namespace ScytheStages
{
	constexpr int32 Count = 5;

	inline const FScytheStageDef& Get(int32 I)
	{
		static const FScytheStageDef Defs[Count] =
		{
			{ TEXT("RAIN ALLEY"),        TEXT("Neon bleeds into the gutter"),   0, 1, 2, 0.040f, FLinearColor(1.0f, 0.08f, 0.45f), FLinearColor(0.07f, 0.075f, 0.1f), FLinearColor(0.085f, 0.04f, 0.045f) },
			{ TEXT("DEAD SCHOOL"),       TEXT("The last bell never rang"),      1, 0, 2, 0.045f, FLinearColor(0.5f, 0.9f, 0.6f),   FLinearColor(0.06f, 0.07f, 0.065f), FLinearColor(0.06f, 0.075f, 0.07f) },
			{ TEXT("ROOFTOP DISTRICT"),  TEXT("The city burns below"),          2, 2, 3, 0.020f, FLinearColor(1.0f, 0.2f, 0.25f),  FLinearColor(0.04f, 0.04f, 0.05f), FLinearColor(0.08f, 0.08f, 0.095f) },
			{ TEXT("SLAUGHTERHOUSE"),    TEXT("Hooks, chains, and hunger"),     3, 3, 3, 0.055f, FLinearColor(0.9f, 0.2f, 0.1f),   FLinearColor(0.08f, 0.04f, 0.04f), FLinearColor(0.16f, 0.12f, 0.11f) },
			{ TEXT("THE ABYSS"),         TEXT("Where devils go to be born"),    4, 4, 3, 0.075f, FLinearColor(0.6f, 0.1f, 1.0f),   FLinearColor(0.03f, 0.02f, 0.05f), FLinearColor(0.06f, 0.03f, 0.1f)  },
		};
		return Defs[FMath::Clamp(I, 0, Count - 1)];
	}

	inline const TCHAR* BossName(int32 Id)
	{
		static const TCHAR* N[Count] = { TEXT("GOREWARDEN"), TEXT("LEECH QUEEN"), TEXT("HOLLOW BELLRINGER"), TEXT("RAIN STALKER"), TEXT("THE ABYSSAL SCYTHE") };
		return N[FMath::Clamp(Id, 0, Count - 1)];
	}

	inline const TCHAR* BossTitle(int32 Id)
	{
		static const TCHAR* N[Count] = { TEXT("Demon of the Butcher's Rain"), TEXT("Demon of the Red Canal"), TEXT("Demon of the Last Toll"), TEXT("Demon of the Hunt"), TEXT("Demon of the End") };
		return N[FMath::Clamp(Id, 0, Count - 1)];
	}
}
