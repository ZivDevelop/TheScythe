#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScytheGore.generated.h"

class UStaticMeshComponent;
class USkeletalMeshComponent;

namespace ScytheGore
{
	enum EPart : uint8 { Head = 0, ArmL, ArmR, LegL, LegR, PartCount };

	// Cuts a body part off a skeletal mesh: the bone is hidden on the victim, a physics chunk is thrown along the
	// slash, and a pulsing blood spurt is attached to the stump. Returns false if the part is gone / unknown.
	bool Sever(USkeletalMeshComponent* Body, uint8 Part, const FVector& SlashDir, float Power);

	// Bright diagonal slash flash through Center, Size cm long.
	void SlashFlash(UWorld* World, const FVector& Center, const FVector& Dir, float Size);

	// A ring of force that rushes out along the floor (heavy impacts).
	void Shockwave(UWorld* World, const FVector& FloorCenter, float Radius);
}

// A severed body part tumbling on real rigid-body physics, dripping blood while it flies.
UCLASS()
class MYPROJECT3_API AScytheLimb : public AActor
{
	GENERATED_BODY()

public:
	AScytheLimb();
	virtual void Tick(float DeltaSeconds) override;

	void Init(const FVector& JointLoc, const FVector& Axis, float Length, float Radius, const FLinearColor& Color, bool bIsHead, const FVector& Velocity);

	UFUNCTION()
	void OnLimbHit(UPrimitiveComponent* HitComp, AActor* Other, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Chunk;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Stump;

	float Age = 0.f;
	float DripTimer = 0.f;
	float SplatCooldown = 0.f;
	int32 Splats = 0;
};

// Blood pumping out of a stump, in pulses that fade as the victim "runs out".
UCLASS()
class MYPROJECT3_API AScytheSpurt : public AActor
{
	GENERATED_BODY()

public:
	AScytheSpurt();
	virtual void Tick(float DeltaSeconds) override;

	void Init(USkeletalMeshComponent* Body, FName Bone, const FVector& OutDir, float StumpRadius, float Duration);

private:
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> StumpCap;

	FVector Dir = FVector::UpVector;
	float Age = 0.f;
	float Life = 1.8f;
	float Acc = 0.f;
};

class UInstancedStaticMeshComponent;

// An expanding ring of slabs hugging the floor.
UCLASS()
class MYPROJECT3_API AScytheShockwave : public AActor
{
	GENERATED_BODY()

public:
	AScytheShockwave();
	virtual void Tick(float DeltaSeconds) override;
	void Init(const FVector& FloorCenter, float InRadius);

private:
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Ring;
	float Age = 0.f;
	float Radius = 400.f;
	FVector Centre = FVector::ZeroVector;
	static constexpr int32 Segs = 36;
};

// A hard white/red cut line that flashes through a victim for a few frames.
UCLASS()
class MYPROJECT3_API AScytheSlashFlash : public AActor
{
	GENERATED_BODY()

public:
	AScytheSlashFlash();
	virtual void Tick(float DeltaSeconds) override;

	void Init(const FVector& Center, const FVector& Dir, float InSize);

private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Core;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Glow;

	float Age = 0.f;
	float Size = 200.f;
};
