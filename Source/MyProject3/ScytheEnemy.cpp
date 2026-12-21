#include "ScytheEnemy.h"
#include "ScythePlayer.h"
#include "ScytheDirector.h"
#include "ScytheAssets.h"
#include "ScytheBlood.h"
#include "ScytheGore.h"
#include "ScytheSession.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimSequence.h"
#include "Materials/MaterialInterface.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AScytheEnemy::AScytheEnemy()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(38.f, 90.f);
	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = false;
	Move->bRunPhysicsWithNoController = true;
	Move->MaxWalkSpeed = 380.f;
	Move->MaxAcceleration = 2200.f;
	Move->BrakingDecelerationWalking = 2400.f;

	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -90.f));
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	EyeLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("EyeLight"));
	EyeLight->SetupAttachment(RootComponent);
	EyeLight->SetRelativeLocation(FVector(45.f, 0.f, 70.f));
	EyeLight->SetIntensity(2500.f);
	EyeLight->SetAttenuationRadius(420.f);
	EyeLight->SetLightColor(FLinearColor(1.f, 0.03f, 0.02f));
	EyeLight->SetCastShadows(false);
}

void AScytheEnemy::BeginPlay()
{
	Super::BeginPlay();
	if (!bConfigured)
	{
		Configure(ScytheEnemyType::Grunt, 1);
	}
}

void AScytheEnemy::Configure(uint8 InType, int32 InWave)
{
	bConfigured = true;
	Type = InType;
	Wave = FMath::Max(1, InWave);

	const float HpScale = 1.f + 0.09f * (Wave - 1);
	const float DmgScale = 1.f + 0.04f * (Wave - 1);
	FVector Scale(1.f);

	switch (Type)
	{
	case ScytheEnemyType::Lunger:
		MaxHealth = 260.f * HpScale; Damage = 480.f * DmgScale; MoveSpeed = 460.f;
		AttackRange = 210.f; EngageRange = 760.f; WindupTime = 0.7f; StrikeTime = 0.38f; RecoverTime = 0.9f;
		MaxPoise = 1.f; Scale = FVector(0.85f, 0.85f, 1.12f); bSlam = false;
		break;
	case ScytheEnemyType::Brute:
		MaxHealth = 1800.f * HpScale; Damage = 950.f * DmgScale; MoveSpeed = 250.f;
		AttackRange = 330.f; EngageRange = 300.f; WindupTime = 0.95f; StrikeTime = 0.6f; RecoverTime = 1.1f;
		MaxPoise = 120.f; Scale = FVector(1.45f, 1.45f, 1.3f); bSlam = true;
		break;
	case ScytheEnemyType::Devil:
		MaxHealth = 7500.f * HpScale; Damage = 1300.f * DmgScale; MoveSpeed = 330.f;
		AttackRange = 380.f; EngageRange = 420.f; WindupTime = 0.8f; StrikeTime = 0.6f; RecoverTime = 0.8f;
		MaxPoise = 260.f; Scale = FVector(2.0f, 2.0f, 1.95f); bSlam = true;
		break;
	default: // Grunt
		MaxHealth = 380.f * HpScale; Damage = 340.f * DmgScale; MoveSpeed = 380.f;
		AttackRange = 175.f; EngageRange = 215.f; WindupTime = 0.5f; StrikeTime = 0.5f; RecoverTime = 0.6f;
		MaxPoise = 1.f; Scale = FVector(0.92f, 0.92f, 1.08f); bSlam = false;
		break;
	}
	MaxHealth *= ScytheSession::EnemyHp();
	Damage *= ScytheSession::EnemyDamage();
	WindupTime *= ScytheSession::Telegraph();
	if (ScytheSession::bFrenzy) MoveSpeed *= 1.25f;
	Health = MaxHealth;
	Poise = MaxPoise;
	BodyScale = Scale.X;
	AttackCooldown = FMath::FRandRange(0.4f, 1.6f);
	StrafeSign = FMath::RandBool() ? 1.f : -1.f;

	GetCharacterMovement()->MaxWalkSpeed = MoveSpeed;
	GetCapsuleComponent()->SetCapsuleSize(38.f * BodyScale, 90.f * Scale.Z);

	LoadAssets();
	if (USkeletalMesh* M = GetMesh()->GetSkeletalMeshAsset())
	{
		(void)M;
		ScytheAssets::FitMesh(GetMesh(), 182.f * Scale.Z, GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), FVector(Scale.X / Scale.Z, Scale.X / Scale.Z, 1.f));
	}

	EyeLight->SetIntensity(Type >= ScytheEnemyType::Brute ? 1500.f : 650.f);
	EyeLight->SetAttenuationRadius(300.f);
	PlayAnim(AnimIdle, 1.f, true, true);
}

