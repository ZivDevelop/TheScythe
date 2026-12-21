#include "ScythePlayer.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ScytheFoe.h"
#include "ScytheGore.h"
#include "ScytheAssets.h"
#include "ScytheBlood.h"
#include "ScytheDirector.h"
#include "ScytheHUD.h"
#include "ScytheSession.h"
#include "ScytheSave.h"
#include "ScytheAudio.h"

#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Animation/AnimSequence.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "InputCoreTypes.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

namespace
{
	// Target durations (seconds) of the three combo hits at normal speed.
	const float AttackTime[3] = { 0.50f, 0.55f, 0.85f };
	const float DodgeTime = 0.42f;
	const float DodgeInvuln = 0.34f;
	const float PowerTime = 1.1f;

	struct FRank { const TCHAR* Name; float Min; };
	const FRank Ranks[] = { {TEXT("D"), 0.f}, {TEXT("C"), 25.f}, {TEXT("B"), 50.f}, {TEXT("A"), 80.f}, {TEXT("S"), 120.f}, {TEXT("SS"), 170.f}, {TEXT("SSS"), 230.f} };
	const int32 NumRanks = UE_ARRAY_COUNT(Ranks);
}

AScythePlayer::AScythePlayer()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 1700.f, 0.f);
	Move->MaxWalkSpeed = 520.f;
	Move->MaxAcceleration = 3400.f;
	Move->BrakingDecelerationWalking = 2800.f;
	Move->GroundFriction = 9.f;
	Move->JumpZVelocity = 650.f;
	Move->AirControl = 0.4f;

	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -88.f));
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	Boom = CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
	Boom->SetupAttachment(RootComponent);
	Boom->TargetArmLength = 430.f;
	Boom->SocketOffset = BoomOffsetBase;
	Boom->bUsePawnControlRotation = true;
	Boom->bEnableCameraLag = true;
	Boom->CameraLagSpeed = 18.f;
	Boom->bDoCollisionTest = false; // props and the boss gate must never shove the camera into the hero; walls are handled in ApplyCameraArm

	Cam = CreateDefaultSubobject<UCameraComponent>(TEXT("Cam"));
	Cam->SetupAttachment(Boom, USpringArmComponent::SocketName);
	Cam->bUsePawnControlRotation = false;
	Cam->SetFieldOfView(90.f);

	Aura = CreateDefaultSubobject<UPointLightComponent>(TEXT("Aura"));
	Aura->SetupAttachment(RootComponent);
	Aura->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
	Aura->SetIntensity(0.f);
	Aura->SetAttenuationRadius(700.f);
	Aura->SetLightColor(FLinearColor(1.f, 0.04f, 0.03f));
	Aura->SetCastShadows(false);
}

void AScythePlayer::BeginPlay()
{
	Super::BeginPlay();
	LoadAssets();
	if (ScytheSession::bGlass)
	{
		MaxHealth *= 0.4f;
		DamageMult *= 2.f;
	}
	Health = MaxHealth;
	TargetFov = ScytheSession::Settings.Fov;
	Cam->SetFieldOfView(TargetFov);
	PlayAnim(AnimIdle, 1.f, true, true);
}

void AScythePlayer::EndPlay(const EEndPlayReason::Type Reason)
{
	UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	Super::EndPlay(Reason);
}

void AScythePlayer::LoadAssets()
{
	if (USkeletalMesh* M = ScytheAssets::Load<USkeletalMesh>(TEXT("/Game/Characters/scythehybrid/Standing_Idle.Standing_Idle")))
	{
		GetMesh()->SetSkeletalMeshAsset(M);
		ScytheAssets::FitMesh(GetMesh(), 185.f, 88.f);
	}

	AnimIdle = ScytheAssets::Load<UAnimSequence>(TEXT("/Game/Characters/scythehybrid/Standing_Idle_Anim.Standing_Idle_Anim"));
	AnimWalk = ScytheAssets::Load<UAnimSequence>(TEXT("/Game/animationsinplace/Walking.Walking"));
	AnimRun = ScytheAssets::Load<UAnimSequence>(TEXT("/Game/animationsinplace/Running.Running"));
	AnimFast = ScytheAssets::Load<UAnimSequence>(TEXT("/Game/animationsinplace/Fast_Run.Fast_Run"));
	AnimAtk[0] = ScytheAssets::Load<UAnimSequence>(TEXT("/Game/animations/attack1/Standing_Melee_Attack_Horizontal.Standing_Melee_Attack_Horizontal"));
	AnimAtk[1] = ScytheAssets::Load<UAnimSequence>(TEXT("/Game/animations/attack2/Standing_Melee_Attack_Backhand.Standing_Melee_Attack_Backhand"));
	AnimAtk[2] = ScytheAssets::Load<UAnimSequence>(TEXT("/Game/animations/attack1/Sword_And_Shield_Slash_Anim.Sword_And_Shield_Slash_Anim"));
	AnimCharge = ScytheAssets::Load<UAnimSequence>(TEXT("/Game/Characters/scythehybrid/charge/Male_Crouch_Pose.Male_Crouch_Pose"));
	AnimPower = ScytheAssets::Load<UAnimSequence>(TEXT("/Game/Characters/scythehybrid/charge/Standing_Taunt_Battlecry.Standing_Taunt_Battlecry"));
	// Authored for this skeleton in Blender (Tools/hero/author_moves.py): both sickles stay in the hands throughout.
	// Rebuild step 1: parry, block and dodge use the original clips again (the script-posed ones twitched). Hero_Parry,
	// Hero_Dodge and Hero_Block_* stay in Content for the side-by-side comparison in step 4.
	AnimHurt = ScytheAssets::Load<UAnimSequence>(TEXT("/Game/Characters/scythehybrid/Moves/Hero_HitReact.Hero_HitReact"));

	SndSwing[0] = ScytheAssets::Load<USoundBase>(TEXT("/Game/Characters/scythehybrid/charge/atacksw__mp3cut_net_.atacksw__mp3cut_net_"));
	SndSwing[1] = ScytheAssets::Load<USoundBase>(TEXT("/Game/Characters/scythehybrid/charge/atacksw__mp3cut_net___1_.atacksw__mp3cut_net___1_"));
	SndHit = ScytheAssets::Load<USoundBase>(TEXT("/Game/Characters/scythehybrid/charge/cut.cut"));
	SndPower = ScytheAssets::Load<USoundBase>(TEXT("/Game/Characters/scythehybrid/charge/SCYTHE_HYBRID.SCYTHE_HYBRID"));

	// Fallbacks so a missing clip never leaves the character frozen.
	if (!AnimWalk) AnimWalk = AnimRun;
	if (!AnimFast) AnimFast = AnimRun;
	if (!AnimRun) AnimRun = AnimWalk;
	if (!AnimIdle) AnimIdle = AnimWalk;
	for (int32 i = 0; i < 3; ++i)
	{
		if (!AnimAtk[i]) AnimAtk[i] = AnimAtk[0] ? AnimAtk[0] : AnimRun;
	}
	// Rebuild step 4: free CC0 mocap (Quaternius Universal Animation Library) retargeted onto this skeleton by Tools/anim/retarget.py.
	// Launch with -ScytheOrig=parry,block,dodge,charge to bring the original clip of a move back (used for the side-by-side recordings).
	// -ScytheDodgeClip=dash picks the lunge dash instead of the roll.
	{
		FString Orig, DodgeClip;
		FParse::Value(FCommandLine::Get(), TEXT("ScytheOrig="), Orig);
		FParse::Value(FCommandLine::Get(), TEXT("ScytheDodgeClip="), DodgeClip);
		auto Use = [&Orig](const TCHAR* Move) { return !Orig.Contains(Move); };
		const FString Moves = TEXT("/Game/Characters/scythehybrid/Moves/");
		if (Use(TEXT("parry")))
		{
			AnimParry = ScytheAssets::Load<UAnimSequence>(*(Moves + TEXT("Free_Parry.Free_Parry")));
			ParryAnimRate = 1.5f;
		}
		if (Use(TEXT("block")))
		{
			AnimBlockEnter = ScytheAssets::Load<UAnimSequence>(*(Moves + TEXT("Free_BlockEnter.Free_BlockEnter")));
			AnimBlockHold = ScytheAssets::Load<UAnimSequence>(*(Moves + TEXT("Free_BlockHold.Free_BlockHold")));
		}
		if (Use(TEXT("dodge")))
		{
			const bool bRoll = DodgeClip != TEXT("dash"); // roll won the side-by-side: it is the one that reads as moving
			AnimDodge = ScytheAssets::Load<UAnimSequence>(bRoll ? *(Moves + TEXT("Free_Roll.Free_Roll")) : *(Moves + TEXT("Free_Dash.Free_Dash")));
			DodgeAnimRate = AnimDodge ? FMath::Clamp(AnimDodge->GetPlayLength() / 0.40f, 1.f, 4.f) : 1.9f;
		}
		if (Use(TEXT("charge")))
		{
			AnimChargeStrike = ScytheAssets::Load<UAnimSequence>(*(Moves + TEXT("Free_Power.Free_Power")));
		}
	}
	if (!AnimChargeStrike) AnimChargeStrike = AnimAtk[2];
	if (!AnimCharge) AnimCharge = AnimIdle;
	if (!AnimPower) AnimPower = AnimIdle;
	if (!AnimParry) AnimParry = AnimCharge;
	if (!AnimDodge) AnimDodge = AnimFast;
	if (!AnimBlockEnter) AnimBlockEnter = AnimCharge;
	if (!AnimBlockHold) AnimBlockHold = AnimCharge;
	if (!AnimBlockHit) AnimBlockHit = AnimBlockHold;
}

