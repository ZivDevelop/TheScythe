#include "ScytheArena.h"
#include "ScytheStages.h"
#include "ScytheBlood.h"

#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/PointLight.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Math/RandomStream.h"
#include "UObject/Package.h"

AScytheArena::AScytheArena()
{
	PrimaryActorTick.bCanEverTick = false;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

UStaticMesh* AScytheArena::Shape(const TCHAR* Name)
{
	const FString Path = FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name);
	return LoadObject<UStaticMesh>(nullptr, *Path);
}

UMaterialInstanceDynamic* AScytheArena::ColorMat(const FLinearColor& Color)
{
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!Base) return nullptr;
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, GetTransientPackage());
	if (MID) MID->SetVectorParameterValue(TEXT("Color"), Color);
	return MID;
}

AStaticMeshActor* AScytheArena::Box(const FVector& Center, const FVector& HalfExtent, const FLinearColor& Color, bool bCollide, bool bGlow, bool bStartHidden)
{
	UWorld* W = GetWorld();
	UStaticMesh* Cube = Shape(TEXT("Cube"));
	if (!W || !Cube) return nullptr;

	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Origin + Center, FRotator::ZeroRotator, SP);
	if (!A) return nullptr;

	UStaticMeshComponent* C = A->GetStaticMeshComponent();
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(Cube);
	C->SetWorldScale3D(HalfExtent * 2.0 / 100.0);

	UMaterialInterface* Mat = nullptr;
	if (bGlow)
	{
		// emissive blood material tinted with the requested colour
		if (UMaterialInterface* Base = AScytheBloodDrop::GetBloodMaterial())
		{
			if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, GetTransientPackage()))
			{
				MID->SetVectorParameterValue(TEXT("Color"), Color);
				Mat = MID;
			}
		}
	}
	if (!Mat) Mat = ColorMat(Color);
	if (Mat) C->SetMaterial(0, Mat);

	C->SetCollisionEnabled(bCollide ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	// props never shove the camera into the hero; the outer walls opt back in (see Create)
	C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	C->SetCastShadow(bCollide);
	if (bStartHidden) A->SetActorHiddenInGame(true);

	Parts.Add(A);
	return A;
}

AStaticMeshActor* AScytheArena::Pillar(const FVector& BaseCenter, float Diameter, float Height, const FLinearColor& Color)
{
	UWorld* W = GetWorld();
	UStaticMesh* Cyl = Shape(TEXT("Cylinder"));
	if (!W || !Cyl) return nullptr;

	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Origin + BaseCenter + FVector(0, 0, Height * 0.5f), FRotator::ZeroRotator, SP);
	if (!A) return nullptr;
	UStaticMeshComponent* C = A->GetStaticMeshComponent();
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(Cyl);
	C->SetWorldScale3D(FVector(Diameter / 100.f, Diameter / 100.f, Height / 100.f));
	if (UMaterialInstanceDynamic* M = ColorMat(Color)) C->SetMaterial(0, M);
	C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Parts.Add(A);
	return A;
}

void AScytheArena::AddLight(const FVector& Loc, const FLinearColor& Color, float Intensity, float Radius)
{
	UWorld* W = GetWorld();
	if (!W) return;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APointLight* L = W->SpawnActor<APointLight>(APointLight::StaticClass(), Origin + Loc, FRotator::ZeroRotator, SP);
	if (!L) return;
	L->SetMobility(EComponentMobility::Movable);
	if (UPointLightComponent* PC = Cast<UPointLightComponent>(L->GetLightComponent()))
	{
		PC->SetIntensity(Intensity);
		PC->SetLightColor(Color);
		PC->SetAttenuationRadius(Radius);
		PC->SetCastShadows(false);
	}
	Parts.Add(L);
}

