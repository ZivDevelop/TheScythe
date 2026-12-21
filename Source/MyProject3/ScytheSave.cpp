#include "ScytheSave.h"
#include "ScytheSession.h"

#include "Kismet/GameplayStatics.h"

namespace
{
	const TCHAR* SlotName = TEXT("ScytheSave");
	UScytheSave* GCache = nullptr;
	// Filming (-ScytheCapture) and the scripted smoke test never read or write the player's real save.
	bool IsIsolated()
	{
		static const bool b = FString(FCommandLine::Get()).Contains(TEXT("-ScytheCapture=")) || FString(FCommandLine::Get()).Contains(TEXT("-ScytheAutoTest"));
		return b;
	}
}

UScytheSave* UScytheSave::Get()
{
	if (GCache && IsValid(GCache)) return GCache;

	USaveGame* Loaded = (!IsIsolated() && UGameplayStatics::DoesSaveGameExist(SlotName, 0)) ? UGameplayStatics::LoadGameFromSlot(SlotName, 0) : nullptr;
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
	if (IsIsolated()) return;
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

// ---------------------------------------------------------------- meta progression

namespace
{
	constexpr int32 MaxUpgradeLevel = 5;
	constexpr int32 NumUpgrades = 4;
}

int32 UScytheSave::GetAshes() { UScytheSave* S = Get(); return S ? S->Ashes : 0; }

void UScytheSave::AddAshes(int32 Amount)
{
	if (UScytheSave* S = Get()) { S->Ashes = FMath::Max(0, S->Ashes + Amount); Flush(); }
}

int32 UScytheSave::GetUpgradeLevel(int32 Id)
{
	UScytheSave* S = Get();
	if (!S || Id < 0 || Id >= NumUpgrades) return 0;
	return S->UpgradeLevels.IsValidIndex(Id) ? S->UpgradeLevels[Id] : 0;
}

int32 UScytheSave::UpgradeCost(int32 Id)
{
	const int32 L = GetUpgradeLevel(Id);
	return L >= MaxUpgradeLevel ? -1 : 120 * (L + 1);
}

bool UScytheSave::BuyUpgrade(int32 Id)
{
	UScytheSave* S = Get();
	const int32 Cost = UpgradeCost(Id);
	if (!S || Cost < 0 || S->Ashes < Cost) return false;
	while (S->UpgradeLevels.Num() < NumUpgrades) S->UpgradeLevels.Add(0);
	S->Ashes -= Cost;
	S->UpgradeLevels[Id]++;
	Flush();
	return true;
}

bool UScytheSave::IsFormUnlocked(int32 Form)
{
	UScytheSave* S = Get();
	return S && (S->FormMask & (1 << Form)) != 0;
}

int32 UScytheSave::FormCost(int32 Form) { return Form == 1 ? 500 : (Form == 2 ? 800 : 0); }

bool UScytheSave::UnlockOrEquipForm(int32 Form)
{
	UScytheSave* S = Get();
	if (!S || Form < 0 || Form > 2) return false;
	if (!IsFormUnlocked(Form))
	{
		if (S->Ashes < FormCost(Form)) return false;
		S->Ashes -= FormCost(Form);
		S->FormMask |= (1 << Form);
	}
	S->SelectedForm = Form;
	Flush();
	return true;
}

int32 UScytheSave::GetSelectedForm() { UScytheSave* S = Get(); return S ? S->SelectedForm : 0; }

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
