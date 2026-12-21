#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScytheBlood.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;
class UInstancedStaticMeshComponent;
class UDecalComponent;

// A burst of blood as real liquid: every droplet flies a ballistic arc and is drawn as a streak stretched along its
// velocity, so a spray reads as a ribbon of fluid. Where a droplet lands it leaves a decal splat.
UCLASS()
class MYPROJECT3_API AScytheBloodSpray : public AActor
{
	GENERATED_BODY()

public:
	AScytheBloodSpray();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	void Init(const FVector& Loc, const FVector& Dir, int32 Count, float Power, float Size);

private:
	struct FDroplet { FVector Pos; FVector Vel; float W; float Stretch; bool bAlive; };
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> ISM;
	TArray<FDroplet> Drops;
	float Age = 0.f;
	int32 Alive = 0;
};

// A pool that spreads under a body, then fades.
UCLASS()
class MYPROJECT3_API AScytheBloodPool : public AActor
{
	GENERATED_BODY()

public:
	AScytheBloodPool();
	virtual void Tick(float DeltaSeconds) override;
	void Init(const FVector& FloorLoc, float Radius);

private:
	UPROPERTY()
	TObjectPtr<UDecalComponent> Decal;
	float Age = 0.f;
	float TargetRadius = 80.f;
	FVector Floor = FVector::ZeroVector;
	float Spin = 0.f;
};

// A physics blood droplet. Leaves a flat red splat where it lands, then disappears.
UCLASS()
class MYPROJECT3_API AScytheBloodDrop : public AActor
{
	GENERATED_BODY()

public:
	AScytheBloodDrop();
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	// Spray Count droplets from Loc, mostly along Dir.
	static void BurstPhysics(UWorld* World, const FVector& Loc, const FVector& Dir, int32 Count, float Power = 1.f, float Size = 1.f);
	static void Burst(UWorld* World, const FVector& Loc, const FVector& Dir, int32 Count, float Power = 1.f, float Size = 1.f);
	// A pool that grows under a corpse.
	static void Pool(UWorld* World, const FVector& Loc, float Radius);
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
