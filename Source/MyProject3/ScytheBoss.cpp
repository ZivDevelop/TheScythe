#include "ScytheBoss.h"
#include "ScythePlayer.h"
#include "ScytheDirector.h"
#include "ScytheArena.h"
#include "ScytheBlood.h"
#include "ScytheGore.h"
#include "ScytheProjectile.h"
#include "ScytheSession.h"
#include "ScytheStages.h"
#include "ScytheAudio.h"
#include "ScytheEnemy.h"
#include "EngineUtils.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	constexpr float RiposteMultiplier = 6.f;
	constexpr float PunishMultiplier = 1.25f;
	constexpr float PoiseRegenWait = 4.f;
	constexpr float PoiseRegenRate = 22.f;

	FVector Flat(const FVector& V) { return FVector(V.X, V.Y, 0.f); }
}

AScytheBoss::AScytheBoss()
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = false;
	Move->bRunPhysicsWithNoController = true;
	Move->MaxAcceleration = 2600.f;
	Move->BrakingDecelerationWalking = 3000.f;

	GetMesh()->SetVisibility(false);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	EyeLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("EyeLight"));
	EyeLight->SetupAttachment(RootComponent);
	EyeLight->SetIntensity(9000.f);
	EyeLight->SetAttenuationRadius(900.f);
	EyeLight->SetLightColor(FLinearColor(1.f, 0.04f, 0.03f));
	EyeLight->SetCastShadows(false);

	FillLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FillLight"));
	FillLight->SetupAttachment(RootComponent);
	FillLight->SetRelativeLocation(FVector(260.f, 0.f, 320.f));
	FillLight->SetIntensity(5000.f);
	FillLight->SetAttenuationRadius(1100.f);
	FillLight->SetLightColor(FLinearColor(0.75f, 0.82f, 1.f));
	FillLight->SetCastShadows(false);
}

// ------------------------------------------------------------------ setup