void AScytheEnemy::LoadAssets()
{
	// Our own devils: CC0 base models reshaped and re-built in Tools/devils (Blender), imported into /Game/Devils.
	const TCHAR* Nice = TEXT("StitchMouth");
	switch (Type)
	{
	case ScytheEnemyType::Lunger: Nice = TEXT("HookCrawler"); break;
	case ScytheEnemyType::Brute: Nice = TEXT("BellBrute"); break;
	case ScytheEnemyType::Devil: Nice = TEXT("Gallows"); break;
	default: break;
	}
	const FString Dir = FString::Printf(TEXT("/Game/Devils/%s/"), Nice);
	auto Path = [&](const FString& Asset) { return Dir + Asset + TEXT(".") + Asset; };

	if (USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, *Path(FString::Printf(TEXT("SK_%s"), Nice))))
	{
		GetMesh()->SetSkeletalMeshAsset(M);
		GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f + DevilMeshYaw, 0.f));
		if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, *Path(FString::Printf(TEXT("M_%s"), Nice))))
		{
			for (int32 i = 0; i < GetMesh()->GetNumMaterials(); ++i) GetMesh()->SetMaterial(i, Mat);
			UE_LOG(LogTemp, Display, TEXT("[Devil] %s mat=%s slots=%d"), Nice, *Mat->GetName(), GetMesh()->GetNumMaterials());
		}
		else UE_LOG(LogTemp, Warning, TEXT("[Devil] %s material NOT FOUND"), Nice);
		AnimIdle = LoadObject<UAnimSequence>(nullptr, *Path(FString::Printf(TEXT("SK_%s_Anim"), Nice)));
		AnimRun = LoadObject<UAnimSequence>(nullptr, *Path(FString::Printf(TEXT("A_%s_Run"), Nice)));
		AnimHit = LoadObject<UAnimSequence>(nullptr, *Path(FString::Printf(TEXT("A_%s_HitReact"), Nice)));
		AnimDeath = LoadObject<UAnimSequence>(nullptr, *Path(FString::Printf(TEXT("A_%s_Death"), Nice)));
		UAnimSequence* Punch = LoadObject<UAnimSequence>(nullptr, *Path(FString::Printf(TEXT("A_%s_Punch"), Nice)));
		for (int32 i = 0; i < 3; ++i) AnimAtk[i] = Punch;
	}
	else if (USkeletalMesh* Fallback = ScytheAssets::Load<USkeletalMesh>(TEXT("/Game/Characters/marcus/marcus123.marcus123")))
	{
		// devil assets not imported yet: old humanoid keeps the game playable
		GetMesh()->SetSkeletalMeshAsset(Fallback);
		AnimIdle = ScytheAssets::Load<UAnimSequence>(TEXT("/Game/Characters/marcus/animationsd/Fighting_Idle.Fighting_Idle"));
		AnimRun = ScytheAssets::Load<UAnimSequence>(TEXT("/Game/Characters/marcus/animationsd/Running.Running"));
		AnimHit = ScytheAssets::Load<UAnimSequence>(TEXT("/Game/Characters/marcus/animationsd/Taking_Punch.Taking_Punch"));
		AnimDeath = ScytheAssets::Load<UAnimSequence>(TEXT("/Game/Characters/marcus/animationsd/Falling_Back_Death.Falling_Back_Death"));
		AnimAtk[0] = ScytheAssets::Load<UAnimSequence>(TEXT("/Game/Characters/marcus/animationsd/attacking/Hook_Punch.Hook_Punch"));
		AnimAtk[1] = ScytheAssets::Load<UAnimSequence>(TEXT("/Game/Characters/marcus/animationsd/attacking/Cross_Punch.Cross_Punch"));
		AnimAtk[2] = ScytheAssets::Load<UAnimSequence>(TEXT("/Game/Characters/marcus/animationsd/attacking/Punching.Punching"));
	}

	if (!AnimRun) AnimRun = AnimIdle;
	if (!AnimIdle) AnimIdle = AnimRun;
	if (!AnimHit) AnimHit = AnimIdle;
	for (int32 i = 0; i < 3; ++i)
	{
		if (!AnimAtk[i]) AnimAtk[i] = AnimAtk[0] ? AnimAtk[0] : AnimIdle;
	}
}

