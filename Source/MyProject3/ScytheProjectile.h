#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScytheProjectile.generated.h"

class UStaticMeshComponent;

// A glowing blood orb fired by bosses.
UCLASS()
class MYPROJECT3_API AScytheProjectile : public AActor
{
	GENERATED_BODY()

public:
	AScytheProjectile();
	virtual void Tick(float DeltaSeconds) override;

	void Fire(const FVector& Direction, float Speed, float InDamage, AActor* InOwner);

private:
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mesh;

	FVector Velocity = FVector::ZeroVector;
	float Damage = 500.f;
	TWeakObjectPtr<AActor> Shooter;
};