void AScytheBoss::Configure(int32 InBossId)
{
	BossId = FMath::Clamp(InBossId, 0, 4);

	static const float Hp[5]      = { 9000.f, 12000.f, 15000.f, 14000.f, 24000.f };
	static const float Dmg[5]     = { 900.f, 1100.f, 1200.f, 800.f, 1500.f };
	static const float Spd[5]     = { 420.f, 380.f, 340.f, 620.f, 450.f };
	static const float Sz[5]      = { 1.9f, 1.6f, 2.1f, 1.5f, 2.4f };
	// The Leech Queen is a giant: 650 uu in phase 1 (3.7x the hero) and about 900 uu once enraged (5x).
	ReachScale = (BossId == 1) ? 1.8f : 1.f;
	FitHeight = 360.f * ReachScale;
	LightGain = ReachScale * ReachScale;
	static const float PoiseMax[5] = { 100.f, 80.f, 140.f, 70.f, 120.f };

	MaxHealth = Hp[BossId] * ScytheSession::EnemyHp();
	Health = MaxHealth;
	BaseDamage = Dmg[BossId] * ScytheSession::EnemyDamage();
	MoveSpeed = Spd[BossId] * (ScytheSession::bFrenzy ? 1.25f : 1.f);
	Size = Sz[BossId] * ReachScale;
	if (ReachScale > 1.f) MoveSpeed *= 1.4f; // long legs, longer stride
	MaxPoise = PoiseMax[BossId];
	Poise = MaxPoise;
	PhaseCount = (BossId == 4) ? 3 : 2;

	GetCapsuleComponent()->SetCapsuleSize(58.f * Size, 90.f * Size);
	GetCharacterMovement()->MaxWalkSpeed = MoveSpeed;
	EyeLight->SetAttenuationRadius(900.f * (1.f + (ReachScale - 1.f) * 0.4f));
	FillLight->SetRelativeLocation(FVector(260.f, 0.f, 320.f) * ReachScale);
	FillLight->SetAttenuationRadius(1100.f * (1.f + (ReachScale - 1.f) * 0.5f));
	FillLight->SetIntensity(5000.f * LightGain);

	// ---- move tables ----
	// Name, Shape, Windup, Active, Recover, Range, DamageMul, MinDist, MaxDist, MinPhase, Weight, Tracks, Count, Spread
	using namespace BossShape;
	Moves.Reset();
	switch (BossId)
	{
	case 0: // Gorewarden - hulking butcher
		Moves.Add({ TEXT("Butcher's Cleave"), Cleave, 0.9f, 0.30f, 1.1f, 520.f, 1.0f,   0.f,  560.f, 0, 3.f, true,  0,   0.f });
		Moves.Add({ TEXT("Overhead Slam"),    Slam,   1.2f, 0.35f, 1.5f, 420.f, 1.3f,   0.f,  600.f, 0, 2.f, true,  0,   0.f });
		Moves.Add({ TEXT("Hook Lunge"),       Lunge,  1.0f, 0.40f, 1.3f, 900.f, 1.1f, 400.f, 1100.f, 0, 2.f, false, 0,   0.f });
		Moves.Add({ TEXT("Gore Fountain"),    Orbs,   1.1f, 0.50f, 1.4f, 0.f,   0.6f, 500.f, 2200.f, 1, 2.f, true,  5,  70.f });
		Moves.Add({ TEXT("Spin of Ruin"),     Sweep,  1.3f, 0.80f, 1.6f, 560.f, 1.2f,   0.f,  500.f, 1, 2.f, false, 0,   0.f });
		break;
	case 1: // Leech Queen
		Moves.Add({ TEXT("Talon Rake"),       Cleave, 0.7f, 0.30f, 0.9f, 460.f, 1.0f,   0.f,  500.f, 0, 3.f, true,  0,   0.f });
		Moves.Add({ TEXT("Blood Rain"),       Orbs,   1.0f, 0.60f, 1.3f, 0.f,   0.6f, 400.f, 2200.f, 0, 3.f, true,  7, 120.f });
		Moves.Add({ TEXT("Tendril Smash"),    Slam,   1.0f, 0.35f, 1.3f, 400.f, 1.2f,   0.f,  600.f, 0, 2.f, true,  0,   0.f });
		Moves.Add({ TEXT("Crimson Pounce"),   Leap,   1.2f, 0.60f, 1.5f, 380.f, 1.3f, 600.f, 1400.f, 0, 2.f, true,  0,   0.f });
		Moves.Add({ TEXT("Burrow Ambush"),    Burrow, 1.9f, 0.55f, 1.9f, 340.f, 1.4f, 350.f, 2400.f, 0, 3.f, false, 0,   0.f });
		Moves.Add({ TEXT("Brood Call"),       Call,   1.5f, 0.50f, 1.5f, 130.f, 0.f,    0.f, 2600.f, 0, 2.f, false, 3,   0.f });
		Moves.Add({ TEXT("Leech Whirl"),      Sweep,  1.2f, 0.90f, 1.4f, 520.f, 1.2f,   0.f,  450.f, 1, 2.f, false, 0,   0.f });
		Moves.Add({ TEXT("Blood Nova"),       Orbs,   1.4f, 0.50f, 1.8f, 0.f,   0.7f,   0.f, 2400.f, 1, 2.f, false, 14, 360.f });
		break;
	case 2: // Hollow Bellringer - slow, heavy
		Moves.Add({ TEXT("Bell Toll Smash"),  Slam,   1.3f, 0.40f, 1.8f, 480.f, 1.4f,   0.f,  700.f, 0, 3.f, true,  0,   0.f });
		Moves.Add({ TEXT("Mace Swing"),       Cleave, 1.0f, 0.35f, 1.3f, 540.f, 1.1f,   0.f,  600.f, 0, 3.f, true,  0,   0.f });
		Moves.Add({ TEXT("Death Knell"),      Sweep,  1.5f, 0.90f, 1.9f, 700.f, 1.3f,   0.f,  700.f, 0, 1.f, false, 0,   0.f });
		Moves.Add({ TEXT("Toll of Souls"),    Orbs,   1.2f, 0.50f, 1.6f, 0.f,   0.6f, 500.f, 2200.f, 1, 2.f, false, 9, 360.f });
		Moves.Add({ TEXT("Falling Bell"),     Leap,   1.4f, 0.70f, 1.9f, 500.f, 1.5f, 700.f, 1600.f, 1, 2.f, true,  0,   0.f });
		break;
	case 3: // Rain Stalker - fast, short telegraphs, short punish
		Moves.Add({ TEXT("Twin Claw"),        Cleave, 0.5f, 0.25f, 0.7f, 420.f, 0.8f,   0.f,  480.f, 0, 4.f, true,  0,   0.f });
		Moves.Add({ TEXT("Phantom Dash"),     Lunge,  0.6f, 0.45f, 0.9f, 1000.f, 0.9f, 300.f, 1300.f, 0, 3.f, false, 0,   0.f });
		Moves.Add({ TEXT("Rain Pounce"),      Leap,   0.8f, 0.55f, 1.0f, 360.f, 1.1f, 500.f, 1500.f, 0, 2.f, true,  0,   0.f });
		Moves.Add({ TEXT("Needle Rain"),      Orbs,   0.8f, 0.35f, 1.0f, 0.f,   0.5f, 600.f, 2200.f, 1, 2.f, true,  5,  50.f });
		Moves.Add({ TEXT("Razor Spin"),       Sweep,  0.8f, 0.60f, 1.1f, 430.f, 1.0f,   0.f,  400.f, 1, 2.f, false, 0,   0.f });
		break;
	default: // The Abyssal Scythe - final, three phases
		Moves.Add({ TEXT("Scythe Reap"),      Cleave, 0.9f, 0.40f, 1.1f, 700.f, 1.0f,   0.f,  720.f, 0, 3.f, true,  0,   0.f });
		Moves.Add({ TEXT("Soul Harvest"),     Sweep,  1.3f, 1.00f, 1.5f, 780.f, 1.2f,   0.f,  700.f, 0, 2.f, false, 0,   0.f });
		Moves.Add({ TEXT("Abyss Crush"),      Slam,   1.2f, 0.40f, 1.5f, 520.f, 1.4f,   0.f,  600.f, 0, 2.f, true,  0,   0.f });
		Moves.Add({ TEXT("Void Rush"),        Lunge,  0.9f, 0.50f, 1.1f, 1300.f, 1.1f, 500.f, 1500.f, 0, 2.f, false, 0,   0.f });
		Moves.Add({ TEXT("Dark Rain"),        Orbs,   1.2f, 0.60f, 1.5f, 0.f,   0.6f, 600.f, 2400.f, 1, 2.f, true,  9, 100.f });
		Moves.Add({ TEXT("Heaven's Fall"),    Leap,   1.5f, 0.70f, 1.8f, 600.f, 1.6f, 800.f, 1800.f, 1, 2.f, true,  0,   0.f });
		Moves.Add({ TEXT("Abyss Nova"),       Orbs,   1.6f, 0.50f, 2.0f, 0.f,   0.7f,   0.f, 2400.f, 2, 2.f, false, 18, 360.f });
		break;
	}

	const float Tele = ScytheSession::Telegraph();
	for (FBossMove& M : Moves)
	{
		M.Windup *= Tele;
		M.Recover *= FMath::Sqrt(Tele);
		// giants: reaches and distances grow with the body (but nothing is asked of an arena that is only 3600 uu wide)
		M.Range *= ReachScale;
		M.MinDist *= ReachScale;
		M.MaxDist = FMath::Min(M.MaxDist * ReachScale, 3300.f);
	}

	BuildVisuals();
	StartPos = GetActorLocation();
	State = EBossState::Intro;
	StateTime = 0.f;
}

// ------------------------------------------------------------------ helpers

FString AScytheBoss::GetFoeName() const
{
	return FString(ScytheStages::BossName(BossId));
}

AScythePlayer* AScytheBoss::GetTarget()
{
	AScythePlayer* P = Target.Get();
	if (!P)
	{
		P = Cast<AScythePlayer>(UGameplayStatics::GetPlayerPawn(this, 0));
		Target = P;
	}
	return (P && !P->IsDead()) ? P : nullptr;
}

float AScytheBoss::GetWindupProgress() const
{
	if (State != EBossState::Windup || !bHaveMove || Current.Windup <= 0.f) return 0.f;
	return FMath::Clamp(StateTime / Current.Windup, 0.f, 1.f);
}

