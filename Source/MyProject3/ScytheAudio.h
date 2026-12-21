#pragma once

#include "CoreMinimal.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UObjectGlobals.h"
#include "ScytheSession.h"

// Null-safe audio helpers. Sounds live in /Game/Audio (imported from SourceAssets/Audio by
// Content/Python/import_audio.py). If an asset is missing the call is silently skipped, so the
// game never breaks because of audio.
namespace ScytheAudio
{
	inline USoundBase* Get(const TCHAR* Name)
	{
		static TMap<FString, USoundBase*> Cache;
		const FString Key(Name);
		if (USoundBase** Found = Cache.Find(Key))
		{
			return *Found;
		}
		const FString Path = FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name);
		USoundBase* S = Cast<USoundBase>(StaticLoadObject(USoundBase::StaticClass(), nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet));
		if (S) S->AddToRoot(); // survives GC; the cache holds a raw pointer
		Cache.Add(Key, S);     // missing assets are cached as nullptr: no repeated disk probes
		return S;
	}

	inline void Play2D(UObject* World, const TCHAR* Name, float Vol = 1.f, float Pitch = 1.f)
	{
		if (!World) return;
		if (USoundBase* S = Get(Name))
		{
			UGameplayStatics::PlaySound2D(World, S, Vol * ScytheSession::Settings.Volume, Pitch);
		}
	}

	inline void PlayAt(UObject* World, const TCHAR* Name, const FVector& Loc, float Vol = 1.f, float Pitch = 1.f)
	{
		if (!World) return;
		if (USoundBase* S = Get(Name))
		{
			UGameplayStatics::PlaySoundAtLocation(World, S, Loc, Vol * ScytheSession::Settings.Volume, Pitch);
		}
	}
}
