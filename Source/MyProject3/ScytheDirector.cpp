#include "ScytheDirector.h"
#include "ScythePlayer.h"
#include "ScytheFoe.h"
#include "ScytheEnemy.h"
#include "ScytheBoss.h"
#include "ScytheArena.h"
#include "ScytheProjectile.h"
#include "ScytheHUD.h"
#include "ScytheAssets.h"
#include "ScytheSession.h"
#include "ScytheSave.h"
#include "ScytheStages.h"
#include "ScytheAudio.h"
#include "ScytheBlood.h"
#include "ScytheGore.h"
#include "Components/AudioComponent.h"

#include "Engine/World.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PointLight.h"
#include "Components/PointLightComponent.h"
#include "Engine/SkyLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/PlatformTime.h"
#include "Misc/DateTime.h"
#include "UnrealClient.h"
#include "Engine/DamageEvents.h"
#include "Misc/Paths.h"
#include "Stats/Stats.h"

bool UScytheDirector::ShouldCreateSubsystem(UObject* Outer) const
{
	if (!Super::ShouldCreateSubsystem(Outer)) return false;
	const UWorld* W = Cast<UWorld>(Outer);
	return W && W->IsGameWorld() && W->GetNetMode() != NM_DedicatedServer;
}

bool UScytheDirector::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UScytheDirector::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UScytheDirector, STATGROUP_Tickables);
}


void UScytheDirector::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	InWorld.GetTimerManager().SetTimer(SetupTimer, FTimerDelegate::CreateUObject(this, &UScytheDirector::TrySetup), 0.25f, true);
}

FString UScytheDirector::UpgradeName(int32 Id)
{
	switch (Id)
	{
	case 0: return TEXT("BLOODLUST");
	case 1: return TEXT("RAZOR EDGE");
	case 2: return TEXT("IRON VEINS");
	case 3: return TEXT("PHANTOM STEP");
	default: return TEXT("LEECH");
	}
}

FString UScytheDirector::UpgradeDesc(int32 Id)
{
	switch (Id)
	{
	case 0: return TEXT("+25% blood gained");
	case 1: return TEXT("+20% damage");
	case 2: return TEXT("+2000 max HP, heal 3000");
	case 3: return TEXT("-30% dodge cooldown");
	default: return TEXT("+4% lifesteal");
	}
}

// -------------------------------------------------------------- Setup

void UScytheDirector::TrySetup()
{
	UWorld* W = GetWorld();
	if (!W) return;
	APlayerController* PC = UGameplayStatics::GetPlayerController(W, 0);
	if (!PC) return;

	APawn* Old = PC->GetPawn();
	AScythePlayer* P = Cast<AScythePlayer>(Old);

	if (!P)
	{
		const FVector Loc = Old ? Old->GetActorLocation() : FVector(0.f, 0.f, 200.f);
		const FRotator Rot = Old ? Old->GetActorRotation() : FRotator::ZeroRotator;

		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		P = W->SpawnActor<AScythePlayer>(AScythePlayer::StaticClass(), Loc + FVector(0.f, 0.f, 40.f), FRotator(0.f, Rot.Yaw, 0.f), SP);
		if (!P) return;

		PC->Possess(P);
		if (Old) Old->Destroy();
		PC->SetControlRotation(FRotator(-10.f, Rot.Yaw, 0.f));
	}

	Player = P;
	PC->ClientSetHUD(AScytheHUD::StaticClass());
	W->GetTimerManager().ClearTimer(SetupTimer);

	UScytheSave::LoadSettings();
	BuildMood();

	if (ScytheSession::bAutoStart)
	{
		ScytheSession::bAutoStart = false;
		StartRunNow();
	}
	else
	{
		EnterMainMenu();
	}
}

void UScytheDirector::BuildMood()
{
	if (bMoodBuilt) return;
	bMoodBuilt = true;
	UWorld* W = GetWorld();

	// Unbound post-process volume: grading, grain, vignette, optional ink-outline material
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	PostVolume = W->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP);
	if (PostVolume)
	{
		PostVolume->bUnbound = true;
		PostVolume->BlendWeight = 1.f;
		PostVolume->Priority = 50.f;

		FPostProcessSettings& S = PostVolume->Settings;
		// Clean, readable cartoon look: no grain, no colour fringing, a light vignette, vivid but not garish colours.
		S.bOverride_FilmGrainIntensity = true;      S.FilmGrainIntensity = 0.f;
		S.bOverride_BloomIntensity = true;          S.BloomIntensity = 0.5f;
		S.bOverride_VignetteIntensity = true;       S.VignetteIntensity = 0.25f;
		S.bOverride_SceneFringeIntensity = true;    S.SceneFringeIntensity = 0.f;
		S.bOverride_SceneColorTint = true;          S.SceneColorTint = FLinearColor(1.f, 0.97f, 0.98f);
		S.bOverride_ColorSaturation = true;         S.ColorSaturation = FVector4(1.12f, 1.12f, 1.12f, 1.f);
		S.bOverride_ColorContrast = true;           S.ColorContrast = FVector4(1.05f, 1.05f, 1.05f, 1.f);
		S.bOverride_AutoExposureBias = true;        S.AutoExposureBias = 0.9f;
		S.bOverride_MotionBlurAmount = true;        S.MotionBlurAmount = 0.f;

		// Optional: cel-shade + ink outline, generated by Content/Python/scythe_setup.py
		if (UMaterialInterface* Ink = ScytheAssets::Load<UMaterialInterface>(TEXT("/Game/Materials/PP_InkOutline.PP_InkOutline")))
		{
			S.AddBlendable(Ink, 1.f);
		}
	}

	// Clean cartoon lighting: a soft warm key light plus a sky fill so shapes read clearly, no pitch-black areas.
	ADirectionalLight* Key = nullptr;
	ADirectionalLight* Fill = nullptr;
	static const FName FillTag(TEXT("ScytheFill"));
	for (TActorIterator<ADirectionalLight> It(W); It; ++It)
	{
		if (It->ActorHasTag(FillTag)) Fill = *It; else if (!Key) Key = *It;
	}
	// shadowless fill from the opposite side: lifts the walls' shadowed bases out of pure black
	if (!Fill)
	{
		Fill = W->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FVector(0.f, 0.f, 900.f), FRotator(-30.f, 215.f, 0.f), SP);
		if (Fill) Fill->Tags.Add(FillTag);
	}
	if (Fill && Fill->GetLightComponent())
	{
		UDirectionalLightComponent* FL = Cast<UDirectionalLightComponent>(Fill->GetLightComponent());
		FL->SetMobility(EComponentMobility::Movable);
		FL->SetIntensity(1.8f);
		FL->SetLightColor(FLinearColor(0.45f, 0.55f, 1.f));
		FL->SetCastShadows(false);
	}
	if (!Key)
	{
		Key = W->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FVector(0.f, 0.f, 800.f), FRotator(-52.f, 35.f, 0.f), SP);
	}
	if (Key && Key->GetLightComponent())
	{
		UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(Key->GetLightComponent());
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensity(2.8f);
		L->SetLightColor(FLinearColor(0.55f, 0.65f, 1.f));
		L->SetCastShadows(true);
		L->DynamicShadowCascades = 2;          // cheap on a GTX 1650
		L->DynamicShadowDistanceMovableLight = 4500.f;
	}
	ASkyLight* Sky = nullptr;
	for (TActorIterator<ASkyLight> It(W); It; ++It) { Sky = *It; break; }
	if (!Sky)
	{
		Sky = W->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FVector(0.f, 0.f, 600.f), FRotator::ZeroRotator, SP);
	}
	if (Sky && Sky->GetLightComponent())
	{
		USkyLightComponent* L = Cast<USkyLightComponent>(Sky->GetLightComponent());
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensity(1.2f);
		L->SetLightColor(FLinearColor(0.4f, 0.5f, 0.95f));
		L->bLowerHemisphereIsBlack = false;
		L->RecaptureSky();
	}

	// Heavier, murkier air
	AExponentialHeightFog* FogActor = nullptr;
	for (TActorIterator<AExponentialHeightFog> It(W); It; ++It)
	{
		FogActor = *It;
		break;
	}
	if (!FogActor)
	{
		FogActor = W->SpawnActor<AExponentialHeightFog>(AExponentialHeightFog::StaticClass(), FVector(0.f, 0.f, 0.f), FRotator::ZeroRotator, SP);
	}
	if (FogActor && FogActor->GetComponent())
	{
		FogActor->GetComponent()->SetFogDensity(0.045f);
	}
	Fog = FogActor;
}

void UScytheDirector::UpdateMood(float Dt)
{
	// Lightning
	LightningAge += Dt;
	NextLightning -= Dt;
	if (NextLightning <= 0.f)
	{
		NextLightning = FMath::FRandRange(5.f, 14.f);
		LightningAge = 0.f;
	}
	LightningFlash = 0.f;
	if (LightningAge < 0.5f)
	{
		// double flash
		LightningFlash = FMath::Max(FMath::Clamp(1.f - LightningAge * 8.f, 0.f, 1.f),
			(LightningAge > 0.15f) ? FMath::Clamp(1.f - (LightningAge - 0.15f) * 6.f, 0.f, 1.f) : 0.f);
	}

	if (!PostVolume) return;
	const AScythePlayer* P = Player.Get();
	const float Hurt = P ? P->HurtFlash : 0.f;
	const float LowHp = P ? FMath::Clamp(1.f - (P->Health / FMath::Max(P->MaxHealth, 1.f)) * 2.f, 0.f, 1.f) : 0.f;
	const float Hyb = (P && P->bHybrid) ? 1.f : 0.f;
	const float Pulse = LowHp * (0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 7.f));

	FPostProcessSettings& S = PostVolume->Settings;
	S.VignetteIntensity = FMath::Clamp(0.25f + Hurt * 0.4f + LowHp * 0.25f + Pulse * 0.15f, 0.f, 0.8f);
	S.SceneFringeIntensity = Hurt * 2.f;
	const float R = 1.f;
	const float G = 0.97f - 0.3f * (Hurt + Hyb * 0.25f);
	S.SceneColorTint = FLinearColor(R, FMath::Max(0.5f, G), FMath::Max(0.5f, G + 0.01f));
	const float Sat = 1.12f + Hyb * 0.25f;
	S.ColorSaturation = FVector4(Sat, Sat, Sat, 1.f);
	S.AutoExposureBias = 0.9f + LightningFlash * 0.8f;
}