void AScythePlayer::PlayAnim(UAnimSequence* Anim, float Rate, bool bLoop, bool bForce)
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

void AScythePlayer::UpdateLocomotionAnim()
{
	if (HurtAnimTimer > 0.f && AnimHurt)
	{
		PlayAnim(AnimHurt, 1.8f, false);
		return;
	}
	const float Speed = GetVelocity().Size2D();
	if (Speed < 30.f)
	{
		PlayAnim(AnimIdle, 1.f, true);
	}
	else if (Speed <= 340.f)
	{
		PlayAnim(AnimWalk, FMath::Clamp(Speed / 260.f, 0.7f, 1.4f), true);
	}
	else if (Speed <= 680.f)
	{
		PlayAnim(AnimRun, FMath::Clamp(Speed / 520.f, 0.7f, 1.4f), true);
	}
	else
	{
		PlayAnim(AnimFast, FMath::Clamp(Speed / 860.f, 0.8f, 1.4f), true);
	}
}

// ------------------------------------------------------------------ Input

bool AScythePlayer::Pressed(const FKey& A, const FKey& B)
{
	APlayerController* PC = PCache.Get();
	if (!PC) return false;
	bool bAny = false;
	const FKey Keys[2] = { A, B };
	for (const FKey& K : Keys)
	{
		if (!K.IsValid()) continue;
		const bool bDown = PC->IsInputKeyDown(K);
		bool& Prev = KeyPrev.FindOrAdd(K);
		if (bDown && !Prev) bAny = true;
		Prev = bDown;
	}
	return bAny;
}

bool AScythePlayer::Held(const FKey& A, const FKey& B) const
{
	const APlayerController* PC = PCache.Get();
	if (!PC) return false;
	return (A.IsValid() && PC->IsInputKeyDown(A)) || (B.IsValid() && PC->IsInputKeyDown(B));
}

FVector AScythePlayer::GetMoveInputWorld() const
{
	const APlayerController* PC = PCache.Get();
	if (!PC) return FVector::ZeroVector;

	FVector2D In(0.f, 0.f);
	if (PC->IsInputKeyDown(EKeys::W)) In.Y += 1.f;
	if (PC->IsInputKeyDown(EKeys::S)) In.Y -= 1.f;
	if (PC->IsInputKeyDown(EKeys::D)) In.X += 1.f;
	if (PC->IsInputKeyDown(EKeys::A)) In.X -= 1.f;
	In.X += PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	In.Y += PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
	if (In.SizeSquared() > 1.f) In.Normalize();
	if (In.IsNearlyZero(0.05f)) return FVector::ZeroVector;

	const FRotator Yaw(0.f, PC->GetControlRotation().Yaw, 0.f);
	const FVector Fwd = FRotationMatrix(Yaw).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
	return (Fwd * In.Y + Right * In.X).GetClampedToMaxSize(1.f);
}

void AScythePlayer::UpdateLook(float Dt)
{
	APlayerController* PC = PCache.Get();
	if (!PC) return;

	const float Sens = ScytheSession::Settings.Sensitivity;
	float Dx = 0.f, Dy = 0.f;
	PC->GetInputMouseDelta(Dx, Dy);
	FRotator R = PC->GetControlRotation();
	R.Yaw += (Dx * 2.5f + PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX) * 190.f * Dt) * Sens;
	R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch + (Dy * 2.5f + PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY) * 130.f * Dt) * Sens), -60.f, 40.f);
	PC->SetControlRotation(R);
}