AScytheArena* AScytheArena::Build(UWorld* World, int32 StageIndex)
{
	if (!World) return nullptr;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AScytheArena* A = World->SpawnActor<AScytheArena>(AScytheArena::StaticClass(), FVector(400000.0, 0.0, 0.0), FRotator::ZeroRotator, SP);
	if (!A) return nullptr;

	A->Stage = StageIndex;
	const FScytheStageDef& Def = ScytheStages::Get(StageIndex);
	A->Half = (Def.Layout == 3) ? 2000.f : 1800.f;

	// Floor + outer walls (walls are invisible on the Abyss stage so it feels open)
	auto Solid = [](AStaticMeshActor* S)
	{
		if (S) S->GetStaticMeshComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
	};
	Solid(A->Box(FVector(0, 0, -50), FVector(A->Half + 400.f, A->Half + 400.f, 50), Def.FloorColor, true));
	const bool bOpen = (Def.Layout == 4);
	const FVector WallExt(A->Half + 100.f, 60.f, 450.f);
	Solid(A->Box(FVector(0, A->Half + 60.f, 400), WallExt, Def.WallColor, true, false, bOpen));
	Solid(A->Box(FVector(0, -A->Half - 60.f, 400), WallExt, Def.WallColor, true, false, bOpen));
	Solid(A->Box(FVector(A->Half + 60.f, 0, 400), FVector(60.f, A->Half + 100.f, 450.f), Def.WallColor, true, false, bOpen));
	Solid(A->Box(FVector(-A->Half - 60.f, 0, 400), FVector(60.f, A->Half + 100.f, 450.f), Def.WallColor, true, false, bOpen));

	A->Layout(Def.Layout, Def);

	// Boss fog gate (hidden until the waves are cleared)
	AStaticMeshActor* G = A->Box(FVector(A->Half - 120.f, 0, 300), FVector(25.f, 260.f, 300.f), FLinearColor(4.f, 0.2f, 0.25f), false, true, true);
	A->Gate = G;
	return A;
}

void AScytheArena::Layout(int32 L, const FScytheStageDef& Def)
{
	FRandomStream R(1234 + L * 77);
	const FLinearColor Light = Def.LightColor;

	switch (L)
	{
	case 0: // Rain Alley: crates, neon posts
	{
		for (int32 i = 0; i < 8; ++i)
		{
			const FVector P(R.FRandRange(-Half * 0.7f, Half * 0.7f), R.FRandRange(-Half * 0.7f, Half * 0.7f), 0.f);
			if (P.Size2D() < 450.f) continue;
			Box(P + FVector(0, 0, 110), FVector(R.FRandRange(90.f, 160.f), R.FRandRange(90.f, 160.f), 110), Def.WallColor, true);
		}
		for (int32 i = 0; i < 6; ++i)
		{
			const float X = -Half + 250.f + i * (Half * 2.f - 500.f) / 5.f;
			AddLight(FVector(X, (i % 2 ? 1 : -1) * (Half - 150.f), 330), (i % 2) ? Light : FLinearColor(0.1f, 0.8f, 1.f), 60000.f, 1600.f);
			Box(FVector(X, (i % 2 ? 1 : -1) * (Half - 90.f), 300), FVector(12, 12, 300), Light, false, true);
		}
		break;
	}
	case 1: // Blood Canal: red channel through the middle, railings
	{
		Box(FVector(0, 0, 4), FVector(Half - 100.f, 330.f, 4), FLinearColor(1.2f, 0.02f, 0.04f), false, true);
		for (int32 i = -3; i <= 3; ++i)
		{
			Box(FVector(i * 480.f, 360.f, 60), FVector(10, 10, 60), Def.WallColor, true);
			Box(FVector(i * 480.f, -360.f, 60), FVector(10, 10, 60), Def.WallColor, true);
		}
		AddLight(FVector(0, 0, 350), Light, 90000.f, 2600.f);
		AddLight(FVector(-1000.f, 0, 300), Light, 50000.f, 1800.f);
		AddLight(FVector(1000.f, 0, 300), Light, 50000.f, 1800.f);
		break;
	}
	case 2: // Cathedral: pillar ring + candles
	{
		for (int32 i = 0; i < 8; ++i)
		{
			const float A = i * 2.f * PI / 8.f;
			const FVector P(FMath::Cos(A) * 1150.f, FMath::Sin(A) * 1150.f, 0.f);
			Pillar(P, 230.f, 900.f, Def.WallColor);
			AddLight(P + FVector(0, 0, 160), Light, 28000.f, 1100.f);
		}
		Pillar(FVector(0, 0, 0), 700.f, 40.f, Def.WallColor);
		AddLight(FVector(0, 0, 500), FLinearColor(1.f, 0.3f, 0.2f), 80000.f, 2400.f);
		break;
	}
	case 3: // Slaughterhouse: lanes and hooks
	{
		Box(FVector(-350, 650, 300), FVector(800, 40, 300), Def.WallColor, true);
		Box(FVector(350, -650, 300), FVector(800, 40, 300), Def.WallColor, true);
		Box(FVector(900, 250, 300), FVector(40, 450, 300), Def.WallColor, true);
		Box(FVector(-900, -250, 300), FVector(40, 450, 300), Def.WallColor, true);
		for (int32 i = 0; i < 10; ++i)
		{
			const FVector P(R.FRandRange(-Half * 0.8f, Half * 0.8f), R.FRandRange(-Half * 0.8f, Half * 0.8f), 520.f);
			Box(P, FVector(5, 5, 110), FLinearColor(0.2f, 0.2f, 0.22f), false);
		}
		AddLight(FVector(-900, 0, 420), Light, 70000.f, 2200.f);
		AddLight(FVector(900, 0, 420), Light, 70000.f, 2200.f);
		break;
	}
	default: // Abyss: floating slabs and a violet glow
	{
		for (int32 i = 0; i < 14; ++i)
		{
			const float A = R.FRandRange(0.f, 2.f * PI);
			const float D = R.FRandRange(Half + 700.f, Half + 2600.f);
			Box(FVector(FMath::Cos(A) * D, FMath::Sin(A) * D, R.FRandRange(-900.f, 400.f)), FVector(R.FRandRange(120.f, 380.f), R.FRandRange(120.f, 380.f), R.FRandRange(60.f, 160.f)), Def.WallColor, false);
		}
		Box(FVector(0, 0, 3), FVector(500, 500, 3), FLinearColor(0.7f, 0.1f, 1.5f), false, true); // sigil
		AddLight(FVector(0, 0, 500), Light, 100000.f, 3000.f);
		break;
	}
	}
}

