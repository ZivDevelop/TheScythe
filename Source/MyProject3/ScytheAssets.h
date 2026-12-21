#pragma once

#include "CoreMinimal.h"
#include "UObject/UObjectGlobals.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

// Small helpers for loading the project's existing content by path (no editor work needed).
namespace ScytheAssets
{
	template <typename T>
	T* Load(const TCHAR* ObjectPath)
	{
		return LoadObject<T>(nullptr, ObjectPath);
	}

	// Scales a skeletal mesh so it is TargetHeight tall and its feet touch the bottom of the capsule.
	inline void FitMesh(USkeletalMeshComponent* Comp, float TargetHeight, float CapsuleHalfHeight, FVector ExtraScale = FVector(1.f))
	{
		if (!Comp) return;
		USkeletalMesh* Mesh = Comp->GetSkeletalMeshAsset();
		if (!Mesh) return;

		const FBoxSphereBounds B = Mesh->GetBounds();
		const float Height = static_cast<float>(B.BoxExtent.Z) * 2.f;
		const float Widest = static_cast<float>(FMath::Max(B.BoxExtent.X, B.BoxExtent.Y)) * 2.f;
		// If the mesh is not roughly upright (Z tallest) leave it as authored.
		if (Height < 1.f || Height < Widest * 0.5f) return;

		const float S = TargetHeight / Height;
		const FVector Scale(S * ExtraScale.X, S * ExtraScale.Y, S * ExtraScale.Z);
		const float FeetZ = static_cast<float>(B.Origin.Z - B.BoxExtent.Z);

		Comp->SetRelativeScale3D(Scale);
		Comp->SetRelativeLocation(FVector(0.f, 0.f, -CapsuleHalfHeight - FeetZ * Scale.Z));
	}
}