float AScytheBoss::GetIncomingDamageMultiplier() const
{
	switch (State)
	{
	case EBossState::Broken:  return RiposteMultiplier;
	case EBossState::Recover: return PunishMultiplier;
	case EBossState::Intro:
	case EBossState::PhaseChange:
	case EBossState::Dead:    return 0.f;
	default:                  return 1.f;
	}
}

void AScytheBoss::FacePlayer(float Dt, float Rate)
{
	AScythePlayer* P = GetTarget();
	if (!P) return;
	const FVector D = Flat(P->GetActorLocation() - GetActorLocation());
	if (D.IsNearlyZero()) return;
	FRotator R = GetActorRotation();
	R.Yaw = FMath::FixedTurn(R.Yaw, D.Rotation().Yaw, Rate * Dt);
	SetActorRotation(R);
}

// ------------------------------------------------------------------ combat

bool AScytheBoss::ReceiveHit(float Damage, const FVector& KnockVelocity, bool bHeavy, AScythePlayer* Source)
{
	if (State == EBossState::Dead || State == EBossState::Intro || State == EBossState::PhaseChange || bUnderground) return false;

	Health -= Damage;
	FlashGlow = 1.f;
	AScytheBloodDrop::Burst(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 120.f * Size), -GetActorForwardVector(), bHeavy ? 14 : 6, 1.f, 1.1f);

	if (Health <= 0.f)
	{
		Health = 0.f;
		Die();
		return true;
	}

	// phase thresholds
	const float Ratio = Health / MaxHealth;
	const int32 WantPhase = (PhaseCount == 3) ? (Ratio < 0.33f ? 2 : (Ratio < 0.66f ? 1 : 0)) : (Ratio < 0.5f ? 1 : 0);
	if (WantPhase > Phase)
	{
		EnterPhase(WantPhase);
		return false;
	}

	if (State != EBossState::Broken) AddPoiseDamage(bHeavy ? 18.f : 6.5f);
	return false;
}

void AScytheBoss::AddPoiseDamage(float Amount)
{
	if (State == EBossState::Dead || State == EBossState::Intro || State == EBossState::PhaseChange || State == EBossState::Broken) return;
	Poise -= Amount;
	PoiseRegenDelay = PoiseRegenWait;
	if (Poise <= 0.f)
	{
		Poise = 0.f;
		State = EBossState::Broken;
		StateTime = 0.f;
		bHaveMove = false;
		FlashGlow = 1.f;
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		GetCharacterMovement()->StopMovementImmediately();
		AScytheBloodDrop::Burst(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 150.f * Size), FVector::UpVector, 24, 1.4f, 1.2f);
	}
}

void AScytheBoss::EnterPhase(int32 NewPhase)
{
	Phase = NewPhase;
	State = EBossState::PhaseChange;
	StateTime = 0.f;
	bHaveMove = false;
	FlashGlow = 1.f;
	Poise = MaxPoise;
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	GetCharacterMovement()->StopMovementImmediately();

	ScytheAudio::PlayAt(GetWorld(), TEXT("boss_roar"), GetActorLocation(), 1.f, 1.1f);
	MoveSpeed *= 1.12f;
	GetCharacterMovement()->MaxWalkSpeed = MoveSpeed;
	for (FBossMove& M : Moves) M.Windup *= 0.92f;

	AScytheBloodDrop::Burst(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 150.f * Size), FVector::UpVector, 40, 1.8f, 1.4f);
	if (UScytheDirector* D = GetWorld()->GetSubsystem<UScytheDirector>())
	{
		D->OnBossPhase(this, Phase);
	}
}

void AScytheBoss::Die()
{
	State = EBossState::Dead;
	StateTime = 0.f;
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionResponseToAllChannels(ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	EyeLight->SetIntensity(0.f);
	AScytheBloodDrop::Burst(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 150.f * Size), FVector::UpVector, 70, 2.2f, 1.6f);
	AScytheBloodDrop::Pool(GetWorld(), GetActorLocation(), 260.f * Size);

	if (UScytheDirector* D = GetWorld()->GetSubsystem<UScytheDirector>())
	{
		D->OnBossKilled(this);
	}
	SetLifeSpan(8.f);
}

bool AScytheBoss::ApplyHit(float Radius, float ArcDegrees, const FVector& Center, const FVector& Forward, float DamageMul)
{
	AScythePlayer* P = GetTarget();
	if (!P) return false;

	const FVector ToP = Flat(P->GetActorLocation() - Center);
	const float Dist = ToP.Size() - P->GetCapsuleComponent()->GetScaledCapsuleRadius();
	if (Dist > Radius) return false;
	if (FMath::Abs(P->GetActorLocation().Z - GetActorLocation().Z) > 300.f * Size) return false;
	if (ArcDegrees < 359.f && !ToP.IsNearlyZero())
	{
		const float CosLimit = FMath::Cos(FMath::DegreesToRadians(ArcDegrees * 0.5f));
		if (FVector::DotProduct(ToP.GetSafeNormal(), Flat(Forward).GetSafeNormal()) < CosLimit) return false;
	}

	const float Dealt = P->TakeDamage(BaseDamage * DamageMul, FDamageEvent(), nullptr, this);
	if (Dealt > 0.f)
	{
		const FVector Away = ToP.IsNearlyZero() ? Forward : ToP.GetSafeNormal();
		P->LaunchCharacter(Away * 650.f + FVector(0.f, 0.f, 260.f), true, true);
	}
	return true;
}

void AScytheBoss::ChooseMove()
{
	AScythePlayer* P = GetTarget();
	if (!P) return;
	const float Dist = Flat(P->GetActorLocation() - GetActorLocation()).Size();

	float Total = 0.f;
	TArray<int32> Idx;
	TArray<float> W;
	for (int32 i = 0; i < Moves.Num(); ++i)
	{
		const FBossMove& M = Moves[i];
		if (M.MinPhase > Phase) continue;
		if (Dist < M.MinDist || Dist > M.MaxDist) continue;
		const float Weight = M.Weight * (i == LastMove ? 0.25f : 1.f);
		Idx.Add(i);
		W.Add(Weight);
		Total += Weight;
	}
	if (Idx.Num() == 0) return;

	float Roll = FMath::FRand() * Total;
	int32 Pick = Idx.Last();
	for (int32 k = 0; k < Idx.Num(); ++k)
	{
		Roll -= W[k];
		if (Roll <= 0.f) { Pick = Idx[k]; break; }
	}
	LastMove = Pick;
	BeginWindup(Moves[Pick]);
}