// -------------------------------------------------------------- Helpers

AScytheBoss* UScytheDirector::GetBoss() const { return Boss.Get(); }

bool UScytheDirector::IsRunFlow() const
{
	switch (Flow)
	{
	case EScytheFlow::Intermission:
	case EScytheFlow::Active:
	case EScytheFlow::GateOpen:
	case EScytheFlow::BossIntro:
	case EScytheFlow::BossFight:
	case EScytheFlow::StageClear:
	case EScytheFlow::Dying:
		return true;
	default:
		return false;
	}
}

int32 UScytheDirector::GetWavesInStage() const
{
	return ScytheStages::Get(StageIndex).Waves;
}

FVector UScytheDirector::GetGateLocation() const
{
	const AScytheArena* A = Arena.Get();
	return A ? A->GetGatePos() : FVector::ZeroVector;
}

void UScytheDirector::SetBanner(const FString& Title, const FString& Sub)
{
	BannerTitle = Title;
	BannerSub = Sub;
	BannerAge = 0.f;
}

void UScytheDirector::ShowCursor(bool bShow)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
	if (!PC) return;
	PC->bShowMouseCursor = bShow;
	if (bShow)
	{
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
	}
	else
	{
		PC->SetInputMode(FInputModeGameOnly());
	}
}

void UScytheDirector::PlacePlayer(const FVector& Loc, float Yaw)
{
	AScythePlayer* P = Player.Get();
	APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
	if (!P) return;
	P->TeleportTo(Loc, FRotator(0.f, Yaw, 0.f));
	if (PC) PC->SetControlRotation(FRotator(-10.f, Yaw, 0.f));
}

bool UScytheDirector::EdgePressed(const FKey& Key)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
	if (!PC) return false;
	const bool bDown = PC->IsInputKeyDown(Key);
	bool& Prev = KeyPrev.FindOrAdd(Key);
	const bool bEdge = bDown && !Prev;
	Prev = bDown;
	return bEdge;
}

void UScytheDirector::ClearFoes(bool bAll)
{
	UWorld* W = GetWorld();
	for (TActorIterator<AScytheFoe> It(W); It; ++It)
	{
		if (*It) It->Destroy();
	}
	for (TActorIterator<AScytheProjectile> It(W); It; ++It)
	{
		if (*It) It->Destroy();
	}
	if (bAll) Boss = nullptr;
}

// -------------------------------------------------------------- Menus

bool UScytheDirector::IsMenuVisible() const
{
	if (bPaused) return true;
	switch (Flow)
	{
	case EScytheFlow::MainMenu:
	case EScytheFlow::DifficultyPick:
	case EScytheFlow::Leaderboard:
	case EScytheFlow::Settings:
	case EScytheFlow::Hub:
	case EScytheFlow::Results:
		return true;
	default:
		return false;
	}
}

FString UScytheDirector::GetMenuTitle() const
{
	if (bPaused) return TEXT("PAUSED");
	switch (Flow)
	{
	case EScytheFlow::MainMenu:       return TEXT("THE SCYTHE");
	case EScytheFlow::DifficultyPick: return TEXT("CHOOSE YOUR TORMENT");
	case EScytheFlow::Leaderboard:    return TEXT("HALL OF THE SLAIN");
	case EScytheFlow::Settings:       return TEXT("SETTINGS");
	case EScytheFlow::Hub:            return FString::Printf(TEXT("THE CELLAR  -  %d ASHES"), UScytheSave::GetAshes());
	case EScytheFlow::Results:        return Result.bVictory ? TEXT("ALL DEVILS SLAIN") : TEXT("YOU DIED");
	default:                          return FString();
	}
}

TArray<FString> UScytheDirector::GetMenuLabels() const
{
	TArray<FString> L;
	if (bPaused)
	{
		L = { TEXT("RESUME"), TEXT("RESTART RUN"), TEXT("MAIN MENU"), TEXT("QUIT") };
		return L;
	}
	switch (Flow)
	{
	case EScytheFlow::MainMenu:
		L = { TEXT("START RUN"), TEXT("THE CELLAR"), TEXT("WEEKLY CHALLENGE"), TEXT("LEADERBOARD"), TEXT("SETTINGS"), TEXT("QUIT") };
		break;
	case EScytheFlow::Hub:
	{
		static const TCHAR* UpName[4] = { TEXT("VITALITY"), TEXT("FURY"), TEXT("BLOODLUST"), TEXT("FLEET FOOT") };
		for (int32 i = 0; i < 4; ++i)
		{
			const int32 Lv = UScytheSave::GetUpgradeLevel(i), Cost = UScytheSave::UpgradeCost(i);
			L.Add(Cost < 0 ? FString::Printf(TEXT("%s   LV %d / 5   MAX"), UpName[i], Lv) : FString::Printf(TEXT("%s   LV %d / 5   %d ASHES"), UpName[i], Lv, Cost));
		}
		static const TCHAR* FormName[3] = { TEXT("TWIN SICKLES"), TEXT("REAPER SCYTHE"), TEXT("BLOODFANG") };
		for (int32 f = 0; f < 3; ++f)
		{
			const bool bOwn = UScytheSave::IsFormUnlocked(f);
			const bool bSel = UScytheSave::GetSelectedForm() == f;
			L.Add(FString::Printf(TEXT("%s   %s"), FormName[f], bSel ? TEXT("EQUIPPED") : (bOwn ? TEXT("EQUIP") : *FString::Printf(TEXT("UNLOCK  %d ASHES"), UScytheSave::FormCost(f)))));
		}
		L.Add(TEXT("BACK"));
		break;
	}
	case EScytheFlow::DifficultyPick:
		L = { TEXT("EASY"), TEXT("NORMAL"), TEXT("HARD"), TEXT("NIGHTMARE"), TEXT("BACK") };
		break;
	case EScytheFlow::Leaderboard:
		L = { TEXT("BACK") };
		break;
	case EScytheFlow::Settings:
		L.Add(FString::Printf(TEXT("SENSITIVITY     <  %.1f  >"), ScytheSession::Settings.Sensitivity));
		L.Add(FString::Printf(TEXT("FIELD OF VIEW    <  %d  >"), FMath::RoundToInt(ScytheSession::Settings.Fov)));
		L.Add(FString::Printf(TEXT("GORE             <  %s  >"), ScytheSession::Settings.bGore ? TEXT("FULL") : TEXT("REDUCED")));
		L.Add(FString::Printf(TEXT("VOLUME           <  %d%%  >"), FMath::RoundToInt(ScytheSession::Settings.Volume * 100.f)));
		L.Add(TEXT("BACK"));
		break;
	case EScytheFlow::Results:
		L = { TEXT("PLAY AGAIN"), TEXT("MAIN MENU") };
		break;
	default:
		break;
	}
	return L;
}

static FString HubHint(int32 Index);

FString UScytheDirector::GetMenuHint(int32 Index) const
{
	if (bPaused) return FString();
	if (Flow == EScytheFlow::DifficultyPick)
	{
		switch (Index)
		{
		case 0: return TEXT("Weaker devils, slower telegraphs, more blood. Learn the fights.");
		case 1: return TEXT("The intended experience.");
		case 2: return TEXT("Tougher, faster devils. Score x1.5.");
		case 3: return TEXT("Devils hit to kill and barely warn you. Score x2.5.");
		default: return FString();
		}
	}
	if (Flow == EScytheFlow::Hub) return HubHint(Index);
	if (Flow == EScytheFlow::MainMenu)
	{
		switch (Index)
		{
		case 0: return TEXT("Five stages. Each ends with a devil.");
		case 1: return TEXT("Spend ashes from past runs on permanent upgrades and weapon forms.");
		case 2: return TEXT("This week's fixed seed:  ") + ScytheSession::WeeklyDescription();
		case 3: return TEXT("Your best runs, per difficulty.");
		default: return FString();
		}
	}
	return FString();
}

static FString HubHint(int32 Index)
{
	switch (Index)
	{
	case 0: return TEXT("+1500 max health per level. Permanent.");
	case 1: return TEXT("+10% damage per level. Permanent.");
	case 2: return TEXT("+12% blood gained per level. Permanent.");
	case 3: return TEXT("-8% dodge cooldown per level. Permanent.");
	case 4: return TEXT("The starting form. Balanced, with a three-hit combo.");
	case 5: return TEXT("Heavy. +40% damage, 8% slower movement.");
	case 6: return TEXT("Fast. -10% damage, +6% lifesteal, +30% blood gain, quicker dodge.");
	default: return TEXT("Ashes drop at the end of every run. Weekly runs ignore all of this.");
	}
}

const TCHAR* UScytheDirector::LbTabName(int32 Tab)
{
	static const TCHAR* N[5] = { TEXT("EASY"), TEXT("NORMAL"), TEXT("HARD"), TEXT("NIGHTMARE"), TEXT("WEEKLY") };
	return N[FMath::Clamp(Tab, 0, 4)];
}

FString UScytheDirector::LeaderboardKey() const
{
	if (LbTab >= 4)
	{
		return FString::Printf(TEXT("WEEKLY-%d"), ScytheSession::CurrentWeekSeed());
	}
	return FString(LbTabName(LbTab));
}

void UScytheDirector::EnterMainMenu()
{
	ScytheSession::ClearWeekly();
	UWorld* W = GetWorld();
	ClearFoes(true);
	if (AScytheArena* Old = Arena.Get()) Old->Teardown();
	Arena = AScytheArena::Build(W, 0);

	if (AScythePlayer* P = Player.Get())
	{
		P->bFrozen = true;
		if (AScytheArena* A = Arena.Get()) PlacePlayer(A->GetOrigin() + FVector(-300.f, 0.f, 130.f), 20.f);
	}
	if (Fog.IsValid() && Fog->GetComponent()) Fog->GetComponent()->SetFogDensity(ScytheStages::Get(0).FogDensity);

	Flow = EScytheFlow::MainMenu;
	FlowTime = 0.f;
	MenuIndex = 0;
	bPaused = false;
	BannerTitle.Reset();
	BannerSub.Reset();
	ShowCursor(true);
}

void UScytheDirector::MenuHover(int32 Index)
{
	if (Index != MenuIndex) ScytheAudio::Play2D(GetWorld(), TEXT("ui_move"), 0.5f);
	MenuIndex = Index;
}