// Simple but honest bot: walks to the nearest devil, swings when in reach, dodges (sometimes parries) when
// something nearby is about to hit. It uses the real action paths, so it exercises combat, hit-stop, poise etc.
void AScythePlayer::UpdateBot(float Dt, FVector& Move, bool& bAtk, bool& bDodge, bool& bParry)
{
	Move = FVector::ZeroVector;
	bAtk = bDodge = bParry = false;
	BotAtkTimer -= Dt;
	BotDodgeTimer -= Dt;
	BotParryTimer -= Dt;
	APlayerController* PC = PCache.Get();
	if (!PC) return;

	const FVector Loc = GetActorLocation();
	if (bBotHasGoal)
	{
		FVector To = BotGoal - Loc;
		To.Z = 0.f;
		if (To.Size() > 120.f) Move = To.GetSafeNormal();
		PC->SetControlRotation(FRotator(-8.f, To.Rotation().Yaw, 0.f));
		return;
	}

	AScytheFoe* Nearest = nullptr;
	float NearestD = 1e9f;
	AScytheFoe* Threat = nullptr;
	for (TActorIterator<AScytheFoe> It(GetWorld()); It; ++It)
	{
		AScytheFoe* E = *It;
		if (!E || E->IsDead()) continue;
		const float D = FVector::Dist2D(E->GetActorLocation(), Loc);
		if (D < NearestD) { NearestD = D; Nearest = E; }
		if (E->IsTelegraphing() && E->GetWindupProgress() > 0.6f && D < (E->IsBoss() ? E->GetBodyRadius() * 7.5f : 340.f)) Threat = E;
	}
	if (!Nearest) return;

	FVector Dir = Nearest->GetActorLocation() - Loc;
	Dir.Z = 0.f;
	Dir = Dir.GetSafeNormal();
	PC->SetControlRotation(FRotator(CapturePitch, Dir.Rotation().Yaw + CaptureYaw, 0.f));

	if (Threat)
	{
		FVector ToThreat = Threat->GetActorLocation() - Loc;
		ToThreat.Z = 0.f;
		ToThreat = ToThreat.GetSafeNormal();
		const FVector Side = FVector::CrossProduct(ToThreat, FVector::UpVector);
		if (bBotBlock && ParryCooldown <= 0.f && BotBlockHold <= 0.f && Threat->GetWindupProgress() > 0.35f)
		{
			bParry = true; // tap, then keep holding: the clip turns into a sustained guard
			BotBlockHold = 1.4f;
			return;
		}
		if (bBotCanParry && (!Threat->IsBoss() || BotParryChance >= 1.f) && Threat->GetWindupProgress() > 0.8f && ParryCooldown <= 0.f && BotParryTimer <= 0.f && FMath::FRand() < BotParryChance)
		{
			bParry = true;
			BotParryTimer = 1.2f;
			++BotParries;
			return;
		}
		if (bBotCanDodge && DodgeCooldown <= 0.f && BotDodgeTimer <= 0.f)
		{
			bDodge = true;
			BotDodgeTimer = 0.45f;
			Move = (Side - ToThreat * 0.3f).GetSafeNormal();
			++BotDodges;
			return;
		}
	}

	if (!bBotCanAttack) return; // demo policy: stand and let them come

	const float Reach = Nearest->IsBoss() ? 240.f + Nearest->GetBodyRadius() : 210.f;
	if (NearestD > Reach)
	{
		Move = Dir;
	}
	else if (BotAtkTimer <= 0.f)
	{
		bAtk = true;
		BotAtkTimer = 0.28f;
		++BotSwings;
	}
}

void AScythePlayer::ToggleLock()
{
	if (LockTarget.IsValid())
	{
		LockTarget = nullptr;
		return;
	}
	const APlayerController* PC = PCache.Get();
	if (!PC) return;
	const FVector CamDir = FRotator(0.f, PC->GetControlRotation().Yaw, 0.f).Vector();
	const FVector Loc = GetActorLocation();
	AScytheFoe* Best = nullptr;
	float BestScore = -1e9f;
	for (TActorIterator<AScytheFoe> It(GetWorld()); It; ++It)
	{
		AScytheFoe* E = *It;
		if (!E || E->IsDead()) continue;
		FVector To = E->GetActorLocation() - Loc;
		To.Z = 0.f;
		const float D = To.Size();
		if (D > 2400.f || D < 1.f) continue;
		const float Dot = FVector::DotProduct(To / D, CamDir);
		if (Dot < 0.25f) continue;
		const float Rating = Dot * 700.f - D + (E->IsBoss() ? 600.f : 0.f);
		if (Rating > BestScore)
		{
			BestScore = Rating;
			Best = E;
		}
	}
	LockTarget = Best;
}

void AScythePlayer::UpdateLockOn(float Dt)
{
	AScytheFoe* T = LockTarget.Get();
	APlayerController* PC = PCache.Get();
	if (!T || !PC)
	{
		ArmDesired = FMath::FInterpTo(ArmDesired, 430.f, Dt, 2.5f);
		return;
	}
	if (T->IsDead() || FVector::Dist2D(T->GetActorLocation(), GetActorLocation()) > 3200.f)
	{
		LockTarget = nullptr;
		return;
	}
	// frame big devils: pull the camera back (and a bit up) while locked onto a boss
	// the taller the devil, the farther back (and higher) the camera sits: 720 for a 360 uu body, about 1500 for the 900 uu giant
	const float BossT = T->IsBoss() ? FMath::Clamp((T->GetFramingHeight() - 360.f) / 540.f, 0.f, 1.f) : 0.f;
	const float WantArm = T->IsBoss() ? FMath::Lerp(720.f, 1500.f, BossT) : 430.f;
	ArmDesired = FMath::FInterpTo(ArmDesired, WantArm, Dt, 2.5f);
	const FVector Aim = T->GetActorLocation() + FVector(0.f, 0.f, 60.f) - (GetActorLocation() + FVector(0.f, 0.f, 60.f));
	FRotator Want = Aim.Rotation();
	Want.Pitch = FMath::Clamp(Want.Pitch - (T->IsBoss() ? FMath::Lerp(15.f, 24.f, BossT) : 6.f), -38.f, 15.f); // bosses: camera higher so the hero never hides them
	Want.Roll = 0.f;
	PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Want, Dt, 7.f));
}

// ------------------------------------------------------------------ Tick

