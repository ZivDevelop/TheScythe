#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScytheArena.generated.h"

class UMaterialInstanceDynamic;
class UStaticMesh;
class AStaticMeshActor;
class UInstancedStaticMeshComponent;

// A stage arena assembled at runtime from engine primitives, far away from the level's own geometry.
UCLASS()
class MYPROJECT3_API AScytheArena : public AActor
{
	GENERATED_BODY()

public:
	AScytheArena();
	virtual void Tick(float Dt) override;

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

	// Ground destruction: flying chunks, torn slabs that jut out of the floor, radial cracks.
	static void Rubble(UWorld* World, const FVector& FloorLoc, int32 Count, float Radius, float Power);
	static void Crack(UWorld* World, const FVector& FloorLoc, float Radius, float Life);

private:
	AStaticMeshActor* Box(const FVector& Center, const FVector& HalfExtent, const FLinearColor& Color, bool bCollide, bool bGlow = false, bool bHidden = false);
	AStaticMeshActor* Pillar(const FVector& BaseCenter, float Diameter, float Height, const FLinearColor& Color);
	void AddLight(const FVector& Loc, const FLinearColor& Color, float Intensity, float Radius);

	void Layout(int32 Layout, const struct FScytheStageDef& Def);

	// Rain Alley dressing (designed night alley: brick walls, windows, fire escapes, neon, props, wires, rain)
	void BuildAlley(const struct FScytheStageDef& Def);
	void SetupRain();
	void BuildSchool(const struct FScytheStageDef& Def);
	void BuildRooftop(const struct FScytheStageDef& Def);
	AStaticMeshActor* Part(const TCHAR* ShapeName, const FVector& Center, const FVector& HalfExtent, const FRotator& Rot, const FLinearColor& Color, bool bCollide, bool bGlow = false);
	UInstancedStaticMeshComponent* Batch(const TCHAR* ShapeName, const FLinearColor& Color, bool bGlow);
	void Inst(UInstancedStaticMeshComponent* C, const FVector& Center, const FVector& HalfExtent, const FRotator& Rot = FRotator::ZeroRotator);
	void Seg(UInstancedStaticMeshComponent* C, const FVector& A, const FVector& B, float Thick);
	void NeonBlade(const FVector& Base, float Dir, const FLinearColor& Color, int32 Seed);
	// Real props (free CC0 Poly Haven models imported by Tools/arena/import_props.py). Floor position, height in cm; false if the asset is missing.
	bool PlaceProp(const TCHAR* Name, const FVector& FloorPos, const FRotator& Rot, float TargetHeight);
	TMap<FName, TObjectPtr<UInstancedStaticMeshComponent>> PropISM;

	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> RainISM;
	TArray<FVector> RainPos;

	TArray<TWeakObjectPtr<AActor>> Parts;
	TWeakObjectPtr<AActor> Gate;
	TWeakObjectPtr<AActor> GateLight;

	FVector Origin = FVector(400000.0, 0.0, 0.0);
	float Half = 1800.f;
	int32 Stage = 0;
};