void UScytheDirector::MenuActivate(int32 Index)
{
	ScytheAudio::Play2D(GetWorld(), TEXT("ui_select"), 0.7f);
	if (bPaused)
	{
		switch (Index)
		{
		case 0: SetPaused(false); break;
		case 1: SetPaused(false); ReloadLevel(true); break;
		case 2: SetPaused(false); ReloadLevel(false); break;
		default: QuitGameNow(); break;
		}
		return;
	}

	switch (Flow)
	{
	case EScytheFlow::MainMenu:
		switch (Index)
		{
		case 0: Flow = EScytheFlow::DifficultyPick; FlowTime = 0.f; MenuIndex = 1; break;
		case 1: Flow = EScytheFlow::Hub; FlowTime = 0.f; MenuIndex = 0; break;
		case 2: ScytheSession::ApplyWeekly(); BeginRun(); break;
		case 3: Flow = EScytheFlow::Leaderboard; FlowTime = 0.f; MenuIndex = 0; LbTab = FMath::Clamp(ScytheSession::Difficulty, 0, 3); break;
		case 4: Flow = EScytheFlow::Settings; FlowTime = 0.f; MenuIndex = 0; break;
		default: QuitGameNow(); break;
		}
		break;

	case EScytheFlow::Hub:
		if (Index <= 3) { if (!UScytheSave::BuyUpgrade(Index)) ScytheAudio::Play2D(GetWorld(), TEXT("ui_move"), 0.3f); }
		else if (Index <= 6) { UScytheSave::UnlockOrEquipForm(Index - 4); }
		else MenuBack();
		break;

	case EScytheFlow::DifficultyPick:
		if (Index >= 0 && Index <= 3)
		{
			ScytheSession::ClearWeekly();
			ScytheSession::Difficulty = Index;
			BeginRun();
		}
		else
		{
			MenuBack();
		}
		break;

	case EScytheFlow::Leaderboard:
		MenuBack();
		break;

	case EScytheFlow::Settings:
		if (Index == 4) MenuBack();
		else MenuAdjust(+1);
		break;

	case EScytheFlow::Results:
		if (Index == 0) ReloadLevel(true);
		else ReloadLevel(false);
		break;

	default:
		break;
	}
}

void UScytheDirector::MenuAdjust(int32 Dir)
{
	if (bPaused) return;
	if (Flow == EScytheFlow::Leaderboard)
	{
		LbTab = (LbTab + Dir + 5) % 5;
		return;
	}
	if (Flow != EScytheFlow::Settings) return;

	FScytheSettings& S = ScytheSession::Settings;
	switch (MenuIndex)
	{
	case 0: S.Sensitivity = FMath::Clamp(FMath::RoundToFloat((S.Sensitivity + Dir * 0.1f) * 10.f) / 10.f, 0.3f, 2.5f); break;
	case 1: S.Fov = FMath::Clamp(S.Fov + Dir * 5.f, 70.f, 110.f); break;
	case 2: S.bGore = !S.bGore; break;
	case 3: S.Volume = FMath::Clamp(FMath::RoundToFloat((S.Volume + Dir * 0.1f) * 10.f) / 10.f, 0.f, 1.f); break;
	default: break;
	}
}

void UScytheDirector::MenuBack()
{
	if (bPaused)
	{
		SetPaused(false);
		return;
	}
	switch (Flow)
	{
	case EScytheFlow::DifficultyPick:
	case EScytheFlow::Leaderboard:
		Flow = EScytheFlow::MainMenu; FlowTime = 0.f; MenuIndex = 0; break;
	case EScytheFlow::Hub:
		Flow = EScytheFlow::MainMenu; FlowTime = 0.f; MenuIndex = 1; break;
	case EScytheFlow::Settings:
		UScytheSave::SaveSettings();
		Flow = EScytheFlow::MainMenu; FlowTime = 0.f; MenuIndex = 4; break;
	default:
		break;
	}
}

void UScytheDirector::UpdateMenuInput()
{
	const int32 Count = GetMenuLabels().Num();
	if (Count <= 0) return;

	const bool bUp = EdgePressed(EKeys::Up) | EdgePressed(EKeys::W) | EdgePressed(EKeys::Gamepad_DPad_Up);
	const bool bDown = EdgePressed(EKeys::Down) | EdgePressed(EKeys::S) | EdgePressed(EKeys::Gamepad_DPad_Down);
	const bool bLeft = EdgePressed(EKeys::Left) | EdgePressed(EKeys::A) | EdgePressed(EKeys::Gamepad_DPad_Left);
	const bool bRight = EdgePressed(EKeys::Right) | EdgePressed(EKeys::D) | EdgePressed(EKeys::Gamepad_DPad_Right);
	const bool bOk = EdgePressed(EKeys::Enter) | EdgePressed(EKeys::SpaceBar) | EdgePressed(EKeys::Gamepad_FaceButton_Bottom);
	const bool bBack = EdgePressed(EKeys::BackSpace) | EdgePressed(EKeys::Gamepad_FaceButton_Right);

	if (bUp || bDown) ScytheAudio::Play2D(GetWorld(), TEXT("ui_move"), 0.5f);
	if (bUp) MenuIndex = (MenuIndex - 1 + Count) % Count;
	if (bDown) MenuIndex = (MenuIndex + 1) % Count;
	MenuIndex = FMath::Clamp(MenuIndex, 0, Count - 1);
	if (bLeft) MenuAdjust(-1);
	if (bRight) MenuAdjust(+1);
	if (bOk) MenuActivate(MenuIndex);
	else if (bBack) MenuBack();
}

bool UScytheDirector::CanPause() const
{
	return (Flow == EScytheFlow::Active || Flow == EScytheFlow::GateOpen || Flow == EScytheFlow::BossFight ||
		(Flow == EScytheFlow::Intermission && !bUpgradePending));
}

void UScytheDirector::SetPaused(bool bNewPaused)
{
	bPaused = bNewPaused;
	MenuIndex = 0;
	UGameplayStatics::SetGamePaused(GetWorld(), bPaused);
	ShowCursor(bPaused);
}

void UScytheDirector::QuitGameNow()
{
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
	{
		PC->ConsoleCommand(TEXT("quit"));
	}
}

void UScytheDirector::ReloadLevel(bool bAutoStartRun)
{
	ScytheSession::bAutoStart = bAutoStartRun;
	UGameplayStatics::SetGamePaused(GetWorld(), false);
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.f);
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)));
}

// -------------------------------------------------------------- Run flow

void UScytheDirector::BeginRun()
{
	// Reload so the player starts fresh and the per-run modifiers (glass cannon, etc.) apply.
	ReloadLevel(true);
}

void UScytheDirector::StartRunNow()
{
	RunTime = 0.f;
	Wave = 0;
	StageIndex = 0;
	BestRank = 0;
	bResultsDone = false;
	bPaused = false;
	Result = FScytheRunResult();
	if (AScythePlayer* P = Player.Get()) { P->bFrozen = false; P->ApplyMeta(); }
	ShowCursor(false);
	int32 FirstStage = 0; // test hook: -ScytheStage=N starts the run on stage N (used with -ScytheAutoPlay to measure fps per area)
	FParse::Value(FCommandLine::Get(), TEXT("ScytheStage="), FirstStage);
	EnterStage(FirstStage);
}

void UScytheDirector::EnterStage(int32 Index)
{
	UWorld* W = GetWorld();
	StageIndex = FMath::Clamp(Index, 0, ScytheStages::Count - 1);
	const FScytheStageDef& Def = ScytheStages::Get(StageIndex);

	ClearFoes(true);
	if (AScytheArena* Old = Arena.Get()) Old->Teardown();
	Arena = AScytheArena::Build(W, StageIndex);
	if (Fog.IsValid() && Fog->GetComponent()) Fog->GetComponent()->SetFogDensity(Def.FogDensity);

	if (AScytheArena* A = Arena.Get())
	{
		PlacePlayer(A->GetOrigin() + FVector(-A->GetHalfSize() * 0.3f, 0.f, 130.f), 0.f);
	}
	if (AScythePlayer* P = Player.Get())
	{
		P->bFrozen = false;
	}

	Queue.Reset();
	WaveInStage = 0;
	bGateOpen = false;
	bBossSpawned = false;
	bUpgradePending = false;
	bDoorPhase = false;
	WaveMod = 0;
	bAmbushWave = false;
	bAdvanceAfterBlessing = false;
	Flow = EScytheFlow::Intermission;
	FlowTime = 0.f;
	SetBanner(FString::Printf(TEXT("STAGE %d  -  %s"), StageIndex + 1, Def.Name), Def.Subtitle);
	if (StageIndex == 0 && ScytheSession::bWeekly)
	{
		BannerSub = TEXT("WEEKLY:  ") + ScytheSession::WeeklyDescription();
	}
}

void UScytheDirector::StartWave()
{
	++Wave;
	++WaveInStage;
	Queue.Reset();

	const int32 Grunts = FMath::Min(3 + Wave * 2, 16);
	const int32 Lungers = Wave >= 2 ? FMath::Min(Wave, 7) : 0;
	const int32 Brutes = Wave >= 3 ? FMath::Min((Wave - 1) / 2, 4) : 0;
	for (int32 i = 0; i < Grunts; ++i) Queue.Add(ScytheEnemyType::Grunt);
	for (int32 i = 0; i < Lungers; ++i) Queue.Add(ScytheEnemyType::Lunger);
	for (int32 i = 0; i < Brutes; ++i) Queue.Add(ScytheEnemyType::Brute);
	for (int32 i = Queue.Num() - 1; i > 0; --i)
	{
		Queue.Swap(i, FMath::RandRange(0, i));
	}
	if (WaveMod == 1)
	{
		const int32 Extra = Queue.Num() / 2;
		for (int32 i = 0; i < Extra; ++i) Queue.Add((i % 3 == 0) ? ScytheEnemyType::Lunger : ScytheEnemyType::Grunt);
		Queue.Add(ScytheEnemyType::Brute);
		bAmbushWave = true;
	}
	else if (WaveMod == 2)
	{
		Queue.SetNum(FMath::Max(3, (Queue.Num() * 6) / 10));
	}
	WaveMod = 0;
	if (StageIndex >= 2 && WaveInStage == GetWavesInStage())
	{
		Queue.Add(ScytheEnemyType::Devil); // popped first
	}

	Flow = EScytheFlow::Active;
	FlowTime = 0.f;
	SpawnTimer = 0.5f;
	SetBanner(FString::Printf(TEXT("WAVE %d / %d"), WaveInStage, GetWavesInStage()), TEXT(""));
}