void AScytheBoss::BeginWindup(const FBossMove& M)
{
	Current = M;
	bHaveMove = true;
	bHitDone = false;
	bMarkerDone = false;
	State = EBossState::Windup;
	StateTime = 0.f;
	GetCharacterMovement()->StopMovementImmediately();
	ScytheAudio::PlayAt(GetWorld(), TEXT("boss_windup"), GetActorLocation(), 0.8f, FMath::FRandRange(0.9f, 1.1f));

	if (AScythePlayer* P = GetTarget())
	{
		LockedDir = Flat(P->GetActorLocation() - GetActorLocation()).GetSafeNormal();
		LockedPos = P->GetActorLocation();
	}
}

void AScytheBoss::BeginActive()
{
	State = EBossState::Active;
	StateTime = 0.f;
	bHitDone = false;
	StartPos = GetActorLocation();

	if (Current.Shape == BossShape::Slam || Current.Shape == BossShape::Leap)
	{
		ScytheAudio::PlayAt(GetWorld(), TEXT("boss_slam"), GetActorLocation(), 1.f, FMath::FRandRange(0.9f, 1.05f));
	}

	switch (Current.Shape)
	{
	case BossShape::Call:
	{
		// never more than six small devils alive at once, so the fight stays readable
		int32 Alive = 0;
		for (TActorIterator<AScytheEnemy> It(GetWorld()); It; ++It) if (*It && !It->IsDead()) ++Alive;
		UScytheDirector* Dir = GetWorld()->GetSubsystem<UScytheDirector>();
		for (int32 i = 0; i < CallSpots.Num() && Alive < 6 && Dir; ++i, ++Alive)
		{
			const FVector& S = CallSpots[i];
			AScytheArena::Rubble(GetWorld(), S, 8, 150.f, 6.f);
			AScytheArena::Crack(GetWorld(), S, 170.f, 4.f);
			AScytheBloodDrop::Burst(GetWorld(), S + FVector(0, 0, 40.f), FVector::UpVector, 16, 1.2f, 1.2f);
			Dir->SpawnEnemyAt((i % 3 == 2) ? ScytheEnemyType::Lunger : ScytheEnemyType::Grunt, S);
		}
		CallSpots.Reset();
		ScytheAudio::PlayAt(GetWorld(), TEXT("boss_roar"), GetActorLocation(), 0.9f, 1.1f);
		break;
	}
	case BossShape::Burrow:
	{
		// erupt exactly where the shadow was
		SetActorEnableCollision(true);
		SetActorLocation(FVector(LockedPos.X, LockedPos.Y, GetActorLocation().Z), false);
		bUnderground = false;
		ScytheAudio::PlayAt(GetWorld(), TEXT("boss_slam"), GetActorLocation(), 1.1f, 0.8f);
		break;
	}
	case BossShape::Lunge:
	case BossShape::Leap:
		GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		GetCharacterMovement()->StopMovementImmediately();
		break;
	case BossShape::Orbs:
	{
		UWorld* W = GetWorld();
		const FVector Origin = GetActorLocation() + FVector(0.f, 0.f, 120.f * Size) + LockedDir * 90.f * ReachScale;
		const bool bRing = Current.Spread >= 359.f;
		const float Base = LockedDir.Rotation().Yaw;
		for (int32 i = 0; i < Current.Count; ++i)
		{
			const float T = Current.Count > 1 ? (float)i / (bRing ? Current.Count : (Current.Count - 1)) : 0.5f;
			const float Yaw = bRing ? Base + T * 360.f : Base + (T - 0.5f) * Current.Spread;
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AScytheProjectile* Orb = W->SpawnActor<AScytheProjectile>(AScytheProjectile::StaticClass(), Origin, FRotator(0.f, Yaw, 0.f), SP))
			{
				Orb->Fire(FRotator(0.f, Yaw, 0.f).Vector(), 850.f, BaseDamage * Current.DamageMul, this);
			}
		}
		bHitDone = true;
		break;
	}
	default:
		break;
	}
}

// ------------------------------------------------------------------ tick