void AScythePlayer::Tick(float Dt)
{
	Super::Tick(Dt);

	if (!PCache.IsValid())
	{
		PCache = Cast<APlayerController>(GetController());
	}
	APlayerController* PC = PCache.Get();
	if (!PC) return;

	// Timers
	HurtFlash = FMath::Max(0.f, HurtFlash - Dt * 1.6f);
	NeedBloodFlash = FMath::Max(0.f, NeedBloodFlash - Dt * 2.f);
	DodgeCooldown = FMath::Max(0.f, DodgeCooldown - Dt);
	HurtAnimTimer = FMath::Max(0.f, HurtAnimTimer - Dt);
	HealCooldown = FMath::Max(0.f, HealCooldown - Dt);
	SinceLastAttack += Dt;
	Shake = FMath::Max(0.f, Shake - Dt * 2.8f);

	if (ComboTimer > 0.f)
	{
		ComboTimer -= Dt;
		if (ComboTimer <= 0.f) Combo = 0;
	}
	Style = FMath::Max(0.f, Style - Dt * (5.f + Style * 0.07f));

	// Aura light + Hybrid timer
	if (bHybrid)
	{
		HybridTimeLeft -= Dt;
		const float Flicker = 0.85f + 0.15f * FMath::Sin(GetWorld()->GetTimeSeconds() * 31.f);
		Aura->SetIntensity(9000.f * Flicker);
		if (HybridTimeLeft <= 0.f)
		{
			bHybrid = false;
			Aura->SetIntensity(0.f);
		}
	}

	if (Act == EScytheAct::Dead) return;

	if (bFrozen)
	{
		GetCharacterMovement()->StopMovementImmediately();
		PlayAnim(AnimIdle, 1.f, true);
		Cam->SetFieldOfView(FMath::FInterpTo(Cam->FieldOfView, ScytheSession::Settings.Fov, Dt, 7.f));
		return;
	}

	UpdateLook(Dt);
	if (Pressed(EKeys::Tab, EKeys::MiddleMouseButton) || Pressed(EKeys::Gamepad_RightThumbstick, EKeys::Invalid))
	{
		ToggleLock();
	}
	UpdateLockOn(Dt);
	ApplyCameraArm(Dt);
	ParryCooldown = FMath::Max(0.f, ParryCooldown - Dt);
	ParryFlash = FMath::Max(0.f, ParryFlash - Dt * 2.5f);
	RiposteFlash = FMath::Max(0.f, RiposteFlash - Dt * 1.8f);
	if (ScytheSession::bBloodDecay) Blood = FMath::Max(0.f, Blood - 2.2f * Dt);

	// Camera shake + fov
	Boom->SocketOffset = BoomOffsetBase + (Shake > 0.01f ? FMath::VRand() * Shake * 14.f : FVector::ZeroVector);
	Cam->SetFieldOfView(FMath::FInterpTo(Cam->FieldOfView, TargetFov, Dt, 7.f));
	TargetFov = ScytheSession::Settings.Fov;

	// Sprint: hold Shift = run (default is jog), Ctrl = walk, tap-then-hold Shift = fast run
	const double Now = GetWorld()->GetRealTimeSeconds();
	const bool bShift = Held(EKeys::LeftShift, EKeys::Gamepad_LeftThumbstick);
	if (bShift && !bShiftPrev)
	{
		ShiftDownTime = static_cast<float>(Now);
		bFastRun = (Now - LastShiftTap) < 0.35;
	}
	if (!bShift && bShiftPrev)
	{
		if (Now - ShiftDownTime < 0.22) LastShiftTap = static_cast<float>(Now);
		bFastRun = false;
	}
	bShiftPrev = bShift;

	FVector MoveDir = GetMoveInputWorld();
	bool bBotAtk = false, bBotDodge = false, bBotParry = false;
	if (bBot) UpdateBot(Dt, MoveDir, bBotAtk, bBotDodge, bBotParry);
	float WantedSpeed = 520.f;
	if (Held(EKeys::LeftControl, EKeys::Invalid)) WantedSpeed = 250.f;
	else if (bShift && bFastRun) WantedSpeed = 880.f;
	else if (bShift) WantedSpeed = 600.f;
	if (bHybrid) WantedSpeed *= 1.1f;
	WantedSpeed *= MoveSpeedMult;
	if (Act == EScytheAct::Charge) WantedSpeed = 160.f;
	GetCharacterMovement()->MaxWalkSpeed = FMath::FInterpTo(GetCharacterMovement()->MaxWalkSpeed, WantedSpeed, Dt, 10.f);
	if (Act == EScytheAct::Dodge)
	{
		// the dash must not be braked: no friction while it runs, and the speed cap lifted
		GetCharacterMovement()->MaxWalkSpeed = 2800.f;
		GetCharacterMovement()->GroundFriction = 0.f;
		GetCharacterMovement()->BrakingDecelerationWalking = 0.f;
	}
	else
	{
		GetCharacterMovement()->GroundFriction = 9.f;
		GetCharacterMovement()->BrakingDecelerationWalking = 2800.f;
	}
	if (bFastRun && bShift && GetVelocity().Size2D() > 600.f) TargetFov = ScytheSession::Settings.Fov + 10.f;

	if (Act != EScytheAct::Dodge) DodgeIFrames = FMath::Max(0.f, DodgeIFrames - Dt);

	// Actions
	const bool bAtkPressed = Pressed(EKeys::LeftMouseButton, EKeys::Gamepad_FaceButton_Left) || bBotAtk || ScriptAttack;
	ScriptAttack = false;
	const bool bDodgePressed = Pressed(EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom) || bBotDodge || ScriptDodge;
	ScriptDodge = false;
	const bool bHybridPressed = Pressed(EKeys::E, EKeys::Gamepad_FaceButton_Top);
	const bool bHealPressed = Pressed(EKeys::Q, EKeys::Gamepad_FaceButton_Right);
	BotBlockHold = FMath::Max(0.f, BotBlockHold - Dt);
	const bool bParryPressed = Pressed(EKeys::F, EKeys::Gamepad_RightShoulder) || bBotParry || ScriptParry;
	ScriptParry = false;
	const bool bParryHeld = Held(EKeys::F, EKeys::Gamepad_RightShoulder) || BotBlockHold > 0.f;
	BotChargeHold = FMath::Max(0.f, BotChargeHold - Dt);
	const bool bChargeHeld = Held(EKeys::RightMouseButton, EKeys::Gamepad_LeftTriggerAxis) ||
		PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis) > 0.5f || BotChargeHold > 0.f;

	switch (Act)
	{
	case EScytheAct::Free:
	{
		if (!MoveDir.IsNearlyZero())
		{
			AddMovementInput(MoveDir, 1.f);
		}
		UpdateLocomotionAnim();

		if (bDodgePressed && DodgeCooldown <= 0.f)
		{
			StartDodge(MoveDir);
		}
		else if (bParryPressed && ParryCooldown <= 0.f)
		{
			StartParry();
		}
		else if (bAtkPressed)
		{
			StartAttack();
		}
		else if (bChargeHeld && !bChargeHeldPrev)
		{
			StartCharge();
		}
		else if (bHybridPressed)
		{
			StartHybrid();
		}
		else if (bHealPressed)
		{
			DoHeal();
		}
		break;
	}

	case EScytheAct::Attack:
	{
		ActTime += Dt;
		if (bAtkPressed) bBuffered = true;
		if (bDodgePressed && DodgeCooldown <= 0.f && ActTime > ActDuration * 0.22f)
		{
			StartDodge(MoveDir); // dodge-cancel: any swing, from its first quarter on
			break;
		}
		if (bParryPressed && ParryCooldown <= 0.f && ActTime > ActDuration * 0.5f)
		{
			StartParry();
			break;
		}
		if (!bHitDone && ActTime >= ActDuration * 0.36f)
		{
			bHitDone = true;
			DoAttackSweep();
		}
		if (bBuffered && ActTime >= ActDuration * 0.62f)
		{
			StartAttack();
		}
		else if (ActTime >= ActDuration)
		{
			EndAct();
		}
		break;
	}

	case EScytheAct::Dodge:
	{
		ActTime += Dt;
		DodgeIFrames = FMath::Max(0.f, DodgeInvuln - ActTime);
		{
			// a long, clear dash: about 640 uu, fast at the start and easing out
			const float U = FMath::Clamp(ActTime / ActDuration, 0.f, 1.f);
			const FVector V = DodgeDir * 2300.f * FMath::Sqrt(FMath::Max(0.f, 1.f - U));
			GetCharacterMovement()->Velocity = FVector(V.X, V.Y, GetCharacterMovement()->Velocity.Z);
			DashFxTimer -= Dt;
			if (DashFxTimer <= 0.f && U < 0.75f)
			{
				DashFxTimer = 0.07f;
				for (int32 i = 0; i < 2; ++i)
				{
					const FVector Side = FVector::CrossProduct(DodgeDir, FVector::UpVector);
					ScytheGore::SlashFlash(GetWorld(), GetActorLocation() - DodgeDir * 90.f + Side * FMath::FRandRange(-70.f, 70.f) + FVector(0.f, 0.f, FMath::FRandRange(20.f, 150.f)), DodgeDir, 320.f);
				}
			}
		}
		if (bAtkPressed) bBuffered = true;
		if (ActTime > ActDuration * 0.55f)
		{
			// attack and parry cancel the tail of a dodge
			if (bBuffered) { RestoreCollision(); StartAttack(); break; }
			if (bParryPressed && ParryCooldown <= 0.f) { RestoreCollision(); StartParry(); break; }
		}
		if (ActTime >= ActDuration)
		{
			RestoreCollision();
			EndAct();
		}
		break;
	}

	case EScytheAct::Charge:
	{
		if (bDodgePressed && DodgeCooldown <= 0.f)
		{
			ChargeTime = 0.f; // the wind-up can always be dodged out of
			ChargeTarget = nullptr;
			StartDodge(MoveDir);
			break;
		}
		UpdateCharge(Dt, bChargeHeld);
		if (!MoveDir.IsNearlyZero()) AddMovementInput(MoveDir, 0.5f);
		break;
	}

	case EScytheAct::Power:
	{
		ActTime += Dt;
		if (bDodgePressed && DodgeCooldown <= 0.f && ActTime > ActDuration * 0.45f)
		{
			StartDodge(MoveDir);
			break;
		}
		if (ActTime >= ActDuration)
		{
			EndAct();
		}
		break;
	}

	case EScytheAct::Parry:
	{
		ActTime += Dt;
		if (!MoveDir.IsNearlyZero()) AddMovementInput(MoveDir, 0.5f);
		if (ActTime > 0.26f) // after the timing window the recovery can be cancelled
		{
			if (bDodgePressed && DodgeCooldown <= 0.f) { StartDodge(MoveDir); break; }
			if (bAtkPressed) { StartAttack(); break; }
		}
		if (ActTime >= ActDuration)
		{
			if (bParryHeld) StartBlock();
			else EndAct();
		}
		break;
	}

	case EScytheAct::Block:
	{
		ActTime += Dt;
		BlockHitTimer = FMath::Max(0.f, BlockHitTimer - Dt);
		if (!MoveDir.IsNearlyZero()) AddMovementInput(MoveDir, 0.5f);
		if (bDodgePressed && DodgeCooldown <= 0.f) { StartDodge(MoveDir); break; }
		if (!bParryHeld)
		{
			EndAct();
			break;
		}
		const float EnterLen = AnimBlockEnter ? AnimBlockEnter->GetPlayLength() : 0.25f;
		if (BlockHitTimer > 0.f) PlayAnim(AnimBlockHit, 1.f, false);
		else if (ActTime < EnterLen) PlayAnim(AnimBlockEnter, 1.f, false);
		else PlayAnim(AnimBlockHold, 1.f, true);
		break;
	}

	default:
		break;
	}

	bChargeHeldPrev = bChargeHeld;
}

