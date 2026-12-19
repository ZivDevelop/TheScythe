#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScytheArena.generated.h"

class UMaterialInstanceDynamic;
class UStaticMesh;
class AStaticMeshActor;

// A stage arena assembled at runtime from engine primitives, far away from the level's own geometry.
UCLASS()
class MYPROJECT3_API AScytheArena : public AActor
{
	GENERATED_BODY()

public:
	AScytheArena();

	static AScytheArena* Build(UWorld* World, int32 StageIndex);
	void Teardown();

	FVector GetOrigin() const { return Origin; }
	FVector GetGatePos() const;
	FVector GetBossSpawn() const;
	void SetGateOpen(bool bOpen);
	float GetHalfSize() const { return Half; }

	// Flat danger marker on the floor (used to telegraph boss attacks).
	static void Marker(UWorld* World, const FVector& Loc, float YawDeg, float Length, float Width, float Life, bool bCircle);
	static UMaterialInstanceDynamic* ColorMat(const FLinearColor& Color);
	static UStaticMesh* Shape(const TCHAR* Name); // "Cube", "Sphere", "Cylinder", "Cone"

private:
	AStaticMeshActor* Box(const FVector& Center, const FVector& HalfExtent, const FLinearColor& Color, bool bCollide, bool bGlow = false, bool bHidden = false);
	AStaticMeshActor* Pillar(const FVector& BaseCenter, float Diameter, float Height, const FLinearColor& Color);
	void AddLight(const FVector& Loc, const FLinearColor& Color, float Intensity, float Radius);

	void Layout(int32 Layout, const struct FScytheStageDef& Def);

	TArray<TWeakObjectPtr<AActor>> Parts;
	TWeakObjectPtr<AActor> Gate;
	TWeakObjectPtr<AActor> GateLight;

	FVector Origin = FVector(400000.0, 0.0, 0.0);
	float Half = 1800.f;
	int32 Stage = 0;
};