void AScytheEnemy::DemoAnim(int32 Which)
{
	switch (Which & 3)
	{
	case 1: PlayAnim(AnimRun, 1.f, true, true); break;
	case 2: PlayAnim(AnimAtk[0], 0.9f, false, true); break;
	case 3: PlayAnim(AnimHit, 0.9f, false, true); break;
	default: PlayAnim(AnimIdle, 1.f, true, true); break;
	}
}

void AScytheEnemy::PlayAnim(UAnimSequence* Anim, float Rate, bool bLoop, bool bForce)
{
	if (!Anim) return;
	if (!bForce && Anim == CurAnim)
	{
		GetMesh()->SetPlayRate(Rate);
		return;
	}
	CurAnim = Anim;
	GetMesh()->PlayAnimation(Anim, bLoop);
	GetMesh()->SetPlayRate(Rate);
}

float AScytheEnemy::GetWindupProgress() const
{
	return State == EEnemyState::Windup ? FMath::Clamp(StateTime / FMath::Max(WindupTime, 0.01f), 0.f, 1.f) : 0.f;
}

AScythePlayer* AScytheEnemy::GetTarget()
{
	if (!Target.IsValid())
	{
		Target = Cast<AScythePlayer>(UGameplayStatics::GetPlayerPawn(this, 0));
	}
	return Target.Get();
}

int32 AScytheEnemy::CountAttackers() const
{
	int32 N = 0;
	for (TActorIterator<AScytheEnemy> It(GetWorld()); It; ++It)
	{
		const AScytheEnemy* E = *It;
		if (E && E != this && (E->State == EEnemyState::Windup || E->State == EEnemyState::Strike)) ++N;
	}
	return N;
}

void AScytheEnemy::FaceTarget(float Dt, float TurnRate)
{
	AScythePlayer* P = GetTarget();
	if (!P) return;
	FVector To = P->GetActorLocation() - GetActorLocation();
	To.Z = 0.f;
	if (To.IsNearlyZero()) return;
	const FRotator Want(0.f, To.Rotation().Yaw, 0.f);
	SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), Want, Dt, TurnRate));
}