void AScythePlayer::EndAct()
{
	Act = EScytheAct::Free;
	ActTime = 0.f;
	CurAnim = nullptr; // force the locomotion anim to restart
	UpdateLocomotionAnim();
}

// ------------------------------------------------------------------ Helpers

AScytheFoe* AScythePlayer::FindEnemy(float Range, const FVector& Dir, float MinDot) const
{
	AScytheFoe* Best = nullptr;
	float BestScore = -1e9f;
	const FVector Loc = GetActorLocation();
	for (TActorIterator<AScytheFoe> It(GetWorld()); It; ++It)
	{
		AScytheFoe* E = *It;
		if (!E || E->IsDead()) continue;
		FVector To = E->GetActorLocation() - Loc;
		To.Z = 0.f;
		const float D = To.Size();
		if (D > Range || D < 1.f) continue;
		const float Dot = FVector::DotProduct(To / D, Dir);
		if (Dot < MinDot) continue;
		const float Rating = Dot * 400.f - D;
		if (Rating > BestScore)
		{
			BestScore = Rating;
			Best = E;
		}
	}
	return Best;
}

void AScythePlayer::FaceDirection(const FVector& Dir)
{
	FVector D = Dir;
	D.Z = 0.f;
	if (D.IsNearlyZero()) return;
	SetActorRotation(FRotator(0.f, D.Rotation().Yaw, 0.f));
}

void AScythePlayer::AddShake(float Amount)
{
	Shake = FMath::Min(1.5f, Shake + Amount);
}

void AScythePlayer::HitStop(float RealSeconds, float Dilation)
{
	if (bSlowmo) return;
	UGameplayStatics::SetGlobalTimeDilation(this, Dilation);
	GetWorldTimerManager().SetTimer(HitStopTimer, this, &AScythePlayer::EndHitStop, FMath::Max(0.01f, RealSeconds * Dilation), false);
}

void AScythePlayer::EndHitStop()
{
	if (!bSlowmo) UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
}

void AScythePlayer::BeginPerfectDodge()
{
	AddBlood(18.f);
	Score += 250;
	Style += 14.f;
	bSlowmo = true;
	UGameplayStatics::SetGlobalTimeDilation(this, 0.25f);
	GetWorldTimerManager().SetTimer(SlowmoTimer, this, &AScythePlayer::EndSlowmo, 0.4f * 0.25f, false);
}

void AScythePlayer::EndSlowmo()
{
	bSlowmo = false;
	UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
}

void AScythePlayer::PlayAt(USoundBase* Sound, const FVector& Loc, float Vol, float Pitch)
{
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Loc, Vol * ScytheSession::Settings.Volume, Pitch);
	}
}

void AScythePlayer::NotifyHud(const FVector& Loc, float Dmg, bool bCrit)
{
	if (APlayerController* PC = PCache.Get())
	{
		if (AScytheHUD* H = Cast<AScytheHUD>(PC->GetHUD()))
		{
			H->AddDamageNumber(Loc, FMath::RoundToInt(Dmg), bCrit);
		}
	}
}

void AScythePlayer::RestoreCollision()
{
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
}

void AScythePlayer::AddBlood(float Amount)
{
	Blood = FMath::Clamp(Blood + Amount * BloodGainMult * (Amount > 0.f ? ScytheSession::BloodGain() : 1.f), 0.f, MaxBlood);
}

void AScythePlayer::AddKillReward(bool bExecuted)
{
	++Kills;
	AddBlood(bExecuted ? 30.f : 10.f);
	Style += bExecuted ? 30.f : 10.f;
	Score += (bExecuted ? 600 : 150) * (1 + GetRankIndex());
}

void AScythePlayer::ApplyMeta()
{
	if (ScytheSession::bWeekly) return; // weekly runs stay identical for everyone
	MaxHealth += 1500.f * UScytheSave::GetUpgradeLevel(0);
	Health = MaxHealth;
	DamageMult += 0.10f * UScytheSave::GetUpgradeLevel(1);
	BloodGainMult += 0.12f * UScytheSave::GetUpgradeLevel(2);
	DodgeCooldownMult *= FMath::Pow(0.92f, static_cast<float>(UScytheSave::GetUpgradeLevel(3)));
	WeaponForm = UScytheSave::GetSelectedForm();
	if (WeaponForm == 1) { DamageMult *= 1.4f; MoveSpeedMult = 0.92f; }
	else if (WeaponForm == 2) { DamageMult *= 0.9f; Lifesteal += 0.06f; BloodGainMult += 0.3f; DodgeCooldownMult *= 0.85f; MoveSpeedMult = 1.05f; }
}

void AScythePlayer::ApplyUpgrade(int32 Id)
{
	switch (Id)
	{
	case 0: BloodGainMult += 0.25f; break;
	case 1: DamageMult += 0.20f; break;
	case 2: MaxHealth += 2000.f; Health = FMath::Min(MaxHealth, Health + 3000.f); break;
	case 3: DodgeCooldownMult *= 0.7f; break;
	case 4: Lifesteal += 0.04f; break;
	default: break;
	}
}

int32 AScythePlayer::GetRankIndex() const
{
	int32 Idx = 0;
	for (int32 i = 0; i < NumRanks; ++i)
	{
		if (Style >= Ranks[i].Min) Idx = i;
	}
	return Idx;
}

FString AScythePlayer::GetRankName() const
{
	return FString(Ranks[GetRankIndex()].Name);
}

float AScythePlayer::GetRankProgress() const
{
	const int32 I = GetRankIndex();
	if (I >= NumRanks - 1) return 1.f;
	const float A = Ranks[I].Min;
	const float B = Ranks[I + 1].Min;
	return FMath::Clamp((Style - A) / (B - A), 0.f, 1.f);
}

