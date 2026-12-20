#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScytheBlood.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;

// A physics blood droplet. Leaves a flat red splat where it lands, then disappears.
UCLASS()
class MYPROJECT3_API AScytheBloodDrop : public AActor
{
	GENERATED_BODY()

public:
	AScytheBloodDrop();
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	// Spray Count droplets from Loc, mostly along Dir.
	static void Burst(UWorld* World, const FVector& Loc, const FVector& Dir, int32 Count, float Power = 1.f, float Size = 1.f);
	// Place a splat on the floor below Loc.
	static void Splat(UWorld* World, const FVector& Loc, float Size, const FVector& Velocity = FVector::ZeroVector);

	static UMaterialInterface* GetBloodMaterial();
	static UMaterialInterface* GetSplatMaterial();

	void Launch(const FVector& Velocity, float Size);

	UFUNCTION()
	void OnDropHit(UPrimitiveComponent* HitComp, AActor* Other, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

private:
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mesh;

	float DropSize = 1.f;
	bool bLanded = false;
	bool bCounted = false;
};