FVector AScytheArena::GetGatePos() const
{
	return Origin + FVector(Half - 220.f, 0, 100.f);
}

FVector AScytheArena::GetBossSpawn() const
{
	return Origin + FVector(-Half * 0.55f, 0, 220.f);
}

void AScytheArena::SetGateOpen(bool bOpen)
{
	if (AActor* G = Gate.Get())
	{
		G->SetActorHiddenInGame(!bOpen);
	}
}

void AScytheArena::Teardown()
{
	for (TWeakObjectPtr<AActor>& P : Parts)
	{
		if (AActor* A = P.Get()) A->Destroy();
	}
	Parts.Reset();
	Destroy();
}

void AScytheArena::Marker(UWorld* World, const FVector& Loc, float YawDeg, float Length, float Width, float Life, bool bCircle)
{
	if (!World) return;
	UStaticMesh* Mesh = Shape(bCircle ? TEXT("Cylinder") : TEXT("Cube"));
	if (!Mesh) return;

	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator Rot(0.f, YawDeg, 0.f);
	const FVector Center = bCircle ? Loc : Loc + Rot.Vector() * (Length * 0.5f);
	AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FVector(Center.X, Center.Y, Loc.Z + 4.f), Rot, SP);
	if (!A) return;

	UStaticMeshComponent* C = A->GetStaticMeshComponent();
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(Mesh);
	if (bCircle)
	{
		C->SetWorldScale3D(FVector(Length * 2.f / 100.f, Length * 2.f / 100.f, 0.03f));
	}
	else
	{
		C->SetWorldScale3D(FVector(Length / 100.f, Width / 100.f, 0.03f));
	}
	UMaterialInterface* Base = AScytheBloodDrop::GetBloodMaterial();
	if (Base)
	{
		if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, GetTransientPackage()))
		{
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(3.f, 0.05f, 0.05f));
			C->SetMaterial(0, MID);
		}
	}
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(false);
	A->SetLifeSpan(FMath::Max(0.1f, Life));
}