// ------------------------------------------------------------------ Combat

void AScythePlayer::StartAttack()
{
	if (Act != EScytheAct::Free) UE_LOG(LogTemp, Display, TEXT("[ScytheCancel] act %d -> Attack"), static_cast<int32>(Act));
	AttackIndex = (SinceLastAttack < 0.75f) ? (AttackIndex + 1) % 3 : 0;
	SinceLastAttack = 0.f;

	Act = EScytheAct::Attack;
	ActTime = 0.f;
	bHitDone = false;
	bBuffered = false;

	const float Speedup = bHybrid ? 1.35f : 1.f;
	ActDuration = AttackTime[AttackIndex] / Speedup;

	UAnimSequence* A = AnimAtk[AttackIndex];
	const float Len = A ? A->GetPlayLength() : ActDuration;
	PlayAnim(A, FMath::Clamp(Len / ActDuration, 0.8f, 3.5f), false, true);

	// Aim: input direction, snapped toward a nearby enemy (aim assist)
	FVector Aim = GetMoveInputWorld();
	if (Aim.IsNearlyZero()) Aim = GetActorForwardVector();
	if (AScytheFoe* L = LockTarget.Get())
	{
		Aim = (L->GetActorLocation() - GetActorLocation()).GetSafeNormal();
	}
	else if (AScytheFoe* T = FindEnemy(520.f, Aim.GetSafeNormal(), 0.2f))
	{
		Aim = (T->GetActorLocation() - GetActorLocation()).GetSafeNormal();
	}
	FaceDirection(Aim);

	const float Lunge = (AttackIndex == 2) ? 950.f : 620.f;
	LaunchCharacter(GetActorForwardVector() * Lunge, true, false);

	PlayAt(SndSwing[AttackIndex % 2], GetActorLocation(), 0.8f, FMath::FRandRange(0.95f, 1.15f));
}

void AScythePlayer::DoAttackSweep()
{
	const bool bFinisher = (AttackIndex == 2);
	const float Range = bFinisher ? 340.f : 270.f;
	const float MinDot = bFinisher ? 0.05f : 0.3f;
	const FVector Fwd = GetActorForwardVector();
	const FVector Loc = GetActorLocation();

	int32 HitCount = 0;
	for (TActorIterator<AScytheFoe> It(GetWorld()); It; ++It)
	{
		AScytheFoe* E = *It;
		if (!E || E->IsDead()) continue;

		FVector To = E->GetActorLocation() - Loc;
		To.Z = 0.f;
		const float D = To.Size();
		const float Reach = Range + E->GetBodyRadius();
		if (D > Reach) continue;
		if (D > 60.f && FVector::DotProduct(To / D, Fwd) < MinDot) continue;

		const float Mult = E->GetIncomingDamageMultiplier();
		if (Mult <= 0.f) continue; // invulnerable (boss intro / phase change)

		float Dmg = 140.f + AttackIndex * 45.f;
		if (bFinisher) Dmg *= 2.1f;
		Dmg *= DamageMult * (bHybrid ? 1.6f : 1.f) * (1.f + FMath::Min(Combo, 40) * 0.0125f);
		const bool bRiposte = Mult >= 4.f;
		const bool bCrit = bRiposte || FMath::FRand() < 0.12f;
		if (bCrit && !bRiposte) Dmg *= 1.8f;
		Dmg *= Mult;
		if (bRiposte) RiposteFlash = 1.f;

		const FVector Knock = (To / FMath::Max(D, 1.f)) * (bFinisher ? 1100.f : 520.f);
		// hits on a giant land where the hero actually strikes: on the body surface nearest to the hero, at hero height
		const FVector Chest = E->IsBoss() ? FVector(Loc.X, Loc.Y, Loc.Z + 30.f) + (To / FMath::Max(D, 1.f)) * FMath::Max(D - E->GetBodyRadius(), 40.f) : E->GetActorLocation() + FVector(0.f, 0.f, 30.f);
		const bool bKilled = E->ReceiveHit(Dmg, Knock, bFinisher, this);
		++HitCount;

		// Rewards
		++Combo;
		ComboTimer = 3.f;
		AddBlood(6.f + (Health < MaxHealth * 0.3f ? 4.f : 0.f));
		Style += 6.f + Combo * 0.4f + (bFinisher ? 6.f : 0.f);
		Score += static_cast<int64>(Dmg) * (1 + GetRankIndex());
		const float Heal = ScytheSession::bNoHeal ? 0.f : Dmg * (Lifesteal + (bHybrid ? 0.06f : 0.f));
		if (Heal > 0.f) Health = FMath::Min(MaxHealth, Health + Heal);

		NotifyHud(Chest + FVector(0.f, 0.f, 60.f), Dmg, bCrit);
		AScytheBloodDrop::Burst(GetWorld(), Chest, (To / FMath::Max(D, 1.f)), bFinisher ? 16 : 9, bFinisher ? 1.4f : 1.f);
		if (bKilled) AddKillReward(false);
	}

	if (HitCount > 0)
	{
		PlayAt(SndHit, Loc, 0.9f, bFinisher ? 0.85f : FMath::FRandRange(0.95f, 1.1f));
		ScytheAudio::PlayAt(GetWorld(), TEXT("hit_flesh"), Loc, bFinisher ? 0.9f : 0.5f, bFinisher ? 0.8f : FMath::FRandRange(0.9f, 1.2f));
		AddShake(bFinisher ? 0.9f : 0.35f);
		HitStop(bFinisher ? 0.08f : 0.055f, bFinisher ? 0.04f : 0.06f);
	}
}

void AScythePlayer::StartDodge(const FVector& InputDir)
{
	const EScytheAct PrevAct = Act;
	DodgeDir = InputDir.IsNearlyZero() ? -GetActorForwardVector() : InputDir.GetSafeNormal();
	Act = EScytheAct::Dodge;
	ActTime = 0.f;
	ActDuration = DodgeTime;
	DodgeIFrames = DodgeInvuln;
	DodgeCooldown = 0.65f * DodgeCooldownMult;

	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore); // slip through enemies
	if (!InputDir.IsNearlyZero()) FaceDirection(DodgeDir);
	HurtAnimTimer = 0.f;
	LaunchCharacter(DodgeDir * 2300.f, true, false);
	DashFxTimer = 0.f;
	if (PrevAct != EScytheAct::Free) UE_LOG(LogTemp, Display, TEXT("[ScytheCancel] act %d -> Dodge"), static_cast<int32>(PrevAct));
	PlayAnim(AnimDodge, DodgeAnimRate, AnimDodge == AnimFast, true);
	bBuffered = false;
	AddShake(0.2f);
}

AScytheFoe* AScythePlayer::GetChargeTarget() const
{
	return ChargeTarget.Get();
}

bool AScythePlayer::IsChargeTargetExecutable() const
{
	const AScytheFoe* T = ChargeTarget.Get();
	return T && !T->IsBoss() && T->GetHealthRatio() <= 0.35f;
}

void AScythePlayer::StartCharge()
{
	if (Blood < ChargeCost)
	{
		NeedBloodFlash = 1.f;
		return;
	}
	Act = EScytheAct::Charge;
	ActTime = 0.f;
	ChargeTime = 0.f;
	ChargeTarget = nullptr;
	PlayAnim(AnimCharge, 1.f, true, true);
	PlayAt(SndPower, GetActorLocation(), 0.5f, 1.f);
}