void UScytheDirector::WaveCleared()
{
	AScythePlayer* P = Player.Get();
	if (P)
	{
		if (!ScytheSession::bNoHeal) P->Health = FMath::Min(P->MaxHealth, P->Health + P->MaxHealth * 0.12f);
		P->AddBlood(40.f);
		P->Score += 1000 * Wave;
		if (bAmbushWave) { P->Score += 3000 * Wave; bAmbushWave = false; }
	}

	if (WaveInStage >= GetWavesInStage())
	{
		// all waves done: open the fog gate
		bGateOpen = true;
		if (AScytheArena* A = Arena.Get()) A->SetGateOpen(true);
		Flow = EScytheFlow::GateOpen;
		FlowTime = 0.f;
		SetBanner(TEXT("THE FOG GATE OPENS"), TEXT("Walk into the glow to face the devil"));
		return;
	}

	Flow = EScytheFlow::Intermission;
	FlowTime = 0.f;
	bUpgradePending = true;
	bAdvanceAfterBlessing = false;
	SetBanner(FString::Printf(TEXT("WAVE %d CLEARED"), WaveInStage), TEXT("Choose a blessing  -  1 / 2 / 3, click, or D-pad left / up / right"));
	if (P) P->bFrozen = true;
	ShowCursor(true);

	TArray<int32> Pool = { 0, 1, 2, 3, 4 };
	for (int32 i = 0; i < 3; ++i)
	{
		const int32 Pick = FMath::RandRange(0, Pool.Num() - 1);
		UpgradeChoices[i] = Pool[Pick];
		Pool.RemoveAt(Pick);
	}
}

FString UScytheDirector::DoorName(int32 Id)
{
	switch (Id)
	{
	case 1: return TEXT("DOOR OF TEETH");
	case 2: return TEXT("DOOR OF CANDLES");
	default: return TEXT("DOOR OF ASH");
	}
}

FString UScytheDirector::DoorDesc(int32 Id)
{
	switch (Id)
	{
	case 1: return TEXT("Ambush: half again as many devils.\nSurvive it for a style bounty.");
	case 2: return TEXT("Sanctum: heal 35% of your health.\nThe next wave is smaller.");
	default: return TEXT("Skirmish: a standard wave.");
	}
}

void UScytheDirector::PickUpgrade(int32 Slot)
{
	if (!bUpgradePending) return;
	if (bDoorPhase) { ChooseDoor(Slot); return; }
	if (AScythePlayer* P = Player.Get())
	{
		P->ApplyUpgrade(UpgradeChoices[FMath::Clamp(Slot, 0, 2)]);
	}
	FlowTime = 0.f;
	if (bAdvanceAfterBlessing)
	{
		bUpgradePending = false;
		bAdvanceAfterBlessing = false;
		if (AScythePlayer* Pl = Player.Get()) Pl->bFrozen = false;
		ShowCursor(false);
		EnterStage(StageIndex + 1);
		return;
	}
	// next: choose the next door
	bDoorPhase = true;
	TArray<int32> Pool = { 0, 1, 2 };
	for (int32 i = 0; i < 2; ++i)
	{
		const int32 Pick = FMath::RandRange(0, Pool.Num() - 1);
		DoorChoices[i] = Pool[Pick];
		Pool.RemoveAt(Pick);
	}
	SetBanner(TEXT("TWO DOORS"), TEXT("Choose the next room  -  1 / 2, click, or D-pad left / up"));
}

void UScytheDirector::ChooseDoor(int32 Slot)
{
	const int32 Door = DoorChoices[FMath::Clamp(Slot, 0, 1)];
	WaveMod = Door;
	bDoorPhase = false;
	bUpgradePending = false;
	FlowTime = 0.f;
	if (AScythePlayer* P = Player.Get())
	{
		P->bFrozen = false;
		if (Door == 2) P->Health = FMath::Min(P->MaxHealth, P->Health + P->MaxHealth * 0.35f);
	}
	ShowCursor(false);
	SetBanner(DoorName(Door), Door == 1 ? TEXT("They are waiting in the dark...") : (Door == 2 ? TEXT("A moment of quiet. It will not last.") : TEXT("THEY ARE COMING...")));
}

void UScytheDirector::BeginBossIntro()
{
	UWorld* W = GetWorld();
	AScytheArena* A = Arena.Get();
	AScythePlayer* P = Player.Get();
	if (!A || !P) return;

	const FScytheStageDef& Def = ScytheStages::Get(StageIndex);
	ClearFoes(true);
	A->SetGateOpen(false);
	bGateOpen = false;

	// step through the fog: the player is placed opposite the devil
	PlacePlayer(A->GetOrigin() + FVector(A->GetHalfSize() * 0.4f, 0.f, 130.f), 180.f);
	P->bFrozen = true;

	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AScytheBoss* B = W->SpawnActor<AScytheBoss>(AScytheBoss::StaticClass(), A->GetBossSpawn() + FVector(0.f, 0.f, 120.f * 2.f), FRotator::ZeroRotator, SP);
	if (B)
	{
		B->Configure(Def.BossId);
		Boss = B;
	}
	bBossSpawned = (B != nullptr);

	Flow = EScytheFlow::BossIntro;
	FlowTime = 0.f;
	BannerTitle.Reset();
	ScytheAudio::Play2D(W, TEXT("boss_roar"), 1.f, 1.f);
}

void UScytheDirector::OnBossPhase(AScytheBoss* B, int32 NewPhase)
{
	if (!B) return;
	SetBanner(TEXT("THE DEVIL ENRAGES"), FString::Printf(TEXT("%s  -  PHASE %d"), *B->GetFoeName(), NewPhase + 1));
	const int32 Adds = 2 + NewPhase * 2;
	for (int32 i = 0; i < Adds; ++i)
	{
		const float Ang = FMath::FRandRange(0.f, 2.f * PI);
		const FVector Loc = B->GetActorLocation() + FVector(FMath::Cos(Ang), FMath::Sin(Ang), 0.f) * FMath::FRandRange(550.f, 900.f);
		SpawnEnemyAt((i % 3 == 2) ? ScytheEnemyType::Lunger : ScytheEnemyType::Grunt, FVector(Loc.X, Loc.Y, B->GetActorLocation().Z));
	}
}

void UScytheDirector::OnBossKilled(AScytheBoss* B)
{
	if (Flow == EScytheFlow::StageClear) return;
	Flow = EScytheFlow::StageClear;
	FlowTime = 0.f;
	SlowmoRemain = 1.6f;
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 0.25f);
	SetBanner(TEXT("DEVIL SLAIN"), B ? B->GetFoeName() : FString());
	ScytheAudio::Play2D(GetWorld(), TEXT("boss_death"), 1.f, 1.f);

	// the lesser devils die with their master
	for (TActorIterator<AScytheEnemy> It(GetWorld()); It; ++It)
	{
		AScytheEnemy* E = *It;
		if (E && !E->IsDead()) E->ReceiveHit(1.e9f, FVector::ZeroVector, true, nullptr);
	}
	for (TActorIterator<AScytheProjectile> It(GetWorld()); It; ++It)
	{
		if (*It) It->Destroy();
	}

	if (AScythePlayer* P = Player.Get())
	{
		P->Score += 5000 * (StageIndex + 1);
		if (!ScytheSession::bNoHeal) P->Health = FMath::Min(P->MaxHealth, P->Health + P->MaxHealth * 0.4f);
		P->AddBlood(60.f);
	}
}

void UScytheDirector::OnEnemyKilled(AScytheFoe* /*Enemy*/)
{
	// Counting is done per-tick; nothing extra required.
}

void UScytheDirector::ShowResults(bool bVictory)
{
	if (bResultsDone) return;
	bResultsDone = true;

	AScythePlayer* P = Player.Get();
	Result = FScytheRunResult();
	Result.bVictory = bVictory;
	Result.Stages = StageIndex + (bVictory ? 1 : 0);
	Result.BaseScore = P ? P->Score : 0;
	Result.BossBonus = static_cast<int64>(Result.Stages) * 4000;
	Result.TimeBonus = bVictory ? static_cast<int64>(FMath::Max(0.f, 2400.f - RunTime) * 5.f) : 0;
	Result.Total = static_cast<int64>((Result.BaseScore + Result.BossBonus + Result.TimeBonus) * ScytheSession::ScoreMult());
	Result.Time = RunTime;
	static const TCHAR* RankNames[] = { TEXT("D"), TEXT("C"), TEXT("B"), TEXT("A"), TEXT("S"), TEXT("SS"), TEXT("SSS") };
	Result.Rank = RankNames[FMath::Clamp(BestRank, 0, 6)];
	Result.Ashes = static_cast<int32>(Result.Total / 350) + Result.Stages * 80 + (bVictory ? 400 : 0);
	UScytheSave::AddAshes(Result.Ashes);

	FScytheScoreEntry E;
	E.Score = Result.Total;
	E.Stages = Result.Stages;
	E.Time = RunTime;
	E.Rank = Result.Rank;
	E.bVictory = bVictory;
	E.Date = FDateTime::Now().ToString(TEXT("%Y-%m-%d"));
	Result.Placement = UScytheSave::SubmitScore(ScytheSession::BoardKey(), E);

	if (P) P->bFrozen = true;
	Flow = EScytheFlow::Results;
	FlowTime = 0.f;
	MenuIndex = 0;
	BannerTitle.Reset();
	ShowCursor(true);
}

// -------------------------------------------------------------- Spawning

void UScytheDirector::SpawnEnemyAt(uint8 Type, const FVector& Loc)
{
	UWorld* W = GetWorld();
	AScythePlayer* P = Player.Get();
	if (!W) return;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	const FVector Target = P ? P->GetActorLocation() : Loc;
	const FRotator Face(0.f, (Target - Loc).Rotation().Yaw, 0.f);
	if (AScytheEnemy* E = W->SpawnActor<AScytheEnemy>(AScytheEnemy::StaticClass(), Loc + FVector(0.f, 0.f, 110.f), Face, SP))
	{
		E->Configure(Type, FMath::Max(Wave, 1));
	}
}