void AScytheBoss::Tick(float Dt)
{
	Super::Tick(Dt);
	StateTime += Dt;
	FlashGlow = FMath::Max(0.f, FlashGlow - Dt * 3.f);

	AScythePlayer* P = GetTarget();
	const FVector Loc = GetActorLocation();
	const float FloorZ = Loc.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	// poise regen
	if (State != EBossState::Broken && State != EBossState::Dead)
	{
		if (PoiseRegenDelay > 0.f) PoiseRegenDelay -= Dt;
		else Poise = FMath::Min(MaxPoise, Poise + PoiseRegenRate * Dt);
	}

	switch (State)
	{
	case EBossState::Intro:
		FacePlayer(Dt, 90.f);
		if (StateTime >= IntroDuration)
		{
			State = EBossState::Chase;
			StateTime = 0.f;
			ThinkDelay = 0.6f;
		}
		break;

	case EBossState::Chase:
	{
		FacePlayer(Dt, 160.f);
		if (!P) break;
		const FVector D = Flat(P->GetActorLocation() - Loc);
		const float Dist = D.Size();
		const FVector Dir = D.GetSafeNormal();

		ThinkDelay -= Dt;
		if (ThinkDelay <= 0.f)
		{
			ChooseMove();
			if (State == EBossState::Windup) break;
			ThinkDelay = 0.15f; // nothing in range yet - keep closing in and look again soon
		}

		const float Stop = 200.f * Size;
		if (Dist > Stop)
		{
			AddMovementInput(Dir, 1.f);
		}
		else
		{
			// circle the player while waiting for the next move
			AddMovementInput(FVector::CrossProduct(Dir, FVector::UpVector), (FMath::Sin(GetWorld()->GetTimeSeconds()) > 0.f) ? 0.6f : -0.6f);
		}
		WalkPhase += Dt * MoveSpeed * 0.018f;
		break;
	}

	case EBossState::Windup:
	{
		const bool bTrackingNow = Current.bTracks && StateTime < Current.Windup * 0.6f;
		if (bTrackingNow)
		{
			FacePlayer(Dt, 220.f);
			if (P)
			{
				LockedDir = Flat(P->GetActorLocation() - Loc).GetSafeNormal();
				LockedPos = P->GetActorLocation();
			}
		}
		else if (!bMarkerDone)
		{
			bMarkerDone = true;
			SetActorRotation(FRotator(0.f, LockedDir.Rotation().Yaw, 0.f));
			const float Life = (Current.Windup - StateTime) + Current.Active + 0.1f;
			const FVector Floor(Loc.X, Loc.Y, FloorZ);
			switch (Current.Shape)
			{
			case BossShape::Cleave: AScytheArena::Marker(GetWorld(), Floor, LockedDir.Rotation().Yaw, Current.Range, Current.Range * 0.9f, Life, false); break;
			case BossShape::Slam:   AScytheArena::Marker(GetWorld(), Floor + LockedDir * 220.f * ReachScale, 0.f, Current.Range, 0.f, Life, true); break;
			case BossShape::Sweep:  AScytheArena::Marker(GetWorld(), Floor, 0.f, Current.Range, 0.f, Life, true); break;
			case BossShape::Lunge:  AScytheArena::Marker(GetWorld(), Floor, LockedDir.Rotation().Yaw, Current.Range, 2.f * 60.f * Size + 80.f, Life, false); break;
			case BossShape::Leap:   AScytheArena::Marker(GetWorld(), FVector(LockedPos.X, LockedPos.Y, FloorZ), 0.f, Current.Range, 0.f, Life, true); break;
			case BossShape::Call:
			{
				// the brood climbs out of the ground around the hero: ground circles first, then the arrival
				CallSpots.Reset();
				const int32 N = Current.Count + (Phase >= 1 ? 2 : 0);
				const FVector Around = P ? P->GetActorLocation() : Loc;
				for (int32 i = 0; i < N; ++i)
				{
					const float Ang = (360.f / N) * i + FMath::FRandRange(-20.f, 20.f);
					const FVector Spot = Around + FRotator(0.f, Ang, 0.f).Vector() * FMath::FRandRange(380.f, 620.f) * FMath::Min(ReachScale, 1.4f);
					CallSpots.Add(FVector(Spot.X, Spot.Y, FloorZ));
					AScytheArena::Marker(GetWorld(), CallSpots.Last(), 0.f, Current.Range, 0.f, Life, true);
				}
				break;
			}
			default: break;
			}
		}
		if (Current.Shape == BossShape::Burrow)
		{
			const float Wp = StateTime / FMath::Max(Current.Windup, 0.1f);
			const FVector Floor(Loc.X, Loc.Y, FloorZ);
			if (Wp > 0.16f && !bUnderground)
			{
				bUnderground = true;
				SetActorEnableCollision(false);
				AScytheArena::Rubble(GetWorld(), Floor, 12, 230.f, 9.f);
				AScytheArena::Crack(GetWorld(), Floor, 260.f, 6.f);
				AScytheBloodDrop::Burst(GetWorld(), Floor + FVector(0, 0, 40.f), FVector::UpVector, 14, 1.2f, 1.1f);
				ScytheAudio::PlayAt(GetWorld(), TEXT("boss_slam"), Loc, 0.8f, 1.2f);
			}
			if (bUnderground)
			{
				const bool bLocked = Wp >= 0.6f;
					if (!bLocked && P) LockedPos = P->GetActorLocation();
				const FVector To = Flat(LockedPos - Loc);
				const float Dist = To.Size();
				if (Dist > 4.f) SetActorLocation(Loc + To.GetSafeNormal() * FMath::Min(Dist, 1700.f * Dt), false);
				TrailTimer -= Dt;
				if (TrailTimer <= 0.f && Dist > 60.f)
				{
					TrailTimer = 0.1f;
					AScytheArena::Rubble(GetWorld(), FVector(Loc.X, Loc.Y, FloorZ), 3, 90.f, 5.f);
				}
				// the shadow: tracks the player, then locks so the dodge is fair
				AScytheArena::Marker(GetWorld(), FVector(LockedPos.X, LockedPos.Y, FloorZ), 0.f, Current.Range, 0.f, 0.09f, true);
					// once locked the ground itself warns: chips jump off the spot every beat until she erupts
					if (bLocked) LockPulse -= Dt;
					if (bLocked && LockPulse <= 0.f)
					{
						LockPulse = 0.14f;
						AScytheArena::Rubble(GetWorld(), FVector(LockedPos.X, LockedPos.Y, FloorZ), 3, Current.Range * 0.7f, 4.f);
					}
			}
		}
		if (StateTime >= Current.Windup) BeginActive();
		break;
	}

	case EBossState::Active:
	{
		const float Alpha = FMath::Clamp(StateTime / FMath::Max(Current.Active, 0.05f), 0.f, 1.f);
		switch (Current.Shape)
		{
		case BossShape::Cleave:
			if (!bHitDone && StateTime > 0.06f) { bHitDone = true; ApplyHit(Current.Range, 120.f, Loc, LockedDir, Current.DamageMul); }
			break;
		case BossShape::Slam:
			if (!bHitDone && StateTime > 0.06f)
			{
				bHitDone = true;
				ApplyHit(Current.Range, 360.f, Loc + LockedDir * 220.f * ReachScale, LockedDir, Current.DamageMul);
				AScytheBloodDrop::Burst(GetWorld(), Loc + LockedDir * 220.f * ReachScale, FVector::UpVector, 16, 1.2f, 1.2f);
				AScytheArena::Rubble(GetWorld(), FVector(Loc.X, Loc.Y, FloorZ) + LockedDir * 220.f * ReachScale, 9, Current.Range, 10.f);
				AScytheArena::Crack(GetWorld(), FVector(Loc.X, Loc.Y, FloorZ) + LockedDir * 220.f * ReachScale, Current.Range * 0.8f, 6.f);
			}
			break;
		case BossShape::Burrow:
			if (!bHitDone && StateTime > 0.1f)
			{
				bHitDone = true;
				ApplyHit(Current.Range, 360.f, Loc, LockedDir, Current.DamageMul);
				const FVector Floor(Loc.X, Loc.Y, FloorZ);
				AScytheArena::Rubble(GetWorld(), Floor, 18, Current.Range, 16.f);
				AScytheArena::Crack(GetWorld(), Floor, Current.Range * 1.25f, 8.f);
				AScytheBloodDrop::Burst(GetWorld(), Floor + FVector(0, 0, 60.f), FVector::UpVector, 28, 1.6f, 1.4f);
			}
			break;
		case BossShape::Sweep:
			if (!bHitDone && StateTime > 0.15f) { bHitDone = true; ApplyHit(Current.Range, 360.f, Loc, LockedDir, Current.DamageMul); }
			break;
		case BossShape::Lunge:
		{
			const float Speed = Current.Range / FMath::Max(Current.Active, 0.1f);
			AddActorWorldOffset(LockedDir * Speed * Dt, true);
			if (!bHitDone) bHitDone = ApplyHit(110.f * Size, 360.f, GetActorLocation(), LockedDir, Current.DamageMul);
			break;
		}
		case BossShape::Leap:
		{
			const FVector Flat0(StartPos.X, StartPos.Y, StartPos.Z);
			const FVector To(LockedPos.X, LockedPos.Y, StartPos.Z);
			FVector NewPos = FMath::Lerp(Flat0, To, Alpha);
			NewPos.Z = StartPos.Z + 4.f * Alpha * (1.f - Alpha) * 380.f;
			SetActorLocation(NewPos, false);
			if (!bHitDone && Alpha >= 1.f)
			{
				bHitDone = true;
				ApplyHit(Current.Range, 360.f, GetActorLocation(), LockedDir, Current.DamageMul);
				AScytheBloodDrop::Burst(GetWorld(), GetActorLocation(), FVector::UpVector, 22, 1.4f, 1.3f);
				AScytheArena::Rubble(GetWorld(), FVector(GetActorLocation().X, GetActorLocation().Y, FloorZ), 10, Current.Range, 11.f);
				AScytheArena::Crack(GetWorld(), FVector(GetActorLocation().X, GetActorLocation().Y, FloorZ), Current.Range * 0.9f, 6.f);
			}
			break;
		}
		default: break;
		}

		if (StateTime >= Current.Active)
		{
			if (GetCharacterMovement()->MovementMode == MOVE_Flying) GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			State = EBossState::Recover;
			StateTime = 0.f;
		}
		break;
	}

	case EBossState::Recover:
		if (StateTime >= Current.Recover)
		{
			State = EBossState::Chase;
			StateTime = 0.f;
			ThinkDelay = FMath::FRandRange(0.25f, 0.7f);
		}
		break;

	case EBossState::Broken:
		if (StateTime >= BrokenDuration)
		{
			Poise = MaxPoise;
			State = EBossState::Recover;
			Current.Recover = 0.6f;
			StateTime = 0.f;
		}
		break;

	case EBossState::PhaseChange:
		FacePlayer(Dt, 90.f);
		if (StateTime >= 2.2f)
		{
			State = EBossState::Chase;
			StateTime = 0.f;
			ThinkDelay = 0.4f;
		}
		break;

	case EBossState::Dead:
		DeathTime += Dt;
		break;
	}

	AnimateVisuals(Dt);
}