void AScytheEnemy::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bConfigured) return;

	// Glowing eyes: flicker + flare when struck / winding up
	HitFlash = FMath::Max(0.f, HitFlash - Dt * 4.f);
	const float Base = (Type >= ScytheEnemyType::Brute ? 1500.f : 650.f);
	const float Flicker = 0.8f + 0.2f * FMath::Sin(GetWorld()->GetTimeSeconds() * (Type == ScytheEnemyType::Lunger ? 40.f : 17.f) + GetUniqueID());
	const float Wind = (State == EEnemyState::Windup) ? 2.2f : 1.f;
	EyeLight->SetIntensity(Base * Flicker * Wind + HitFlash * 12000.f);

	if (State == EEnemyState::Dead) return;

	AScythePlayer* P = GetTarget();
	if (!P || P->IsDead())
	{
		PlayAnim(AnimIdle, 1.f, true);
		return;
	}

	StateTime += Dt;
	AttackCooldown = FMath::Max(0.f, AttackCooldown - Dt);
	StaggerGrace = FMath::Max(0.f, StaggerGrace - Dt);

	FVector To = P->GetActorLocation() - GetActorLocation();
	To.Z = 0.f;
	const float Dist = To.Size();
	const FVector Dir = Dist > 1.f ? To / Dist : GetActorForwardVector();

	switch (State)
	{
	case EEnemyState::Chase:
	{
		FaceTarget(Dt, 540.f);

		StrafeTimer -= Dt;
		if (StrafeTimer <= 0.f)
		{
			StrafeSign = FMath::RandBool() ? 1.f : -1.f;
			StrafeTimer = FMath::FRandRange(1.5f, 3.2f);
		}

		FVector Move = Dir;
		if (Dist < 520.f && Dist > EngageRange * 0.8f && AttackCooldown > 0.f)
		{
			// circle the player while the attack is on cooldown
			const FVector Side = FVector::CrossProduct(FVector::UpVector, Dir) * StrafeSign;
			Move = (Dir * 0.35f + Side * 0.9f).GetSafeNormal();
		}
		else if (Dist < EngageRange * 0.8f && AttackCooldown > 0.f)
		{
			Move = -Dir * 0.5f; // back off a little
		}

		if (Dist > EngageRange * 0.75f || AttackCooldown > 0.f)
		{
			AddMovementInput(Move, 1.f);
			PlayAnim(AnimRun, FMath::Clamp(MoveSpeed / 380.f, 0.7f, 1.5f), true);
		}
		else
		{
			PlayAnim(AnimIdle, 1.f, true);
		}

		const int32 MaxAttackers = FMath::Min(1 + Wave / 3, 3);
		if (AttackCooldown <= 0.f && Dist <= EngageRange && CountAttackers() < MaxAttackers)
		{
			StartWindup();
		}
		break;
	}

	case EEnemyState::Windup:
	{
		// Track the player for the first part, then lock so the attack can be dodged.
		if (StateTime < WindupTime * 0.6f)
		{
			FaceTarget(Dt, 720.f);
			LockedDir = Dir;
		}
		PlayAnim(AnimIdle, 1.f, true);
		if (StateTime >= WindupTime)
		{
			StartStrike();
		}
		break;
	}

	case EEnemyState::Strike:
	{
		if (Type == ScytheEnemyType::Lunger && StateTime < StrikeTime * 0.8f)
		{
			// gap-closing lunge
			GetCharacterMovement()->Velocity = LockedDir * 1700.f;
		}
		if (!bStrikeResolved && StateTime >= StrikeTime * 0.45f)
		{
			bStrikeResolved = true;
			ResolveStrike();
		}
		if (StateTime >= StrikeTime)
		{
			State = EEnemyState::Recover;
			StateTime = 0.f;
			PlayAnim(AnimIdle, 1.f, true, true);
		}
		break;
	}

	case EEnemyState::Recover:
	{
		if (StateTime >= RecoverTime)
		{
			State = EEnemyState::Chase;
			StateTime = 0.f;
			AttackCooldown = FMath::FRandRange(1.0f, 2.2f) / (1.f + Wave * 0.03f);
		}
		break;
	}

	case EEnemyState::Stagger:
	{
		if (StateTime >= 0.45f)
		{
			State = EEnemyState::Chase;
			StateTime = 0.f;
			AttackCooldown = FMath::Max(AttackCooldown, 0.7f);
			StaggerGrace = 0.8f;
		}
		break;
	}

	default:
		break;
	}
}

void AScytheEnemy::StartWindup()
{
	State = EEnemyState::Windup;
	StateTime = 0.f;
	bStrikeResolved = false;
	GetCharacterMovement()->StopMovementImmediately();
}

void AScytheEnemy::StartStrike()
{
	State = EEnemyState::Strike;
	StateTime = 0.f;
	bStrikeResolved = false;

	UAnimSequence* A = AnimAtk[FMath::RandRange(0, 2)];
	const float Len = A ? A->GetPlayLength() : StrikeTime;
	PlayAnim(A, FMath::Clamp(Len / StrikeTime, 0.8f, 3.f), false, true);
	if (Type == ScytheEnemyType::Devil)
	{
		// the devil alternates between a slam and a lunge
		bSlam = FMath::RandBool();
	}
}

void AScytheEnemy::ResolveStrike()
{
	AScythePlayer* P = GetTarget();
	if (!P || P->IsDead()) return;

	FVector To = P->GetActorLocation() - GetActorLocation();
	To.Z = 0.f;
	const float Dist = To.Size();
	const FVector Dir = Dist > 1.f ? To / Dist : GetActorForwardVector();
	const float Reach = AttackRange + P->GetCapsuleComponent()->GetScaledCapsuleRadius();

	bool bHit = false;
	if (bSlam)
	{
		bHit = Dist <= Reach + 60.f; // ground slam: all around
		AScytheBloodDrop::Burst(GetWorld(), GetActorLocation() + Dir * 150.f, FVector::UpVector, 14, 1.1f);
	}
	else
	{
		bHit = Dist <= Reach * 1.15f && FVector::DotProduct(Dir, GetActorForwardVector()) > 0.2f;
	}

	if (bHit)
	{
		const float Dealt = P->TakeDamage(Damage, FDamageEvent(), nullptr, this);
		if (Dealt > 0.f)
		{
			P->LaunchCharacter(Dir * 420.f + FVector(0.f, 0.f, 120.f), true, true);
		}
	}
}

