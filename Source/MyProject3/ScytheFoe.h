#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ScytheFoe.generated.h"

class AScythePlayer;

// Common base for everything the player can fight (minions and bosses).
UCLASS(Abstract)
class MYPROJECT3_API AScytheFoe : public ACharacter
{
	GENERATED_BODY()

public:
	// Returns true if this hit killed the foe.
	virtual bool ReceiveHit(float Damage, const FVector& KnockVelocity, bool bHeavy, AScythePlayer* Source) { return false; }
	virtual void AddPoiseDamage(float Amount) {}

	virtual bool IsDead() const { return false; }
	virtual bool IsTelegraphing() const { return false; }
	virtual float GetWindupProgress() const { return 0.f; }
	virtual bool IsPoiseBroken() const { return false; }
	virtual float GetPoiseRatio() const { return 0.f; }
	virtual bool IsBoss() const { return false; }
	virtual float GetFramingHeight() const { return 360.f; } // how tall the camera should assume this foe is (bosses override)
	virtual FString GetFoeName() const { return FString(); }
	// Applied by the player before ReceiveHit (riposte on a broken boss, punish during recovery).
	virtual float GetIncomingDamageMultiplier() const { return 1.f; }

	float GetHealthRatio() const { return MaxHealth > 0.f ? Health / MaxHealth : 0.f; }
	float GetMaxHealth() const { return MaxHealth; }
	float GetBodyRadius() const;

protected:
	float Health = 400.f;
	float MaxHealth = 400.f;
};