// ------------------------------------------------------------------ procedural animation

void AScytheBoss::AnimateVisuals(float Dt)
{
	if (bSkeletal) { AnimateSkeletal(Dt); return; }
	if (!Visual) return;
	const float T = GetWorld()->GetTimeSeconds();

	// Targets (degrees)
	float TArmL = 8.f, TArmR = 8.f, TLean = 0.f, TZ = 0.f, TSpin = 0.f, TCrouch = 1.f;
	float Rate = 7.f;

	const float Walk = (State == EBossState::Chase) ? FMath::Sin(WalkPhase * 2.f) : 0.f;
	float LegSwing = Walk * 32.f;

	switch (State)
	{
	case EBossState::Intro:
	case EBossState::PhaseChange:
		TArmL = -150.f; TArmR = 150.f; TLean = -12.f; Rate = 6.f;
		TZ = FMath::Sin(T * 40.f) * 3.f * FlashGlow;
		break;
	case EBossState::Chase:
		TArmL = -Walk * 30.f + 5.f; TArmR = Walk * 30.f + 5.f; TLean = 8.f; Rate = 10.f;
		break;
	case EBossState::Windup:
	{
		const float W = GetWindupProgress();
		Rate = 6.f;
		switch (Current.Shape)
		{
		case BossShape::Cleave: TArmR = FMath::Lerp(20.f, 175.f, W); TArmL = 30.f; TLean = FMath::Lerp(0.f, -14.f, W); break;
		case BossShape::Slam:   TArmL = TArmR = FMath::Lerp(20.f, 178.f, W); TLean = FMath::Lerp(0.f, -18.f, W); break;
		case BossShape::Sweep:  TArmL = -90.f; TArmR = 90.f; TLean = 6.f; TSpin = W * 60.f; break;
		case BossShape::Lunge:  TArmL = TArmR = FMath::Lerp(10.f, -70.f, W); TLean = FMath::Lerp(0.f, 28.f, W); TCrouch = 1.f - W * 0.12f; break;
		case BossShape::Leap:   TArmL = TArmR = -60.f; TLean = 22.f; TCrouch = 1.f - W * 0.3f; break;
		default:                TArmL = TArmR = FMath::Lerp(10.f, 100.f, W); TLean = -8.f; break; // orbs: arms gather forward
		}
		break;
	}
	case EBossState::Active:
	{
		Rate = 38.f;
		const float A = FMath::Clamp(StateTime / FMath::Max(Current.Active, 0.05f), 0.f, 1.f);
		switch (Current.Shape)
		{
		case BossShape::Cleave: TArmR = 70.f; TArmL = 20.f; TLean = 22.f; break;
		case BossShape::Slam:   TArmL = TArmR = 55.f; TLean = 30.f; break;
		case BossShape::Sweep:  TArmL = -85.f; TArmR = 85.f; TSpin = A * 360.f; Rate = 60.f; break;
		case BossShape::Lunge:  TArmL = TArmR = 110.f; TLean = 38.f; break;
		case BossShape::Leap:   TArmL = TArmR = 150.f * (1.f - A) + 60.f * A; TLean = FMath::Lerp(-10.f, 30.f, A); TCrouch = 1.f; break;
		default:                TArmL = TArmR = 95.f; TLean = 10.f; break;
		}
		LegSwing = (Current.Shape == BossShape::Lunge) ? 40.f : 0.f;
		break;
	}
	case EBossState::Recover:
		TArmL = TArmR = 6.f; TLean = 22.f; TCrouch = 0.94f; Rate = 5.f;
		break;
	case EBossState::Broken:
		TArmL = TArmR = 15.f; TLean = 40.f; TZ = -38.f * Size * 0.5f; TCrouch = 0.78f; Rate = 7.f;
		LegSwing = 70.f;
		break;
	case EBossState::Dead:
		TArmL = TArmR = 25.f; TLean = FMath::Min(DeathTime * 70.f, 88.f); TZ = -40.f * Size * 0.5f * FMath::Min(DeathTime, 1.f); Rate = 4.f;
		break;
	}

	ArmPitchL = FMath::FInterpTo(ArmPitchL, TArmL, Dt, Rate);
	ArmPitchR = FMath::FInterpTo(ArmPitchR, TArmR, Dt, Rate);
	LeanPitch = FMath::FInterpTo(LeanPitch, TLean, Dt, Rate);

	const float Bob = FMath::Sin(T * 2.2f) * 2.5f;
	const float BreatheScale = 1.f + FMath::Sin(T * 2.2f) * 0.012f + FlashGlow * 0.04f;
	Visual->SetRelativeLocation(FVector(0.f, 0.f, -90.f * Size + Bob + TZ));
	Visual->SetRelativeRotation(FRotator(-LeanPitch, TSpin, 0.f));
	Visual->SetRelativeScale3D(FVector(Size * BreatheScale, Size * BreatheScale, Size * BreatheScale * TCrouch));

	if (ArmPivotL) ArmPivotL->SetRelativeRotation(FRotator(ArmPitchL, 0.f, 0.f));
	if (ArmPivotR) ArmPivotR->SetRelativeRotation(FRotator(ArmPitchR, 0.f, 0.f));
	if (LegPivotL) LegPivotL->SetRelativeRotation(FRotator(LegSwing, 0.f, 0.f));
	if (LegPivotR) LegPivotR->SetRelativeRotation(FRotator(-LegSwing, 0.f, 0.f));
	if (HeadPivot) HeadPivot->SetRelativeRotation(FRotator(State == EBossState::Broken ? -30.f : (State == EBossState::Intro ? 25.f : LeanPitch * 0.4f), 0.f, 0.f));

	// boss-specific secondary motion
	if (ExtraPivot)
	{
		if (BossId == 1) ExtraPivot->SetRelativeRotation(FRotator(Walk * 6.f, FMath::Sin(T * 3.f) * 8.f, FMath::Sin(T * 2.f) * 6.f)); // tendrils writhe
		else if (BossId == 2) ExtraPivot->SetRelativeRotation(FRotator(0.f, 0.f, FMath::Sin(T * 3.5f) * (State == EBossState::Chase ? 6.f : 2.f))); // bell sways
		else if (BossId == 4) ExtraPivot->SetRelativeRotation(FRotator(FMath::Sin(T * 2.f) * 5.f, 0.f, 0.f)); // wings
	}

	// eyes burn brighter when telegraphing / vulnerable
	float Glow = 9000.f + FlashGlow * 30000.f;
	if (State == EBossState::Windup) Glow += 18000.f * GetWindupProgress();
	if (State == EBossState::Broken) Glow = 3500.f;
	if (State != EBossState::Dead) EyeLight->SetIntensity(Glow);

	AnimateExtras(Dt, T);
}


