#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ScytheEnemy.generated.h"

class UAnimSequence;
class UPointLightComponent;
class AScythePlayer;

namespace ScytheEnemyType
{
	enum : uint8 { Grunt = 0, Lunger = 1, Brute = 2, Devil = 3 };
}

enum class EEnemyState : uint8
{
	Chase,
	Windup,
	Strike,
	Recover,
	Stagger,
	Dead
};

// A twisted devil. Hunts the player, circles, telegraphs its attacks.
UCLASS()
class MYPROJECT3_API AScytheEnemy : public ACharacter
{
	GENERATED_BODY()

public:
	AScytheEnemy();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// Call right after spawning.
	void Configure(uint8 InType, int32 InWave);

	// Returns true if this hit killed the enemy.
	bool ReceiveHit(float Damage, const FVector& KnockVelocity, bool bBreakPoise, AScythePlayer* Source);

	bool IsDead() const { return State == EEnemyState::Dead; }
	bool IsTelegraphing() const { return State == EEnemyState::Windup; }
	float GetHealthRatio() const { return MaxHealth > 0.f ? Health / MaxHealth : 0.f; }
	float GetMaxHealth() const { return MaxHealth; }
	float GetBodyRadius() const;
	uint8 GetEnemyType() const { return Type; }
	float GetWindupProgress() const;

private:
	void LoadAssets();
	void PlayAnim(UAnimSequence* Anim, float Rate, bool bLoop, bool bForce = false);
	void Die();
	void StartWindup();
	void StartStrike();
	void ResolveStrike();
	void FaceTarget(float Dt, float TurnRate);
	AScythePlayer* GetTarget();
	int32 CountAttackers() const;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> EyeLight;

	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimIdle;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimRun;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimHit;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimDeath;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimAtk[3];
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> CurAnim;

	TWeakObjectPtr<AScythePlayer> Target;

	EEnemyState State = EEnemyState::Chase;
	uint8 Type = ScytheEnemyType::Grunt;
	int32 Wave = 1;
	bool bConfigured = false;

	float Health = 400.f;
	float MaxHealth = 400.f;
	float Poise = 1.f;
	float MaxPoise = 1.f;
	float Damage = 350.f;
	float MoveSpeed = 380.f;
	float AttackRange = 170.f;
	float EngageRange = 210.f;
	float WindupTime = 0.5f;
	float StrikeTime = 0.5f;
	float RecoverTime = 0.6f;
	float AttackCooldown = 1.f;
	float StateTime = 0.f;
	float StrafeSign = 1.f;
	float StrafeTimer = 0.f;
	float HitFlash = 0.f;
	float StaggerGrace = 0.f;
	bool bStrikeResolved = false;
	bool bSlam = false;
	FVector LockedDir = FVector::ForwardVector;
	float BodyScale = 1.f;
};