void AScythePlayer::UpdateCharge(float Dt, bool bHeld)
{
	if (!bHeld)
	{
		ReleaseCharge();
		return;
	}

	ChargeTime += Dt;
	const float Ratio = FMath::Clamp(ChargeTime / ChargeNeeded, 0.f, 1.f);
	AddShake(0.02f + Ratio * 0.05f);
	TargetFov = ScytheSession::Settings.Fov - 14.f * Ratio;

	// Pick the target in front of the camera
	FVector CamDir = GetActorForwardVector();
	if (const APlayerController* PC = PCache.Get())
	{
		CamDir = FRotator(0.f, PC->GetControlRotation().Yaw, 0.f).Vector();
	}
	if (AScytheFoe* L = LockTarget.Get())
	{
		ChargeTarget = L;
	}
	else if (!ChargeTarget.IsValid() || ChargeTarget->IsDead())
	{
		ChargeTarget = FindEnemy(2600.f, CamDir, 0.55f);
	}
	else
	{
		AScytheFoe* Better = FindEnemy(2600.f, CamDir, 0.55f);
		if (Better && Better != ChargeTarget.Get() && ChargeTime < 0.4f) ChargeTarget = Better;
	}
	if (AScytheFoe* T = ChargeTarget.Get())
	{
		FaceDirection(T->GetActorLocation() - GetActorLocation());
	}
}

void AScythePlayer::ReleaseCharge()
{
	AScytheFoe* T = ChargeTarget.Get();
	const bool bReady = ChargeTime >= ChargeNeeded && T && !T->IsDead() && Blood >= ChargeCost;

	if (!bReady)
	{
		ChargeTime = 0.f;
		ChargeTarget = nullptr;
		EndAct();
		return;
	}

	Blood -= ChargeCost;
	const bool bExec = !T->IsBoss() && T->GetHealthRatio() <= 0.35f;

	// Blink behind the target
	const FVector OldLoc = GetActorLocation();
	FVector TFwd = T->GetActorForwardVector();
	TFwd.Z = 0.f;
	TFwd = TFwd.GetSafeNormal();
	const FVector Behind = T->GetActorLocation() - TFwd * (T->GetBodyRadius() + 140.f);
	AScytheBloodDrop::Burst(GetWorld(), OldLoc + FVector(0, 0, 40), FVector::UpVector, 14, 0.9f);
	TeleportTo(Behind, FRotator(0.f, (T->GetActorLocation() - Behind).Rotation().Yaw, 0.f));
	if (APlayerController* PC = PCache.Get())
	{
		PC->SetControlRotation(FRotator(-8.f, (T->GetActorLocation() - Behind).Rotation().Yaw, 0.f));
	}

	float Dmg = 750.f + ChargeTime * 220.f;
	Dmg *= DamageMult * (bHybrid ? 1.6f : 1.f);
	if (bExec) Dmg = FMath::Max(Dmg, T->GetMaxHealth() * 2.f);
	Dmg *= T->GetIncomingDamageMultiplier();
	if (T->IsPoiseBroken()) RiposteFlash = 1.f;
	T->AddPoiseDamage(60.f);

	const FVector Chest = T->GetActorLocation() + FVector(0, 0, 30);
	const bool bKilled = T->ReceiveHit(Dmg, TFwd * -1.f * 1500.f, true, this);
	NotifyHud(Chest + FVector(0, 0, 80), FMath::Min(Dmg, 99999.f), true);
	AScytheBloodDrop::Burst(GetWorld(), Chest, GetActorForwardVector(), 40, 1.9f, 1.4f);
	// the blow has to feel like it lands on something huge: crossed cuts, a ring of force, a camera kick
	{
		const FVector CutDir = (T->GetActorLocation() - OldLoc).GetSafeNormal2D();
		const FVector Side = FVector::CrossProduct(CutDir, FVector::UpVector);
		ScytheGore::SlashFlash(GetWorld(), Chest, (Side + FVector(0, 0, 0.6f)).GetSafeNormal(), 520.f);
		ScytheGore::SlashFlash(GetWorld(), Chest, (-Side + FVector(0, 0, 0.5f)).GetSafeNormal(), 420.f);
		ScytheGore::SlashFlash(GetWorld(), Chest, (FVector::UpVector + Side * 0.25f).GetSafeNormal(), 380.f);
		const float FloorZ = T->GetActorLocation().Z - T->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		ScytheGore::Shockwave(GetWorld(), FVector(T->GetActorLocation().X, T->GetActorLocation().Y, FloorZ), 640.f);
	}
	if (bKilled)
	{
		AddKillReward(true);
		if (!ScytheSession::bNoHeal) Health = FMath::Min(MaxHealth, Health + MaxHealth * 0.06f);
	}
	++Combo;
	ComboTimer = 3.f;
	Style += 22.f;
	Score += static_cast<int64>(Dmg) * (1 + GetRankIndex());

	PlayAt(SndHit, Behind, 1.f, 0.7f);
	AddShake(2.2f);
	HitStop(0.24f, 0.02f);

	ChargeTime = 0.f;
	ChargeTarget = nullptr;

	Act = EScytheAct::Power;
	ActTime = 0.f;
	ActDuration = 0.5f;
	DodgeIFrames = 0.5f;
	PlayAnim(AnimChargeStrike, FMath::Clamp((AnimChargeStrike ? AnimChargeStrike->GetPlayLength() : 0.5f) / 0.55f, 0.8f, 3.f), false, true);
}

void AScythePlayer::StartParry()
{
	Act = EScytheAct::Parry;
	ActTime = 0.f;
	ActDuration = 0.42f;
	bParryHit = false;
	ParryCooldown = 0.7f;
	GetCharacterMovement()->Velocity *= 0.35f; // keep some momentum: a parry from a run should not feel like hitting a wall
	PlayAnim(AnimParry, ParryAnimRate, false, true);
	AddShake(0.1f);
}

// Holding the parry key past the timed-parry window turns into a sustained guard.
void AScythePlayer::StartBlock()
{
	Act = EScytheAct::Block;
	ActTime = 0.f;
	ActDuration = 0.f;
	BlockHitTimer = 0.f;
	GetCharacterMovement()->StopMovementImmediately();
	PlayAnim(AnimBlockEnter, 1.f, false, true);
}

void AScythePlayer::StartHybrid()
{
	if (bHybrid) return;
	if (Blood < HybridCost)
	{
		NeedBloodFlash = 1.f;
		return;
	}
	Blood -= HybridCost;
	Act = EScytheAct::Power;
	ActTime = 0.f;
	ActDuration = PowerTime;
	DodgeIFrames = PowerTime;
	bHybrid = true;
	HybridTimeLeft = 12.f;
	PlayAnim(AnimPower, FMath::Clamp((AnimPower ? AnimPower->GetPlayLength() : PowerTime) / PowerTime, 0.8f, 2.5f), false, true);
	PlayAt(SndPower, GetActorLocation(), 1.f, 1.f);
	AddShake(1.0f);
	AScytheBloodDrop::Burst(GetWorld(), GetActorLocation() + FVector(0, 0, 90), FVector::UpVector, 24, 1.1f);
}