// ------------------------------------------------------------------ skeletal body (Leech Queen)

bool AScytheBoss::LoadSkeletalVisuals()
{
	const FString Dir = TEXT("/Game/Devils/LeechQueen/");
	USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, *(Dir + TEXT("SK_LeechQueen.SK_LeechQueen")));
	if (!M) return false;
	USkeletalMeshComponent* Body = GetMesh();
	Body->SetSkeletalMeshAsset(M);
	Body->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, *(Dir + TEXT("M_LeechQueen.M_LeechQueen"))))
	{
		for (int32 i = 0; i < Body->GetNumMaterials(); ++i) Body->SetMaterial(i, Mat);
	}
	auto Ld = [&](const TCHAR* N) { return LoadObject<UAnimSequence>(nullptr, *(Dir + FString(N) + TEXT(".") + FString(N))); };
	QIdle = Ld(TEXT("SK_LeechQueen_Anim"));
	QWalk = Ld(TEXT("A_LeechQueen_Walk"));
	QRun = Ld(TEXT("A_LeechQueen_Run"));
	QPunch = Ld(TEXT("A_LeechQueen_Punch"));
	QHit = Ld(TEXT("A_LeechQueen_HitReact"));
	QDeath = Ld(TEXT("A_LeechQueen_Death"));
	QJump = Ld(TEXT("A_LeechQueen_Jump"));
	QDuck = Ld(TEXT("A_LeechQueen_Duck"));
	if (!QRun) QRun = QWalk;
	if (!QIdle) return false;

	// fit: FitHeight uu tall (650 for the giant), feet on the floor
	const FBoxSphereBounds B = M->GetBounds();
	const float H = static_cast<float>(B.BoxExtent.Z) * 2.f;
	if (H < 1.f) return false;
	const float S = FitHeight / H;
	const float FeetZ = static_cast<float>(B.Origin.Z - B.BoxExtent.Z);
	Body->SetRelativeScale3D(FVector(S));
	Body->SetRelativeLocation(FVector(0.f, 0.f, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - FeetZ * S));
	MeshBaseLoc = Body->GetRelativeLocation();
	MeshBaseScale = Body->GetRelativeScale3D();
	RageMat = LoadObject<UMaterialInterface>(nullptr, *(Dir + TEXT("M_LeechQueenRage.M_LeechQueenRage")));
	Body->SetVisibility(true);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	EyeLight->SetRelativeLocation(FVector(70.f, 0.f, 70.f) * ReachScale);
	bSkeletal = true;
	PlayQ(QIdle, 1.f, true, true);
	return true;
}