bool AScytheEnemy::ReceiveHit(float Dmg, const FVector& KnockVelocity, bool bBreakPoise, AScythePlayer* Source)
{
	if (State == EEnemyState::Dead) return false;

	Health -= Dmg;
	HitFlash = 1.f;

	// the cut: remember where it came from, and flash a slash line through the body
	LastHitDir = KnockVelocity.IsNearlyZero() ? GetActorForwardVector() : KnockVelocity.GetSafeNormal();
	LastHitDmg = Dmg;
	bLastHeavy = bBreakPoise;
	const FVector Across = FVector::CrossProduct(LastHitDir, FVector::UpVector).RotateAngleAxis(FMath::FRandRange(-40.f, 40.f), LastHitDir);
	ScytheGore::SlashFlash(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 20.f), Across, bBreakPoise ? 320.f : 230.f);

	if (Health <= 0.f)
	{
		Health = 0.f;
		Die();
		return true;
	}

	// a heavy blow that does not kill can still take an arm
	if (bBreakPoise && FMath::FRand() < 0.4f)
	{
		ScytheGore::Sever(GetMesh(), FMath::RandBool() ? ScytheGore::ArmL : ScytheGore::ArmR, LastHitDir, 0.9f);
	}

	Poise -= bBreakPoise ? MaxPoise : (25.f + Dmg * 0.05f);
	const bool bHeavy = (Type >= ScytheEnemyType::Brute);
	const bool bInterrupt = Poise <= 0.f || (!bHeavy && StaggerGrace <= 0.f);

	GetCharacterMovement()->StopMovementImmediately();
	LaunchCharacter(KnockVelocity * (bHeavy ? 0.25f : 1.f), true, false);

	if (bInterrupt)
	{
		Poise = MaxPoise;
		State = EEnemyState::Stagger;
		StateTime = 0.f;
		PlayAnim(AnimHit, 1.4f, false, true);
	}
	return false;
}

void AScytheEnemy::Die()
{
	State = EEnemyState::Dead;
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionResponseToAllChannels(ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	PlayAnim(AnimDeath, 1.2f, false, true);
	EyeLight->SetIntensity(0.f);

	AScytheBloodDrop::Burst(GetWorld(), GetActorLocation() + FVector(0, 0, 40), FVector::UpVector, 26, 1.3f, 1.2f);
	AScytheBloodDrop::Pool(GetWorld(), GetActorLocation(), FMath::FRandRange(80.f, 125.f) * (Type == ScytheEnemyType::Brute ? 1.45f : 1.f));
	Dismember(LastHitDmg, bLastHeavy);

	if (UScytheDirector* D = GetWorld()->GetSubsystem<UScytheDirector>())
	{
		D->OnEnemyKilled(this);
	}
	SetLifeSpan(3.5f);
}

void AScytheEnemy::Dismember(float Dmg, bool bHeavy)
{
	// how violent was the killing blow? overkill and heavy swings take more of the body with them
	const bool bOverkill = Dmg > MaxHealth * 2.2f;
	int32 Cuts = bHeavy ? FMath::RandRange(3, 4) : (FMath::FRand() < 0.7f ? 1 : 2);
	if (bOverkill) ++Cuts;

	TArray<uint8> Order = { ScytheGore::ArmL, ScytheGore::ArmR, ScytheGore::LegL, ScytheGore::LegR };
	for (int32 i = Order.Num() - 1; i > 0; --i) Order.Swap(i, FMath::RandRange(0, i));
	if ((bHeavy || bOverkill) && FMath::FRand() < 0.7f) Order.Insert(ScytheGore::Head, 0);

	const float Power = bHeavy ? 1.3f : 1.f;
	for (int32 i = 0; i < Order.Num() && Cuts > 0; ++i)
	{
		if (ScytheGore::Sever(GetMesh(), Order[i], LastHitDir, Power)) --Cuts;
	}
}

void AScytheEnemy::AddPoiseDamage(float Amount)
{
	if (State == EEnemyState::Dead) return;
	Poise -= Amount;
	if (Poise <= 0.f)
	{
		Poise = MaxPoise;
		State = EEnemyState::Stagger;
		StateTime = 0.f;
		PlayAnim(AnimHit, 1.4f, false, true);
	}
}

FString AScytheEnemy::GetFoeName() const
{
	switch (Type)
	{
	case ScytheEnemyType::Lunger: return TEXT("Leaper");
	case ScytheEnemyType::Brute: return TEXT("Brute");
	case ScytheEnemyType::Devil: return TEXT("Devil");
	default: return TEXT("Grunt");
	}
}