void UScytheDirector::SpawnEnemy(uint8 Type)
{
	AScythePlayer* P = Player.Get();
	AScytheArena* A = Arena.Get();
	if (!P || !A) return;

	const float Half = A->GetHalfSize() - 260.f;
	FVector Loc = A->GetOrigin();
	for (int32 Try = 0; Try < 12; ++Try)
	{
		const FVector Cand = A->GetOrigin() + FVector(FMath::FRandRange(-Half, Half), FMath::FRandRange(-Half, Half), 0.f);
		Loc = Cand;
		if (FVector::Dist2D(Cand, P->GetActorLocation()) > 900.f) break;
	}
	SpawnEnemyAt(Type, Loc);
}

// -------------------------------------------------------------- Tick

namespace
{
	// The music and the rain bed live outside the world: reopening the level (a new run, a retry) must not restart them.
	TWeakObjectPtr<UAudioComponent> GMusic;
	FName GMusicName;
	TWeakObjectPtr<UAudioComponent> GRain;
}

void UScytheDirector::SetMusic(const TCHAR* Name)
{
	if (GMusicName == FName(Name) && GMusic.IsValid())
	{
		MusicComp = GMusic.Get();
		return;
	}
	GMusicName = Name;
	CurrentMusic = FName(Name);

	if (GMusic.IsValid()) MusicComp = GMusic.Get();
	if (MusicComp)
	{
		MusicComp->bAutoDestroy = true;
		MusicComp->FadeOut(0.9f, 0.f);
		MusicComp = nullptr;
	}
	if (USoundBase* S = ScytheAudio::Get(Name))
	{
		MusicComp = UGameplayStatics::SpawnSound2D(GetWorld(), S, 0.01f, 1.f, 0.f, nullptr, true, false);
		GMusic = MusicComp;
		if (MusicComp)
		{
			MusicComp->bIsUISound = true; // keeps playing while the game is paused
			MusicComp->FadeIn(1.2f, 1.f);
		}
	}
}

// Only fighters get ink outlines: the post-process pass keys off custom depth, which only the hero, enemies and bosses write.
void UScytheDirector::MarkOutlined(float Dt)
{
	MarkTimer -= Dt;
	if (MarkTimer > 0.f) return;
	MarkTimer = 0.25f;
	auto Mark = [](AActor* A)
	{
		TInlineComponentArray<UPrimitiveComponent*> Comps(A);
		for (UPrimitiveComponent* C : Comps)
		{
			if (C && !C->bRenderCustomDepth && C->IsVisible()) { C->SetRenderCustomDepth(true); C->SetCustomDepthStencilValue(1); }
		}
	};
	if (AScythePlayer* P = Player.Get()) Mark(P);
	for (TActorIterator<AScytheFoe> It(GetWorld()); It; ++It) Mark(*It);
}

void UScytheDirector::UpdateAudio(float Dt)
{
	switch (Flow)
	{
	case EScytheFlow::MainMenu:
	case EScytheFlow::DifficultyPick:
	case EScytheFlow::Leaderboard:
	case EScytheFlow::Settings:
	case EScytheFlow::Hub:
	case EScytheFlow::Results:
		SetMusic(TEXT("music_menu"));
		break;
	case EScytheFlow::BossIntro:
	case EScytheFlow::BossFight:
	case EScytheFlow::Intermission:
	case EScytheFlow::Active:
	case EScytheFlow::GateOpen:
	case EScytheFlow::StageClear:
		SetMusic(TEXT("music_combat"));
		break;
	default: // Dying: let the current track fade naturally
		break;
	}

	const float Vol = ScytheSession::Settings.Volume;
	if (MusicComp) MusicComp->SetVolumeMultiplier(0.55f * Vol);

	if (GRain.IsValid()) RainComp = GRain.Get();
	if (!RainComp)
	{
		if (USoundBase* Rain = ScytheAudio::Get(TEXT("rain_loop")))
		{
			RainComp = UGameplayStatics::SpawnSound2D(GetWorld(), Rain, 0.01f, 1.f, 0.f, nullptr, true, false);
			GRain = RainComp;
			if (RainComp)
			{
				RainComp->bIsUISound = true;
				RainComp->FadeIn(2.f, 1.f);
			}
		}
	}
	// rain is heard outdoors only: silent in the school and in the menus' backdrop
	const bool bIndoors = IsRunFlow() && ScytheStages::Get(StageIndex).Layout == 1;
	if (RainComp) RainComp->SetVolumeMultiplier((bIndoors ? 0.f : 0.22f) * Vol);
}

// ---------------------------------------------------------------- Auto test
// `UnrealEditor MyProject3.uproject <map> -game -ScytheAutoTest` drives menu -> difficulty -> wave -> boss ->
// results without any input, logging "[ScytheTest]" lines and taking a HighResShot at each milestone, then quits.
// The step counter is static so it survives the level reload that starting a run performs.
namespace ScytheAutoTest
{
	static bool bChecked = false;
	static bool bOn = false;
	static int32 Step = 0;
	static int32 Shots = 0;
	static double StepStart = 0.0;
	static TArray<float> FrameMs; // frame times since the last shot, for the budget log

	static void LogFrameStats(const TCHAR* Name)
	{
		if (FrameMs.Num() == 0) return;
		FrameMs.Sort();
		double Sum = 0.0;
		for (float F : FrameMs) Sum += F;
		const float Avg = static_cast<float>(Sum / FrameMs.Num());
		const float P99 = FrameMs[FMath::Min(FrameMs.Num() - 1, FMath::FloorToInt(FrameMs.Num() * 0.99f))];
		UE_LOG(LogTemp, Display, TEXT("[ScytheTest] perf '%s': %d frames, avg %.1f ms (%.0f fps), p99 %.1f ms, worst %.1f ms %s"),
			Name, FrameMs.Num(), Avg, Avg > 0.f ? 1000.f / Avg : 0.f, P99, FrameMs.Last(), Avg <= 16.7f ? TEXT("OK") : TEXT("OVER 16.6ms BUDGET"));
		FrameMs.Reset();
	}

	static bool Enabled()
	{
		if (!bChecked)
		{
			bChecked = true;
			bOn = FParse::Param(FCommandLine::Get(), TEXT("ScytheAutoTest"));
		}
		return bOn;
	}
	static double Elapsed() { return FPlatformTime::Seconds() - StepStart; }
	static void Next() { ++Step; StepStart = FPlatformTime::Seconds(); }
}

void UScytheDirector::RunAutoTest()
{
	using namespace ScytheAutoTest;
	if (!Enabled() || Step >= 99) return;
	if (StepStart == 0.0) StepStart = FPlatformTime::Seconds();

	APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
	AScythePlayer* P = Player.Get();
	if (P && IsRunFlow()) P->Health = P->MaxHealth; // the test is about flow, not survival

	FrameMs.Add(FApp::GetDeltaTime() * 1000.f);

	auto Shot = [&](const TCHAR* Name)
	{
		LogFrameStats(Name);
		const float CamDist = (PC && PC->PlayerCameraManager && P) ? FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), P->GetActorLocation()) : -1.f;
		FString Blocker = TEXT("-");
		if (PC && P && CamDist >= 0.f && CamDist < 380.f)
		{
			// what is the spring arm bumping into? (camera pushed in = hero fills the screen)
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ScytheCamProbe), false, P);
			const FVector From = P->GetActorLocation() + FVector(0.f, 0.f, 85.f);
			const FVector To = From - PC->GetControlRotation().Vector() * 430.f;
			if (GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Camera, Q) && Hit.GetActor())
			{
				FVector BO, BE;
				Hit.GetActor()->GetActorBounds(false, BO, BE);
				const UPrimitiveComponent* HC = Hit.GetComponent();
				Blocker = FString::Printf(TEXT("%s/%s extent=%s profile=%s camResp=%d hit=%s hero=%s"), *Hit.GetActor()->GetName(),
					HC ? *HC->GetName() : TEXT("?"), *BE.ToCompactString(), HC ? *HC->GetCollisionProfileName().ToString() : TEXT("?"),
					HC ? static_cast<int32>(HC->GetCollisionResponseToChannel(ECC_Camera)) : -1,
					*Hit.ImpactPoint.ToCompactString(), *P->GetActorLocation().ToCompactString());
			}
		}
		UE_LOG(LogTemp, Display, TEXT("[ScytheTest] shot #%d '%s': flow=%d stage=%d wave=%d foes=%d hp=%.0f menu=%d camdist=%.0f blocker=%s"),
			Shots++, Name, static_cast<int32>(Flow), StageIndex, Wave, EnemiesAlive, P ? P->Health : -1.f, IsMenuVisible() ? 1 : 0, CamDist, *Blocker);
		if (PC) PC->ConsoleCommand(TEXT("HighResShot 1280x720"));
	};

	const double T = Elapsed();
	if (T > 150.0)
	{
		UE_LOG(LogTemp, Error, TEXT("[ScytheTest] TIMEOUT at step %d (flow=%d)"), Step, static_cast<int32>(Flow));
		Step = 98;
	}

	switch (Step)
	{
	case 0: if (Flow == EScytheFlow::MainMenu && FlowTime > 5.f) { Shot(TEXT("main_menu")); Next(); } break;
	case 1: if (T > 1.5) { MenuActivate(0); Next(); } break;
	case 2: if (T > 2.0) { Shot(TEXT("difficulty")); Next(); } break;
	case 3: if (T > 1.0) { MenuActivate(1); Next(); } break; // starts a run: the level reloads
	case 4: if (Flow == EScytheFlow::Active && FlowTime > 12.f) { Shot(TEXT("wave")); Next(); } break;
	case 5:
	{
		// gore check: heavy slash through everything alive, then look at the flying parts half a second later
		static bool bCut = false, bGoreShot = false;
		if (!bCut)
		{
			bCut = true;
			const FVector Fwd = P ? P->GetActorForwardVector() : FVector::ForwardVector;
			for (TActorIterator<AScytheEnemy> It(GetWorld()); It; ++It)
			{
				if (*It && !It->IsDead()) It->ReceiveHit(1.e9f, Fwd * 900.f, true, P);
			}
		}
		else if (!bGoreShot && T > 0.22) { bGoreShot = true; Shot(TEXT("gore")); }
		else if (bGoreShot && T > 1.6) { BeginBossIntro(); Next(); }
		break;
	}
	case 6:
		if ((Flow == EScytheFlow::BossIntro && FlowTime > 1.2f) || Flow == EScytheFlow::BossFight) { Shot(TEXT("boss_intro")); Next(); }
		break;
	case 7: if (Flow == EScytheFlow::BossFight && FlowTime > 8.f) { Shot(TEXT("boss_fight")); Next(); } break;
	case 8: if (T > 1.0) { OnBossKilled(Boss.Get()); Next(); } break;
	case 9: if (Flow == EScytheFlow::StageClear && T > 1.5) { Shot(TEXT("stage_clear")); Next(); } break;
	case 10: if (T > 1.0) { ShowResults(true); Next(); } break;
	case 11: if (T > 2.0) { Shot(TEXT("results")); Next(); } break;
	case 12:
		if (T > 3.0)
		{
			UE_LOG(LogTemp, Display, TEXT("[ScytheTest] DONE: all steps reached"));
			Step = 99;
			if (PC) PC->ConsoleCommand(TEXT("quit"));
		}
		break;
	case 98:
		Step = 99;
		if (PC) PC->ConsoleCommand(TEXT("quit"));
		break;
	default: break;
	}
}