void AScythePlayer::DoHeal()
{
	if (HealCooldown > 0.f || ScytheSession::bNoHeal) return;
	if (Blood < HealCost || Health >= MaxHealth)
	{
		if (Blood < HealCost) NeedBloodFlash = 1.f;
		return;
	}
	Blood -= HealCost;
	Health = FMath::Min(MaxHealth, Health + MaxHealth * 0.25f);
	HealCooldown = 1.f;
	AddShake(0.3f);
	AScytheBloodDrop::Burst(GetWorld(), GetActorLocation() + FVector(0, 0, 100), FVector::UpVector, 10, 0.6f);
}

float AScythePlayer::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (Act == EScytheAct::Dead || DamageAmount <= 0.f) return 0.f;

	// Invulnerable frames (dodge, hybrid power-up, blink recovery)
	if (DodgeIFrames > 0.f)
	{
		if (Act == EScytheAct::Dodge && !bSlowmo)
		{
			BeginPerfectDodge();
		}
		return 0.f;
	}

	// Parry: a well-timed guard in the first 0.26s turns the blow back on the attacker's poise.
	if (Act == EScytheAct::Parry && ActTime < 0.26f)
	{
		AScytheFoe* Attacker = Cast<AScytheFoe>(DamageCauser);
		if (Attacker && !Attacker->IsDead())
		{
			Attacker->AddPoiseDamage(Attacker->IsBoss() ? 38.f : 200.f);
		}
		ParryFlash = 1.f;
		bParryHit = true;
		ParryCooldown = 0.f;
		AddBlood(14.f);
		Style += 14.f;
		Score += 300 * (1 + GetRankIndex());
		AddShake(0.8f);
		HitStop(0.09f, 0.05f);
		{
			// bright clash where the blades meet the blow: crossed white-red flashes and a spray of sparks
			const FVector Clash = GetActorLocation() + GetActorForwardVector() * 85.f + FVector(0.f, 0.f, 75.f);
			const FVector R = GetActorRightVector();
			ScytheGore::SlashFlash(GetWorld(), Clash, R + FVector(0.f, 0.f, 0.9f), 140.f);
			ScytheGore::SlashFlash(GetWorld(), Clash, R - FVector(0.f, 0.f, 0.9f), 140.f);
			ScytheGore::SlashFlash(GetWorld(), Clash, FVector(0.f, 0.f, 1.f), 110.f);
			ScytheGore::SlashFlash(GetWorld(), Clash, R, 170.f);
		}
		AScytheBloodDrop::Burst(GetWorld(), GetActorLocation() + GetActorForwardVector() * 70.f + FVector(0.f, 0.f, 60.f), GetActorForwardVector(), 12, 1.2f, 0.8f);
		PlayAt(SndHit, GetActorLocation(), 0.8f, 1.5f);
		ScytheAudio::PlayAt(GetWorld(), TEXT("parry"), GetActorLocation(), 1.f, FMath::FRandRange(0.95f, 1.1f));
		return 0.f;
	}

	// Block (hold the parry key): no flinch, most of the damage soaked, a spark where the blades meet the blow.
	if (Act == EScytheAct::Block)
	{
		AScytheFoe* Attacker = Cast<AScytheFoe>(DamageCauser);
		const float Soak = (Attacker && Attacker->IsBoss()) ? 0.35f : 0.15f;
		const float Chip = DamageAmount * Soak * (bHybrid ? 0.8f : 1.f);
		Health -= Chip;
		BlockHitTimer = AnimBlockHit ? AnimBlockHit->GetPlayLength() : 0.3f;
		PlayAnim(AnimBlockHit, 1.f, false, true);
		Blood = FMath::Max(0.f, Blood - 3.f);
		AddShake(0.35f);
		HitStop(0.04f, 0.2f);
		if (Attacker && !Attacker->IsDead()) Attacker->AddPoiseDamage(Attacker->IsBoss() ? 6.f : 30.f);
		const FVector Guard = GetActorLocation() + GetActorForwardVector() * 60.f + FVector(0.f, 0.f, 70.f);
		ScytheGore::SlashFlash(GetWorld(), Guard, GetActorRightVector() + FVector(0.f, 0.f, 0.6f), 55.f);
		PlayAt(SndHit, GetActorLocation(), 0.6f, 0.6f);
		if (Health <= 0.f)
		{
			Health = 0.f;
			Die();
		}
		return Chip;
	}

	float Dmg = DamageAmount * (bHybrid ? 0.8f : 1.f);
	Health -= Dmg;
	HurtFlash = FMath::Min(1.f, 0.5f + Dmg / 2500.f);
	AddShake(0.5f);
	AddBlood(4.f + (Health < MaxHealth * 0.3f ? 5.f : 0.f));
	Style *= 0.75f;
	Combo = FMath::Max(0, Combo / 2);
	AScytheBloodDrop::Burst(GetWorld(), GetActorLocation() + FVector(0, 0, 40), -GetActorForwardVector(), 8, 0.9f);
	HitStop(0.05f, 0.1f);
	if (AnimHurt && Act == EScytheAct::Free)
	{
		HurtAnimTimer = AnimHurt->GetPlayLength() / 1.8f;
		CurAnim = nullptr;
		PlayAnim(AnimHurt, 1.8f, false, true);
	}

	if (Health <= 0.f)
	{
		Health = 0.f;
		Die();
	}
	return Dmg;
}

void AScythePlayer::Die()
{
	Act = EScytheAct::Dead;
	bHybrid = false;
	Aura->SetIntensity(0.f);
	UGameplayStatics::SetGlobalTimeDilation(this, 1.f);

	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);
	AScytheBloodDrop::Burst(GetWorld(), GetActorLocation(), FVector::UpVector, 40, 1.5f, 1.4f);
}

// The camera only has to stay inside the arena walls: shorten the arm so the camera never ends up behind one.
void AScythePlayer::ApplyCameraArm(float Dt)
{
	float Arm = CaptureArm > 0.f ? CaptureArm : ArmDesired;
	FVector Centre;
	float Half = 0.f;
	APlayerController* PC = PCache.Get();
	UScytheDirector* D = GetWorld() ? GetWorld()->GetSubsystem<UScytheDirector>() : nullptr;
	if (PC && D && D->GetArenaBounds(Centre, Half))
	{
		const FVector Back = -PC->GetControlRotation().Vector();
		const FVector Start = GetActorLocation() + FVector(0.f, 0.f, 70.f);
		const float Limit = Half - 60.f;
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			const float Dir = Axis == 0 ? Back.X : Back.Y;
			if (FMath::Abs(Dir) < 0.01f) continue;
			const float Rel = (Axis == 0 ? Start.X - Centre.X : Start.Y - Centre.Y);
			const float Reach = ((Dir > 0.f ? Limit : -Limit) - Rel) / Dir;
			Arm = FMath::Min(Arm, FMath::Max(Reach, 140.f));
		}
	}
	// props must never hide the hero: sweep from the head toward the camera and stop in front of whatever is in the way
	if (PC)
	{
		const FVector From = GetActorLocation() + FVector(0.f, 0.f, 80.f);
		const FVector Back = -PC->GetControlRotation().Vector();
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ScytheCamera), false, this);
		if (GetWorld()->SweepSingleByChannel(Hit, From, From + Back * Arm, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(22.f), Q))
		{
			Arm = FMath::Min(Arm, FMath::Max(Hit.Distance - 12.f, 190.f));
		}
	}
	// pull in quickly (never let the camera poke through), ease back out
	Boom->TargetArmLength = Arm < Boom->TargetArmLength ? Arm : FMath::FInterpTo(Boom->TargetArmLength, Arm, Dt, 5.f);
}