void AScytheBoss::PlayQ(UAnimSequence* A, float Rate, bool bLoop, bool bRestart)
{
	if (!A) return;
	if (bRestart || QCur != A)
	{
		QCur = A;
		GetMesh()->PlayAnimation(A, bLoop);
	}
	GetMesh()->SetPlayRate(Rate);
}

void AScytheBoss::AnimateSkeletal(float Dt)
{
	static uint8 LastState = 255;
	const bool bEnteredWindup = (State == EBossState::Windup) && (static_cast<uint8>(State) != LastState);
	LastState = static_cast<uint8>(State);

	auto Len = [](UAnimSequence* A) { return A ? FMath::Max(A->GetPlayLength(), 0.1f) : 1.f; };
	UAnimSequence* A = QIdle;
	float Rate = 1.f;
	bool bLoop = true;
	float Sink = 0.f;

	switch (State)
	{
	case EBossState::Chase:
	{
		const float Spd = GetVelocity().Size2D();
		if (Spd > 40.f) { A = QRun; Rate = FMath::Clamp(Spd / FMath::Max(MoveSpeed, 1.f), 0.7f, 1.4f); }
		break;
	}
	case EBossState::Windup:
	{
		bLoop = false;
		const float W = FMath::Max(Current.Windup, 0.2f);
		switch (Current.Shape)
		{
		case BossShape::Burrow:
			A = QDuck ? QDuck.Get() : QIdle.Get();
			Rate = Len(A) / (W * 0.45f);
			Sink = FMath::Clamp(StateTime / (W * 0.16f), 0.f, 1.f);
			Sink = Sink * Sink * (3.f - 2.f * Sink);
			break;
		case BossShape::Leap:
		case BossShape::Lunge:
			A = QJump ? QJump.Get() : QPunch.Get();
			Rate = 0.5f * Len(A) / W;
			break;
		default:
			A = QPunch ? QPunch.Get() : QIdle.Get();
			Rate = 0.5f * Len(A) / W;
			break;
		}
		break;
	}
	case EBossState::Active:
	{
		bLoop = false;
		const float Ac = FMath::Max(Current.Active, 0.2f);
		switch (Current.Shape)
		{
		case BossShape::Burrow:
		{
			A = QJump ? QJump.Get() : QPunch.Get();
			Rate = Len(A) / Ac;
			const float T = FMath::Clamp(StateTime / (Ac * 0.8f), 0.f, 1.f);
			Sink = 1.f - FMath::Sqrt(T);
			break;
		}
		case BossShape::Leap:
		case BossShape::Lunge:
			A = QJump ? QJump.Get() : QPunch.Get();
			Rate = 0.5f * Len(A) / Ac;
			break;
		default:
			A = QPunch ? QPunch.Get() : QIdle.Get();
			Rate = 0.5f * Len(A) / Ac;
			break;
		}
		break;
	}
	case EBossState::Recover:
		Rate = 0.6f;
		break;
	case EBossState::Broken:
		A = QHit ? QHit.Get() : QIdle.Get(); bLoop = false; Rate = 0.5f;
		break;
	case EBossState::Dead:
		A = QDeath ? QDeath.Get() : QIdle.Get(); bLoop = false; Rate = 0.8f;
		break;
	case EBossState::Intro:
	case EBossState::PhaseChange:
		Rate = 1.5f;
		break;
	}
	PlayQ(A, Rate, bLoop, bEnteredWindup);

	// phase 2: the queen swells, her skin floods red, the ground splits
	if (State == EBossState::PhaseChange && !bRaged && StateTime > 0.9f)
	{
		bRaged = true;
		if (RageMat) for (int32 i = 0; i < GetMesh()->GetNumMaterials(); ++i) GetMesh()->SetMaterial(i, RageMat);
		const FVector Floor(GetActorLocation().X, GetActorLocation().Y, GetActorLocation().Z - 90.f * Size);
		AScytheArena::Rubble(GetWorld(), Floor, 22, 420.f, 18.f);
		AScytheArena::Crack(GetWorld(), Floor, 520.f, 10.f);
		AScytheBloodDrop::Burst(GetWorld(), Floor + FVector(0, 0, 160.f), FVector::UpVector, 40, 1.8f, 1.5f);
		FlashGlow = 1.f;
		ScytheGore::Shockwave(GetWorld(), Floor + FVector(0, 0, 4.f), 900.f * ReachScale);
	}
	if (State == EBossState::PhaseChange)
	{
		// tremble while she grows
		const float Shake = FMath::Sin(StateTime * 60.f) * 6.f * FMath::Clamp(StateTime / 0.9f, 0.f, 1.f);
		GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f + Shake * 0.5f, 0.f));
	}
	else GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	const float WantScale = bRaged ? (ReachScale > 1.f ? 1.38f : 1.18f) : 1.f; // giant: 650 -> about 900 uu, 5x the hero
	RageScale = FMath::FInterpTo(RageScale, WantScale, Dt, 2.f);
	GetMesh()->SetRelativeScale3D(MeshBaseScale * RageScale);
	if (ReachScale > 1.f)
	{
		// the hit body grows with the mesh (radius only: the half height keeps the feet where the mesh expects them)
		const float WantR = 58.f * Size * RageScale;
		if (FMath::Abs(GetCapsuleComponent()->GetUnscaledCapsuleRadius() - WantR) > 2.f) GetCapsuleComponent()->SetCapsuleRadius(WantR);
	}

	SinkAmt = Sink;
	GetMesh()->SetRelativeLocation(MeshBaseLoc - FVector(0.f, 0.f, SinkAmt * 330.f * ReachScale * RageScale));
	// the whole body pulses when hit or telegraphing
	const float Pulse = 1.f + FlashGlow * 0.03f;
	const float Base = GetMesh()->GetRelativeScale3D().X;
	(void)Base;
	(void)Pulse;

	float Glow = 1800.f + FlashGlow * 9000.f;
	if (State == EBossState::Windup) Glow += 6000.f * GetWindupProgress();
	if (State == EBossState::Broken) Glow = 900.f;
	if (bUnderground) Glow = 0.f;
	if (State != EBossState::Dead) EyeLight->SetIntensity(Glow * LightGain);
}
