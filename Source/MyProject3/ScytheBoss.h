#pragma once

#include "CoreMinimal.h"
#include "ScytheFoe.h"
#include "ScytheBoss.generated.h"

class UStaticMeshComponent;
class USceneComponent;
class UPointLightComponent;
class AScythePlayer;
class UMaterialInterface;
class UAnimSequence;

// Animated decoration (all driven procedurally in AScytheBoss::AnimateExtras)
struct FChainAnim   // a chainsaw bar whose teeth scroll along it
{
	TArray<UStaticMeshComponent*> Teeth;
	TArray<int32> Index;
	int32 Count = 1;
	float Spacing = 10.f;
	float Speed = 200.f;
	float Offset = 0.f;
};
struct FSpinAnim    // a saw disc spinning about its forward axis
{
	USceneComponent* Pivot = nullptr;
	float Speed = 300.f;
	float Angle = 0.f;
};
struct FTentacleAnim // chain of pivots that writhe
{
	TArray<USceneComponent*> Segs;
	FRotator Base = FRotator::ZeroRotator;
	float Curl = 0.f;
	float Phase = 0.f;
	float Amp = 8.f;
	float Freq = 1.6f;
};

enum class EBossState : uint8
{
	Intro,
	Chase,
	Windup,
	Active,
	Recover,
	Broken,
	PhaseChange,
	Dead
};

// Move shapes
namespace BossShape
{
	enum : uint8 { Cleave = 0, Slam = 1, Lunge = 2, Orbs = 3, Sweep = 4, Leap = 5, Burrow = 6, Call = 7 };
}

struct FBossMove
{
	const TCHAR* Name;
	uint8 Shape;
	float Windup;     // long, readable telegraph
	float Active;
	float Recover;    // punish window
	float Range;      // arc reach / circle radius / lunge distance
	float DamageMul;
	float MinDist;
	float MaxDist;
	uint8 MinPhase;
	float Weight;
	bool bTracks;     // keeps aiming during the first part of the windup
	int32 Count;      // projectiles
	float Spread;     // degrees for projectile fans
};

// An Elden-Ring-style boss: phases, telegraphs, punish windows, poise bar, critical riposte.
UCLASS()
class MYPROJECT3_API AScytheBoss : public AScytheFoe
{
	GENERATED_BODY()

public:
	AScytheBoss();

	virtual void Tick(float DeltaSeconds) override;

	void Configure(int32 InBossId);

	virtual bool ReceiveHit(float Damage, const FVector& KnockVelocity, bool bHeavy, AScythePlayer* Source) override;
	virtual void AddPoiseDamage(float Amount) override;
	virtual bool IsDead() const override { return State == EBossState::Dead; }
	virtual bool IsTelegraphing() const override { return State == EBossState::Windup; }
	virtual float GetWindupProgress() const override;
	virtual bool IsPoiseBroken() const override { return State == EBossState::Broken; }
	virtual float GetPoiseRatio() const override { return MaxPoise > 0.f ? FMath::Clamp(Poise / MaxPoise, 0.f, 1.f) : 0.f; }
	virtual bool IsBoss() const override { return true; }
	virtual float GetFramingHeight() const override { return FitHeight * RageScale; }
	virtual FString GetFoeName() const override;
	virtual float GetIncomingDamageMultiplier() const override;

	int32 GetBossId() const { return BossId; }
	int32 GetPhase() const { return Phase; }
	bool IsInIntro() const { return State == EBossState::Intro; }
	float GetIntroProgress() const { return FMath::Clamp(StateTime / IntroDuration, 0.f, 1.f); }
	bool IsPhaseChanging() const { return State == EBossState::PhaseChange; }

private:
	void BuildVisuals();
	void BuildGorewarden();
	void BuildLeechQueen();
	void BuildBellringer();
	void BuildStalker();
	void BuildAbyssalScythe();
	void AnimateExtras(float Dt, float T);

	// ---- model-building toolkit (ScytheBossVisuals.cpp) ----
	UStaticMeshComponent* Bone(USceneComponent* P, const FVector& A, const FVector& B, float Thick, const FLinearColor& C, bool bGlow = false, const TCHAR* ShapeName = TEXT("Cylinder"));
	void AddTeeth(USceneComponent* P, const FVector& Center, float Width, int32 Count, float Len, float Thick, bool bHang, int32 Seed);
	void AddMouth(USceneComponent* P, const FVector& Center, float Width, float Gap, int32 Count, float Len, float Thick, int32 Seed);
	void AddEye(USceneComponent* P, const FVector& Loc, float Size);
	void AddChainBar(USceneComponent* P, const FVector& Start, const FVector& Dir, float Len, float Width, const FLinearColor& BodyCol, float Speed);
	void AddSawDisc(USceneComponent* P, const FVector& Center, float Radius, int32 TeethCount, const FLinearColor& DiscCol, float Speed);
	USceneComponent* AddTentacle(USceneComponent* P, const FVector& Origin, const FRotator& BaseRot, float Len, int32 Segs, float Thick, const FLinearColor& Col, float Phase, float Amp, float Curl, bool bTipGlow);
	void AddLeechMouth(USceneComponent* P, const FVector& Loc, float Radius, int32 TeethCount, const FVector& Facing);
	void AddRibs(USceneComponent* P, float Z0, int32 Count, float Spread);
	void AddChainLine(USceneComponent* P, const FVector& A, const FVector& B, float LinkSize, const FLinearColor& Col);
	UMaterialInterface* GetMat(const FLinearColor& Color, bool bGlow);

