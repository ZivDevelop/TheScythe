#include "ScytheSave.h"
#include "ScytheSession.h"

#include "Kismet/GameplayStatics.h"

namespace
{
	const TCHAR* SlotName = TEXT("ScytheSave");
	UScytheSave* GCache = nullptr;
}

UScytheSave* UScytheSave::Get()
{
	if (GCache && IsValid(GCache)) return GCache;

	USaveGame* Loaded = UGameplayStatics::DoesSaveGameExist(SlotName, 0) ? UGameplayStatics::LoadGameFromSlot(SlotName, 0) : nullptr;
	GCache = Cast<UScytheSave>(Loaded);
	if (!GCache)
	{
		GCache = Cast<UScytheSave>(UGameplayStatics::CreateSaveGameObject(UScytheSave::StaticClass()));
	}
	if (GCache) GCache->AddToRoot(); // survive level reloads
	return GCache;
}

void UScytheSave::Flush()
{
	if (UScytheSave* S = Get())
	{
		UGameplayStatics::SaveGameToSlot(S, SlotName, 0);
	}
}

int32 UScytheSave::SubmitScore(const FString& Key, const FScytheScoreEntry& Entry)
{
	UScytheSave* S = Get();
	if (!S) return -1;

	FScytheBoard& B = S->Boards.FindOrAdd(Key);
	int32 Place = B.Entries.Num();
	for (int32 i = 0; i < B.Entries.Num(); ++i)
	{
		if (Entry.Score > B.Entries[i].Score)
		{
			Place = i;
			break;
		}
	}
	if (Place >= 10) return -1;

	B.Entries.Insert(Entry, Place);
	if (B.Entries.Num() > 10) B.Entries.SetNum(10);
	Flush();
	return Place;
}

TArray<FScytheScoreEntry> UScytheSave::GetBoard(const FString& Key)
{
	if (UScytheSave* S = Get())
	{
		if (const FScytheBoard* B = S->Boards.Find(Key)) return B->Entries;
	}
	return TArray<FScytheScoreEntry>();
}

void UScytheSave::LoadSettings()
{
	if (UScytheSave* S = Get())
	{
		if (S->bHasSettings)
		{
			ScytheSession::Settings.Sensitivity = S->Sensitivity;
			ScytheSession::Settings.Fov = S->Fov;
			ScytheSession::Settings.bGore = S->bGore;
			ScytheSession::Settings.Volume = S->Volume;
		}
	}
}

void UScytheSave::SaveSettings()
{
	if (UScytheSave* S = Get())
	{
		S->bHasSettings = true;
		S->Sensitivity = ScytheSession::Settings.Sensitivity;
		S->Fov = ScytheSession::Settings.Fov;
		S->bGore = ScytheSession::Settings.bGore;
		S->Volume = ScytheSession::Settings.Volume;
		Flush();
	}
}