// `-ScytheAutoPlay`: a bot plays stage 1 on Normal for real (waves -> blessings -> fog gate -> boss) with no
// health cheat, logging "[ScytheAutoPlay]" progress, screenshots, and a verdict. Quits when stage 1 is cleared,
// the hero dies, or the time budget runs out.
namespace ScytheAutoPlay
{
	static int32 Phase = 0;
	static double Start = 0.0, LastLog = 0.0, LastShot = 0.0, BossStart = 0.0, EndAt = 0.0;
	static float LastHp = -1.f, HpLost = 0.f;
	static int32 Shots = 0;
	static bool bBossShot = false;
	static bool bOn() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("ScytheAutoPlay")); return b; }
}

void UScytheDirector::RunAutoPlay()
{
	using namespace ScytheAutoPlay;
	if (!bOn() || Phase >= 9) return;
	const double Now = FPlatformTime::Seconds();
	if (Start == 0.0) { Start = Now; LastLog = Now; LastShot = Now; }

	APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
	AScythePlayer* P = Player.Get();
	ScytheAutoTest::FrameMs.Add(FApp::GetDeltaTime() * 1000.f);

	auto Shot = [&](const TCHAR* Name)
	{
		if (PC && Shots < 14) { PC->ConsoleCommand(TEXT("HighResShot 1280x720")); ++Shots; }
		UE_LOG(LogTemp, Display, TEXT("[ScytheAutoPlay] shot '%s'"), Name);
		LastShot = Now;
	};
	auto Verdict = [&](const TCHAR* Why)
	{
		ScytheAutoTest::LogFrameStats(TEXT("autoplay"));
		UE_LOG(LogTemp, Display, TEXT("[ScytheAutoPlay] VERDICT: %s | time %.0fs | stage=%d wave=%d | kills=%d score=%lld rank=%d | hp=%.0f/%.0f (lost %.0f) | swings=%d dodges=%d parries=%d"),
			Why, Now - Start, StageIndex, Wave, P ? P->Kills : -1, P ? P->Score : 0LL, BestRank, P ? P->Health : -1.f, P ? P->MaxHealth : -1.f, HpLost,
			P ? P->BotSwings : 0, P ? P->BotDodges : 0, P ? P->BotParries : 0);
		Phase = 9;
		if (PC) PC->ConsoleCommand(TEXT("quit"));
	};

	if (Phase == 0)
	{
		if (Flow == EScytheFlow::MainMenu && FlowTime > 3.f) { MenuActivate(0); Phase = 1; EndAt = Now; }
		return;
	}
	if (Phase == 1)
	{
		if (Flow == EScytheFlow::DifficultyPick && Now - EndAt > 1.f) { MenuActivate(1); Phase = 2; } // Normal; reloads the level
		return;
	}
	static double Limit = -1.0; // -ScytheAutoPlaySeconds=N ends the bot run early so the perf line can be read
	if (Limit < 0.0) { float L = 600.f; FParse::Value(FCommandLine::Get(), TEXT("ScytheAutoPlaySeconds="), L); Limit = L; }
	if (Now - Start > Limit) { Verdict(Limit < 600.0 ? TEXT("TIME LIMIT (perf run)") : TEXT("TIMEOUT (bot still alive after 10 min)")); return; }

	if (P && IsRunFlow())
	{
		P->SetBot(true);
		if (LastHp < 0.f) LastHp = P->Health;
		if (P->Health < LastHp) HpLost += LastHp - P->Health;
		LastHp = P->Health;
		const FVector Gate = GetGateLocation();
		P->bBotHasGoal = Flow == EScytheFlow::GateOpen;
		if (P->bBotHasGoal) P->BotGoal = Gate;
	}

	if (Flow == EScytheFlow::Intermission && bUpgradePending && FlowTime > 1.5f) PickUpgrade(FMath::RandRange(0, 2));

	if (Flow == EScytheFlow::BossFight)
	{
		if (BossStart == 0.0) { BossStart = Now; UE_LOG(LogTemp, Display, TEXT("[ScytheAutoPlay] boss fight begins at t=%.0fs, hp=%.0f"), Now - Start, P ? P->Health : 0.f); }
		if (!bBossShot && Now - BossStart > 6.0) { bBossShot = true; Shot(TEXT("boss")); }
	}

	if (Now - LastLog > 5.0)
	{
		LastLog = Now;
		const AScytheBoss* B = Boss.Get();
		UE_LOG(LogTemp, Display, TEXT("[ScytheAutoPlay] t=%.0f flow=%d stage=%d wave=%d foes=%d hp=%.0f boss=%.0f%% kills=%d combo=%d"),
			Now - Start, static_cast<int32>(Flow), StageIndex, Wave, EnemiesAlive, P ? P->Health : -1.f, B ? B->GetHealthRatio() * 100.f : -1.f,
			P ? P->Kills : 0, P ? P->Combo : 0);
	}
	if (Flow == EScytheFlow::Active && Now - LastShot > 20.0) Shot(TEXT("combat"));

	if (Flow == EScytheFlow::StageClear)
	{
		if (EndAt < 1.0 || Phase != 3) { Phase = 3; EndAt = Now; Shot(TEXT("stage_clear")); }
		if (Now - EndAt > 2.0) Verdict(TEXT("STAGE 1 CLEARED"));
	}
	else if (Flow == EScytheFlow::Dying || Flow == EScytheFlow::Results)
	{
		if (Phase != 4) { Phase = 4; EndAt = Now; Shot(TEXT("death")); }
		if (Now - EndAt > 2.5) Verdict(TEXT("HERO DIED"));
	}
}


// ---------------------------------------------------------------- Capture
// `-ScytheCapture=<scenario> -benchmark -fps=30`: after the menu it films one mechanic frame by frame into
// Saved/Capture/<scenario>/fNNNNN.png (ffmpeg turns that into a GIF). Scenarios: combo, charge, dodge, parry,
// block, fight, boss, menu. The hero is a bot with a policy that isolates the mechanic being filmed.
namespace ScytheCapture
{
	static bool bChecked = false;
	static FString Name;
	static int32 Phase = 0;
	static int32 NextFrame = 0;
	static double MarkT = 0.0;
	static float RecT = 0.f;
	static bool bMenuStep = false;
	static int32 ActFirst = -1;
	static int32 ActLast = -1;
}