	UStaticMeshComponent* MakePart(USceneComponent* Parent, const TCHAR* ShapeName, const FVector& Loc, const FVector& SizeUU, const FRotator& Rot, const FLinearColor& Color, bool bGlow);
	USceneComponent* MakePivot(USceneComponent* Parent, const FVector& Loc);
	void AnimateVisuals(float Dt);
	void AnimateSkeletal(float Dt);
	bool LoadSkeletalVisuals();
	void PlayQ(UAnimSequence* Anim, float Rate, bool bLoop, bool bRestart);
	void ChooseMove();
	void BeginWindup(const FBossMove& M);
	void BeginActive();
	bool ApplyHit(float Radius, float ArcDegrees, const FVector& Center, const FVector& Forward, float DamageMul);
	void EnterPhase(int32 NewPhase);
	void Die();
	AScythePlayer* GetTarget();
	void FacePlayer(float Dt, float Rate);

	TArray<FBossMove> Moves;

	UPROPERTY() TObjectPtr<USceneComponent> Visual;
	UPROPERTY() TObjectPtr<USceneComponent> ArmPivotL;
	UPROPERTY() TObjectPtr<USceneComponent> ArmPivotR;
	UPROPERTY() TObjectPtr<USceneComponent> LegPivotL;
	UPROPERTY() TObjectPtr<USceneComponent> LegPivotR;
	UPROPERTY() TObjectPtr<USceneComponent> HeadPivot;
	UPROPERTY() TObjectPtr<UPointLightComponent> EyeLight;
	UPROPERTY() TObjectPtr<UPointLightComponent> FillLight; // soft cool light so the body always reads against the dark alley
	UPROPERTY() TObjectPtr<USceneComponent> ExtraPivot; // tendrils / wings / bell, animated per boss
	UPROPERTY() TObjectPtr<USceneComponent> WeaponPivot;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> VisualParts;

	UPROPERTY() TMap<int64, TObjectPtr<UMaterialInterface>> MatCache;

	TArray<FChainAnim> ChainAnims;
	TArray<FSpinAnim> SpinAnims;
	TArray<FTentacleAnim> TentacleAnims;

	// palette of the current boss
	FLinearColor CBody, CDark, CAccent, CBone, CTooth, CSteel;

	TWeakObjectPtr<AScythePlayer> Target;

	EBossState State = EBossState::Intro;
	int32 BossId = 0;
	int32 Phase = 0;
	int32 PhaseCount = 2;
	float StateTime = 0.f;
	float IntroDuration = 2.8f;
	float Poise = 100.f;
	float MaxPoise = 100.f;
	float PoiseRegenDelay = 0.f;
	float BrokenDuration = 5.f;
	float MoveSpeed = 400.f;
	float BaseDamage = 900.f;
	float Size = 1.f;
	float ThinkDelay = 0.8f;
	float DeathTime = 0.f;
	FBossMove Current{};
	bool bHaveMove = false;
	bool bHitDone = false;
	bool bMarkerDone = false;
	FVector LockedDir = FVector::ForwardVector;
	FVector LockedPos = FVector::ZeroVector;
	FVector StartPos = FVector::ZeroVector;
	int32 LastMove = -1;

	// skeletal body (Leech Queen): clips are driven by the boss state machine
	bool bSkeletal = false;
	bool bUnderground = false;
	float SinkAmt = 0.f;       // 0 = standing, 1 = fully below the floor
	float TrailTimer = 0.f;
	float LockPulse = 0.f;
	TArray<FVector> CallSpots; // where the brood climbs out, shown on the ground before they arrive
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> QIdle;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> QWalk;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> QRun;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> QPunch;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> QHit;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> QDeath;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> QJump;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> QDuck;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> QCur;
	FVector MeshBaseLoc = FVector::ZeroVector;
	FVector MeshBaseScale = FVector::OneVector;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> RageMat;
	bool bRaged = false;
	float RageScale = 1.f;
	float ReachScale = 1.f;   // giant devils: every reach, range and offset in the move tables scales with the body
	float FitHeight = 360.f;  // body height in uu at normal size (phase 2 grows it by RageScale)
	float LightGain = 1.f;    // point-light intensity follows the square of the scale

	// procedural animation state
	float ArmPitchL = 0.f;
	float ArmPitchR = 0.f;
	float LeanPitch = 0.f;
	float WalkPhase = 0.f;
	float FlashGlow = 0.f;
};