void UScytheDirector::RunCapture()
{
	using namespace ScytheCapture;
	if (!bChecked) { bChecked = true; FParse::Value(FCommandLine::Get(), TEXT("ScytheCapture="), Name); }
	if (Name.IsEmpty() || Phase >= 9) return;

	APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
	AScythePlayer* P = Player.Get();
	const double Now = FPlatformTime::Seconds();
	const bool bMenuShot = Name == TEXT("menu") || Name == TEXT("hub");

	auto Rec = [&]()
	{
		const FString Path = FString::Printf(TEXT("%sCapture/%s/f%05d.png"), *FPaths::ProjectSavedDir(), *Name, NextFrame++);
		FScreenshotRequest::RequestScreenshot(Path, false, false);
		RecT += FApp::GetDeltaTime();
	};
	auto Finish = [&]()
	{
		UE_LOG(LogTemp, Display, TEXT("[ScytheCapture] ACT first=%d last=%d"), ActFirst, ActLast);
		UE_LOG(LogTemp, Display, TEXT("[ScytheCapture] '%s' done: %d frames"), *Name, NextFrame);
		Phase = 9;
		if (PC) PC->ConsoleCommand(TEXT("quit"));
	};

	if (Phase == 0)
	{
		if (Flow == EScytheFlow::MainMenu && FlowTime > 3.f)
		{
			if (bMenuShot) { Phase = 5; return; }
			MenuActivate(0); Phase = 1; MarkT = Now;
		}
		return;
	}
	if (Phase == 1)
	{
		if (Flow == EScytheFlow::DifficultyPick && Now - MarkT > 1.f) { MenuActivate(1); Phase = 2; }
		return;
	}
	if (Phase == 2)
	{
		if (Flow == EScytheFlow::Active && FlowTime > 4.f && P)
		{
			P->SetBot(true);
			if (Name == TEXT("charge")) { P->bBotCanAttack = false; P->bBotCanDodge = false; P->bBotCanParry = false; }
			if (Name == TEXT("dodge")) { P->bBotCanAttack = false; P->bBotCanParry = false; }
			if (Name == TEXT("parry")) { P->bBotCanAttack = false; P->bBotCanDodge = false; P->BotParryChance = 1.f; }
			if (Name == TEXT("block")) { P->bBotCanAttack = false; P->bBotCanDodge = false; P->bBotCanParry = false; P->bBotBlock = true; }
			if (Name == TEXT("boss") || Name == TEXT("phase2")) BeginBossIntro();
			else
			{
				// close, slightly orbited camera so the hero's body reads; lone enemy for the defensive moves
				P->CaptureArm = (Name == TEXT("gore")) ? 205.f : 285.f;
				P->CaptureYaw = (Name == TEXT("combo") || Name == TEXT("fight")) ? 25.f : (Name == TEXT("gore") ? 38.f : 62.f);
				P->CapturePitch = -10.f;
			}
			RecT = 0.f;
			Phase = 3;
		}
		return;
	}
	if (Phase == 3)
	{
		if (P)
		{
			P->Health = P->MaxHealth;
			if (IsRunFlow()) P->SetBot(true);
			if (Name == TEXT("charge") && RecT > 0.8f && RecT < 0.9f && !P->IsCharging()) P->BotChargeHold = 2.4f;
			if (Name.StartsWith(TEXT("move_")))
			{
				// clean studio shot of one move: hero alone, camera orbiting in front of him, a normal-speed take then a slow-motion one
				for (TActorIterator<AScytheFoe> It(GetWorld()); It; ++It)
				{
					if (!*It) continue; // parked, not killed: a cleared wave would raise the card screen over the shot
					It->SetActorTickEnabled(false); It->SetActorHiddenInGame(true); It->SetActorEnableCollision(false); It->SetActorLocation(FVector(0.f, 0.f, -9000.f));
				}
				P->bBotCanAttack = P->bBotCanDodge = P->bBotCanParry = false;
				P->CaptureArm = 250.f;
				if (PC) PC->SetControlRotation(FRotator(-9.f, P->GetActorRotation().Yaw + 180.f - 38.f, 0.f));
				const bool bSlow = RecT > 5.f;
				UGameplayStatics::SetGlobalTimeDilation(this, bSlow ? 0.4f : 1.f);
				const float Local = bSlow ? (RecT - 5.f) * 0.4f : RecT; // time on the hero's own clock
				static int32 LastStep = -1;
				const int32 Step = FMath::FloorToInt(Local * 10.f);
				if (Step != LastStep)
				{
					LastStep = Step;
					const float TT = Local;
					if (Name == TEXT("move_parry") && FMath::Abs(TT - 0.6f) < 0.05f) P->ScriptParry = true;
					if (Name == TEXT("move_parry") && (FMath::Abs(TT - 0.7f) < 0.05f || FMath::Abs(TT - 2.1f) < 0.05f)) { if (FMath::Abs(TT - 2.1f) < 0.05f) P->ScriptParry = true; else P->TakeDamage(500.f, FDamageEvent(), nullptr, nullptr); }
					if (Name == TEXT("move_parry") && FMath::Abs(TT - 2.2f) < 0.05f) P->TakeDamage(500.f, FDamageEvent(), nullptr, nullptr);
					if (Name == TEXT("move_cancels"))
					{
						// swing -> dodge, dodge -> attack, charge wind-up -> dodge (the bot presses the keys; the log lists each cancel)
						if (FMath::Abs(TT - 0.5f) < 0.05f || FMath::Abs(TT - 1.0f) < 0.05f || FMath::Abs(TT - 3.6f) < 0.05f) P->ScriptAttack = true;
						if (FMath::Abs(TT - 0.7f) < 0.05f || FMath::Abs(TT - 2.8f) < 0.05f) P->ScriptDodge = true;
						if (FMath::Abs(TT - 1.9f) < 0.05f) { P->Blood = P->MaxBlood; P->BotChargeHold = 1.4f; }
					}
					if (Name == TEXT("move_blood"))
					{
						// blood studio: a spray off a fresh cut, a pool under it, then the charge shockwave
						const FVector Fwd = P->GetActorForwardVector();
						const FVector Side = P->GetActorRightVector();
						const FVector Cut = P->GetActorLocation() + Fwd * 40.f + FVector(0.f, 0.f, 120.f);
						if (FMath::Abs(TT - 0.5f) < 0.05f) AScytheBloodDrop::Burst(GetWorld(), Cut, Side * 1.2f + Fwd * 0.1f, 40, 0.8f, 1.3f);
						if (FMath::Abs(TT - 1.3f) < 0.05f) AScytheBloodDrop::Burst(GetWorld(), Cut, -Side * 1.2f + Fwd * 0.1f, 40, 0.9f, 1.3f);
						if (FMath::Abs(TT - 0.8f) < 0.05f) AScytheBloodDrop::Pool(GetWorld(), P->GetActorLocation() + Side * 190.f + Fwd * 60.f, 120.f);
						if (FMath::Abs(TT - 2.2f) < 0.05f) ScytheGore::Shockwave(GetWorld(), P->GetActorLocation() + Fwd * 220.f - FVector(0.f, 0.f, 88.f), 640.f);
						if (FMath::Abs(TT - 2.2f) < 0.05f) { ScytheGore::SlashFlash(GetWorld(), Cut, FVector(0.6f, 0.2f, 0.7f), 520.f); ScytheGore::SlashFlash(GetWorld(), Cut, FVector(-0.6f, 0.2f, 0.6f), 420.f); }
					}
					if (Name == TEXT("move_hurt") && (FMath::Abs(TT - 0.6f) < 0.05f || FMath::Abs(TT - 1.9f) < 0.05f)) P->TakeDamage(500.f, FDamageEvent(), nullptr, nullptr);
					if (Name == TEXT("move_dodge") && (FMath::Abs(TT - 0.6f) < 0.05f || FMath::Abs(TT - 1.8f) < 0.05f)) P->ScriptDodge = true;
					if (Name == TEXT("move_block"))
					{
						if (FMath::Abs(TT - 0.6f) < 0.05f) { P->ScriptParry = true; P->BotBlockHold = 2.4f; }
						if (FMath::Abs(TT - 1.8f) < 0.05f || FMath::Abs(TT - 2.5f) < 0.05f) P->TakeDamage(400.f, FDamageEvent(), nullptr, nullptr);
					}
				}
			}
				else if (Name == TEXT("school") || Name == TEXT("roof"))
				{
					static bool bGone = false;
					if (!bGone && RecT > 0.3f) { bGone = true; EnterStage(Name == TEXT("school") ? 1 : 2); }
				}
				else if (Name == TEXT("doors"))
				{
					// run-loop shot: wave clears -> blessing cards -> door choice
					static int32 Step = 0;
					if (Step == 0 && RecT > 1.0f) { Step = 1; ClearFoes(true); WaveCleared(); }
					if (Step == 1 && RecT > 3.6f) { Step = 2; PickUpgrade(1); }
					if (Step == 2 && RecT > 7.0f) { Step = 3; PickUpgrade(0); }
					P->bBotCanAttack = P->bBotCanDodge = P->bBotCanParry = false;
				}
				else if (Name == TEXT("devils"))
				{
					// roster shot: one of each devil frozen in an idle row at the arena centre, camera swaying in front, hero hidden behind it
					static bool bPlaced = false;
					static bool bKeyLit = false;
					static TArray<TWeakObjectPtr<AScytheEnemy>> RosterDevils;
					AScytheArena* A = Arena.Get();
					const FVector O = A ? A->GetOrigin() : FVector::ZeroVector;
					P->SetActorHiddenInGame(true);
					P->bFrozen = true; // the bot must not steer the camera: the roster stands in a fixed view
					P->bBotCanAttack = P->bBotCanDodge = P->bBotCanParry = false;
					if (!bPlaced)
					{
						bPlaced = true;
						for (TActorIterator<AScytheFoe> It(GetWorld()); It; ++It) { It->SetActorTickEnabled(false); It->SetActorHiddenInGame(true); It->SetActorEnableCollision(false); It->SetActorLocation(FVector(0.f, 0.f, -9000.f)); }
						const uint8 Types[4] = { ScytheEnemyType::Grunt, ScytheEnemyType::Lunger, ScytheEnemyType::Brute, ScytheEnemyType::Devil };
						for (int32 k = 0; k < 4; ++k)
						{
							TSet<AScytheEnemy*> Before;
							for (TActorIterator<AScytheEnemy> It(GetWorld()); It; ++It) Before.Add(*It);
							SpawnEnemyAt(Types[k], O + FVector(120.f, (k - 1.5f) * 250.f, 0.f));
							for (TActorIterator<AScytheEnemy> It(GetWorld()); It; ++It) if (!Before.Contains(*It)) RosterDevils.Add(*It);
						}
					}
					// the wave director keeps spawning stitch-mouths: only the three roster devils may live
					for (TActorIterator<AScytheEnemy> It(GetWorld()); It; ++It) if (!RosterDevils.Contains(*It) && !It->IsDead()) It->Destroy();
					P->SetActorLocation(FVector(O.X - 430.f, O.Y, P->GetActorLocation().Z));
					// devils stand in a row on the floor at fixed screen positions (deprojected through the live camera)
					static float GroundZ[4] = { 0.f, 0.f, 0.f, 0.f };
					int32 VX = 0, VY = 0;
					if (PC) PC->GetViewportSize(VX, VY);
					const float ScreenX[4] = { 0.14f, 0.38f, 0.62f, 0.86f };
					const float CamYaw = (PC && PC->PlayerCameraManager) ? PC->PlayerCameraManager->GetCameraRotation().Yaw : 0.f;
					int32 Slot = 0;
					for (const TWeakObjectPtr<AScytheEnemy>& RW : RosterDevils)
					{
						AScytheEnemy* It = RW.Get();
						if (!It || Slot > 3) continue;
						if (GroundZ[Slot] == 0.f) GroundZ[Slot] = It->GetActorLocation().Z;
						FVector Loc = It->GetActorLocation();
						if (PC && PC->PlayerCameraManager)
						{
							// a straight row in front of the camera, spaced evenly, on the floor
							const FVector CamLoc = PC->PlayerCameraManager->GetCameraLocation();
							const FRotator Yaw(0.f, CamYaw, 0.f);
							Loc = CamLoc + Yaw.Vector() * 640.f + FRotationMatrix(Yaw).GetScaledAxis(EAxis::Y) * ((Slot - 1.5f) * 285.f);
						}
						Loc.Z = GroundZ[Slot];
						It->SetActorTickEnabled(false);
						{
							static int32 LastDemo[4] = { -1, -1, -1, -1 };
							const int32 Which = (static_cast<int32>(RecT / 1.4f) + Slot) % 4;
							if (Which != LastDemo[Slot]) { LastDemo[Slot] = Which; It->DemoAnim(Which); }
						}
						if (true)
						{
							It->SetActorLocation(Loc);
							It->SetActorRotation(FRotator(0.f, CamYaw + 180.f, 0.f));
						}
						if (Slot == 1 && !bKeyLit && RecT > 1.0f)
						{
							bKeyLit = true;
							FActorSpawnParameters KS; KS.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
							if (APointLight* KL = GetWorld()->SpawnActor<APointLight>(APointLight::StaticClass(), Loc + FVector(-380.f, 140.f, 300.f), FRotator::ZeroRotator, KS))
							{
								if (UPointLightComponent* KC = Cast<UPointLightComponent>(KL->GetLightComponent())) { KC->SetIntensity(70000.f); KC->SetLightColor(FLinearColor(1.f, 0.78f, 0.58f)); KC->SetAttenuationRadius(1500.f); KC->SetCastShadows(false); }
							}
						}
						++Slot;
					}
					P->CaptureArm = 330.f;
					if (PC) PC->SetControlRotation(FRotator(-9.f, 0.f, 0.f));
				}
				else if (Name == TEXT("parry") || Name == TEXT("block") || Name == TEXT("dodge"))
			{
				// one devil at a time, so each answer to a wind-up is easy to see
				AScytheEnemy* Keep = nullptr;
				float Best = 1e9f;
				for (TActorIterator<AScytheEnemy> It(GetWorld()); It; ++It)
				{
					const float D = FVector::Dist2D(It->GetActorLocation(), P->GetActorLocation());
					if (!It->IsDead() && D < Best) { Best = D; Keep = *It; }
				}
				for (TActorIterator<AScytheEnemy> It(GetWorld()); It; ++It)
				{
					if (*It != Keep && !It->IsDead()) It->Destroy();
				}
			}
		}
		if (P && P->IsInAction() && P->GetLockTarget() == nullptr)
		{
			if (ActFirst < 0) ActFirst = NextFrame;
			if (ActLast < 0 || NextFrame - ActLast < 25) ActLast = NextFrame; // first burst of action only
		}
		if ((Name == TEXT("phase2") || Name == TEXT("boss")) && Flow == EScytheFlow::BossFight && Boss.IsValid() && P && RecT > 1.0f)
		{
			// bring the fight close so the boss fills the frame
			static bool bClose = false;
			if (!bClose)
			{
				bClose = true;
				const FVector BL = Boss->GetActorLocation();
				FVector Dir = P->GetActorLocation() - BL; Dir.Z = 0.f;
				Dir = Dir.GetSafeNormal();
				const FVector NL = BL + Dir * 780.f;
				PlacePlayer(FVector(NL.X, NL.Y, P->GetActorLocation().Z), (-Dir).Rotation().Yaw);
				P->CaptureArm = 1500.f;
				P->CapturePitch = -24.f;
			}
		}
		if (Name == TEXT("phase2"))
		{
			// skip to the transformation: drop the queen just above her phase line, then land one blow
			static bool bDone = false;
			if (!bDone && RecT > 3.5f && Boss.IsValid() && P)
			{
				bDone = true;
				const float ToLine = Boss->GetMaxHealth() * (Boss->GetHealthRatio() - 0.49f);
				Boss->ReceiveHit(FMath::Max(ToLine, 1.f), FVector::ZeroVector, true, P);
			}
		}
		Rec();
		const float Dur = (Name == TEXT("school") || Name == TEXT("roof")) ? 11.f : Name == TEXT("phase2") ? 14.f : Name == TEXT("boss") ? 16.f : Name == TEXT("move_parry") ? 9.f : Name == TEXT("move_block") ? 13.f : Name == TEXT("move_cancels") ? 4.6f : Name == TEXT("move_blood") ? 5.5f : Name == TEXT("move_hurt") ? 9.f : Name == TEXT("move_dodge") ? 9.f : (Name == TEXT("charge") || Name == TEXT("devils") ? 7.f : 12.f);
		if (RecT > Dur) Finish();
		return;
	}
	if (Phase == 5) // menu: main menu, then the difficulty screen, then settings
	{
		Rec();
		if (Name == TEXT("hub"))
		{
			// cellar screen: open it, then walk the cursor down the upgrades and forms
			if (!bMenuStep && RecT > 1.f) { bMenuStep = true; MenuActivate(1); }
			if (bMenuStep && Flow == EScytheFlow::Hub) MenuIndex = FMath::Clamp(static_cast<int32>((RecT - 2.f) / 0.6f), 0, 7);
			if (RecT > 7.5f) Finish();
			return;
		}
		if (!bMenuStep && RecT > 3.f) { bMenuStep = true; MenuActivate(0); }
		if (RecT > 6.f) Finish();
	}
}

void UScytheDirector::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Flow == EScytheFlow::Setup) return;
	RunAutoTest();
	RunAutoPlay();
	RunCapture();

	const float RealDt = FApp::GetDeltaTime();
	UpdateAudio(RealDt);
	MarkOutlined(RealDt);
	const bool bEsc = EdgePressed(EKeys::Escape) || EdgePressed(EKeys::Gamepad_Special_Right);

	// ---- pause ----
	if (bPaused)
	{
		UpdateMenuInput();
		if (bEsc) SetPaused(false);
		return;
	}
	if (bEsc && CanPause())
	{
		SetPaused(true);
		return;
	}

	const float Dt = DeltaTime;
	FlowTime += Dt;
	BannerAge += Dt;
	UpdateMood(Dt);

	AScythePlayer* P = Player.Get();
	APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);

	if (SlowmoRemain > 0.f)
	{
		SlowmoRemain -= RealDt;
		if (SlowmoRemain <= 0.f) UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.f);
	}

	// ---- menus: slow camera orbit around the frozen hero ----
	if (IsMenuVisible())
	{
		if (PC && Flow != EScytheFlow::Results)
		{
			FRotator R = PC->GetControlRotation();
			R.Yaw += 9.f * RealDt;
			R.Pitch = -12.f;
			PC->SetControlRotation(R);
		}
		UpdateMenuInput();
		return;
	}

	// ---- in-run bookkeeping ----
	if (IsRunFlow())
	{
		RunTime += Dt;
		if (P) BestRank = FMath::Max(BestRank, P->GetRankIndex());
	}

	EnemiesAlive = 0;
	for (TActorIterator<AScytheFoe> It(GetWorld()); It; ++It)
	{
		if (*It && !(*It)->IsDead() && !(*It)->IsBoss()) ++EnemiesAlive;
	}
	EnemiesQueued = Queue.Num();

	// the hero fell
	if (Flow != EScytheFlow::Dying && Flow != EScytheFlow::Results && IsRunFlow() && P && P->IsDead())
	{
		Flow = EScytheFlow::Dying;
		FlowTime = 0.f;
		SetBanner(TEXT("YOU DIED"), TEXT(""));
		SlowmoRemain = 0.f;
		UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.f);
	}

	const bool b1 = EdgePressed(EKeys::One) || EdgePressed(EKeys::Gamepad_DPad_Left);
	const bool b2 = EdgePressed(EKeys::Two) || EdgePressed(EKeys::Gamepad_DPad_Up);
	const bool b3 = EdgePressed(EKeys::Three) || EdgePressed(EKeys::Gamepad_DPad_Right);

	switch (Flow)
	{
	case EScytheFlow::Intermission:
	{
		if (bUpgradePending)
		{
			if (b1) PickUpgrade(0);
			else if (b2) PickUpgrade(1);
			else if (b3) PickUpgrade(2);
			else if (FlowTime > 40.f) PickUpgrade(0);
		}
		else if (FlowTime >= ((Wave == 0) ? 4.5f : 3.f))
		{
			StartWave();
		}
		break;
	}

	case EScytheFlow::Active:
	{
		SpawnTimer -= Dt;
		const int32 MaxAlive = FMath::Min(5 + Wave, 14);
		if (SpawnTimer <= 0.f && Queue.Num() > 0 && EnemiesAlive < MaxAlive)
		{
			SpawnEnemy(Queue.Pop());
			SpawnTimer = FMath::Max(0.45f, 1.2f - Wave * 0.04f);
		}
		if (Queue.Num() == 0 && EnemiesAlive == 0 && FlowTime > 1.5f)
		{
			WaveCleared();
		}
		break;
	}

	case EScytheFlow::GateOpen:
	{
		if (P && Arena.IsValid())
		{
			const FVector Gate = Arena->GetGatePos();
			if (FVector::Dist2D(P->GetActorLocation(), Gate) < 300.f)
			{
				BeginBossIntro();
			}
		}
		break;
	}

	case EScytheFlow::BossIntro:
	{
		AScytheBoss* B = Boss.Get();
		if (!B || (FlowTime > 0.6f && !B->IsInIntro()))
		{
			if (P) P->bFrozen = false;
			Flow = EScytheFlow::BossFight;
			FlowTime = 0.f;
			BannerTitle.Reset();
		}
		break;
	}

	case EScytheFlow::BossFight:
	{
		// safety: if the boss vanished without dying (killed by the engine), count it as a win
		if (bBossSpawned && !Boss.IsValid()) OnBossKilled(nullptr);
		break;
	}

	case EScytheFlow::StageClear:
	{
		if (FlowTime >= 4.5f)
		{
			if (StageIndex >= ScytheStages::Count - 1)
			{
				ShowResults(true);
			}
			else
			{
				Flow = EScytheFlow::Intermission;
				FlowTime = 0.f;
				bUpgradePending = true;
				bAdvanceAfterBlessing = true;
				SetBanner(FString::Printf(TEXT("STAGE %d COMPLETE"), StageIndex + 1), TEXT("Choose a blessing  -  1 / 2 / 3, click, or D-pad left / up / right"));
				if (P) P->bFrozen = true;
				ShowCursor(true);
				TArray<int32> Pool = { 0, 1, 2, 3, 4 };
				for (int32 i = 0; i < 3; ++i)
				{
					const int32 Pick = FMath::RandRange(0, Pool.Num() - 1);
					UpgradeChoices[i] = Pool[Pick];
					Pool.RemoveAt(Pick);
				}
			}
		}
		break;
	}

	case EScytheFlow::Dying:
	{
		if (FlowTime >= 2.2f) ShowResults(false);
		break;
	}

	default:
		break;
	}
}

bool UScytheDirector::GetArenaBounds(FVector& OutCentre, float& OutHalf) const
{
	const AScytheArena* A = Arena.Get();
	if (!A) return false;
	OutCentre = A->GetOrigin();
	OutHalf = A->GetHalfSize();
	return true;
}
