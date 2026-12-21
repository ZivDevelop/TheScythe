#include "ScytheArena.h"
#include "ScytheStages.h"
#include "ScytheBlood.h"

#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/PointLight.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Math/RandomStream.h"
#include "UObject/Package.h"

AScytheArena::AScytheArena()
{
	PrimaryActorTick.bCanEverTick = true;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

UStaticMesh* AScytheArena::Shape(const TCHAR* Name)
{
	const FString Path = FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name);
	return LoadObject<UStaticMesh>(nullptr, *Path);
}

// Real surfaces (free CC0 Poly Haven textures, see Tools/arena/make_arena_materials.py): every plain colour the stage builders ask for
// is mapped to a world-aligned PBR material, tinted with that colour so each stage keeps its mood.
namespace
{
	int32 GArenaStage = 0;
	FName GSurfOverride = NAME_None;

	FName PickSurface(const FLinearColor& C)
	{
		if (GSurfOverride != NAME_None) return GSurfOverride;
		const float Mx = FMath::Max3(C.R, C.G, C.B);
		const FScytheStageDef& D = ScytheStages::Get(GArenaStage);
		if (C.Equals(D.FloorColor, 0.004f))
		{
			switch (D.Layout) { case 0: return TEXT("asphalt_02"); case 1: return TEXT("dirty_tiles"); case 2: return TEXT("concrete_floor_damaged_01"); default: return TEXT("concrete_floor_worn_001"); }
		}
		if (C.Equals(D.WallColor, 0.004f))
		{
			switch (D.Layout) { case 0: return TEXT("brick_wall_005"); case 1: return TEXT("grey_plaster_02"); default: return TEXT("concrete_floor_worn_001"); }
		}
		if (Mx < 0.045f) return TEXT("rusty_metal_02");
		if (C.R > C.G * 1.25f && C.R > C.B * 1.25f && Mx < 0.4f) return (C.B < C.R * 0.45f) ? FName(TEXT("brown_planks_03")) : FName(TEXT("brick_wall_005"));
		return TEXT("concrete_floor_worn_001");
	}

	float SurfaceTile(const FName& S)
	{
		if (S == TEXT("asphalt_02")) return 260.f;
		if (S == TEXT("brick_wall_005")) return 240.f;
		if (S == TEXT("dirty_tiles")) return 200.f;
		if (S == TEXT("rusty_metal_02")) return 170.f;
		if (S == TEXT("brown_planks_03")) return 120.f;
		return 300.f;
	}
}

UMaterialInstanceDynamic* AScytheArena::ColorMat(const FLinearColor& Color)
{
	const FName Surf = PickSurface(Color);
	static TMap<FName, TObjectPtr<UMaterialInterface>> Cache;
	UMaterialInterface* Base = nullptr;
	if (TObjectPtr<UMaterialInterface>* Hit = Cache.Find(Surf)) Base = *Hit;
	else
	{
		Base = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Arena/Mat/MI_Arena_%s.MI_Arena_%s"), *Surf.ToString(), *Surf.ToString()));
		Cache.Add(Surf, Base);
		if (Base) Base->AddToRoot();
	}
	const bool bPbr = (Base != nullptr);
	if (!Base) Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!Base) return nullptr;
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, GetTransientPackage());
	if (MID)
	{
		MID->SetVectorParameterValue(bPbr ? TEXT("Tint") : TEXT("Color"), Color);
		if (bPbr) MID->SetScalarParameterValue(TEXT("Tile"), SurfaceTile(Surf));
	}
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
	GArenaStage = StageIndex;
	GSurfOverride = NAME_None;
	const FScytheStageDef& Def = ScytheStages::Get(StageIndex);
	A->Half = (Def.Layout == 3) ? 2000.f : 1800.f;

	// Floor + outer walls (walls are invisible on the Abyss stage so it feels open)
	auto Solid = [](AStaticMeshActor* S)
	{
		if (S) S->GetStaticMeshComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
	};
	Solid(A->Box(FVector(0, 0, -50), FVector(A->Half + 400.f, A->Half + 400.f, 50), Def.FloorColor, true));
	const bool bOpen = (Def.Layout == 4 || Def.Layout == 2);
	const bool bAlley = (Def.Layout == 0 || Def.Layout == 1);
	const float WallHalfH = bAlley ? 1000.f : 450.f;
	const float WallMidZ = bAlley ? 950.f : 400.f;
	const FVector WallExt(A->Half + 100.f, 60.f, WallHalfH);
	Solid(A->Box(FVector(0, A->Half + 60.f, WallMidZ), WallExt, Def.WallColor, true, false, bOpen));
	Solid(A->Box(FVector(0, -A->Half - 60.f, WallMidZ), WallExt, Def.WallColor, true, false, bOpen));
	Solid(A->Box(FVector(A->Half + 60.f, 0, WallMidZ), FVector(60.f, A->Half + 100.f, WallHalfH), Def.WallColor, true, false, bOpen));
	Solid(A->Box(FVector(-A->Half - 60.f, 0, WallMidZ), FVector(60.f, A->Half + 100.f, WallHalfH), Def.WallColor, true, false, bOpen));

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
	case 0: // Rain Alley: a designed night alley
	{
		BuildAlley(Def);
		break;
	}
	case 1: // Dead School: moonlit hall of lockers, desks and a scrawled blackboard
	{
		BuildSchool(Def);
		break;
	}
	case 2: // Rooftops: tar roof, parapet, city skyline glowing beyond
	{
		BuildRooftop(Def);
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


// ============================================================ Rain Alley

AStaticMeshActor* AScytheArena::Part(const TCHAR* ShapeName, const FVector& Center, const FVector& HalfExtent, const FRotator& Rot, const FLinearColor& Color, bool bCollide, bool bGlow)
{
	UWorld* W = GetWorld();
	UStaticMesh* Mesh = Shape(ShapeName);
	if (!W || !Mesh) return nullptr;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Origin + Center, Rot, SP);
	if (!A) return nullptr;
	UStaticMeshComponent* C = A->GetStaticMeshComponent();
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(Mesh);
	C->SetWorldScale3D(HalfExtent * 2.0 / 100.0);
	UMaterialInterface* Mat = nullptr;
	if (bGlow)
	{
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
	C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	C->SetCastShadow(bCollide);
	Parts.Add(A);
	return A;
}

UInstancedStaticMeshComponent* AScytheArena::Batch(const TCHAR* ShapeName, const FLinearColor& Color, bool bGlow)
{
	UStaticMesh* Mesh = Shape(ShapeName);
	if (!Mesh) return nullptr;
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(Mesh);
	UMaterialInterface* Mat = nullptr;
	if (bGlow)
	{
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
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(false);
	C->SetupAttachment(RootComponent);
	C->RegisterComponent();
	return C;
}

bool AScytheArena::PlaceProp(const TCHAR* Name, const FVector& FloorPos, const FRotator& Rot, float TargetHeight)
{
	const FName Key(Name);
	UInstancedStaticMeshComponent* C = nullptr;
	if (TObjectPtr<UInstancedStaticMeshComponent>* Hit = PropISM.Find(Key))
	{
		if (!*Hit) return false; // known missing
		C = *Hit;
	}
	if (!C)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Arena/Props/%s/SM_%s.SM_%s"), Name, Name, Name));
		if (!Mesh) { PropISM.Add(Key, nullptr); return false; }
		C = NewObject<UInstancedStaticMeshComponent>(this);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(Mesh);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(true);
		C->SetupAttachment(RootComponent);
		C->RegisterComponent();
		PropISM.Add(Key, C);
	}
	const FBoxSphereBounds B = C->GetStaticMesh()->GetBounds();
	const float Scale = TargetHeight / FMath::Max(B.BoxExtent.Z * 2.f, 1.f);
	// pivot-independent: stand the mesh's lowest point on the floor
	const FVector Base = FVector(B.Origin.X, B.Origin.Y, B.Origin.Z - B.BoxExtent.Z) * Scale;
	const FQuat Q = Rot.Quaternion();
	C->AddInstance(FTransform(Q, FloorPos - Q.RotateVector(Base), FVector(Scale)), false);
	return true;
}

void AScytheArena::Inst(UInstancedStaticMeshComponent* C, const FVector& Center, const FVector& HalfExtent, const FRotator& Rot)
{
	if (!C) return;
	C->AddInstance(FTransform(Rot, Center, HalfExtent * 2.0 / 100.0), false);
}

void AScytheArena::Seg(UInstancedStaticMeshComponent* C, const FVector& A, const FVector& B, float Thick)
{
	if (!C) return;
	const FVector D = B - A;
	const float Len = D.Size();
	if (Len < 1.f) return;
	const FRotator R = FRotationMatrix::MakeFromX(D).Rotator();
	Inst(C, (A + B) * 0.5f, FVector(Len * 0.5f, Thick, Thick), R);
}

// A vertical neon blade sign sticking out of a wall: dark backing, glowing "stroke" bars on both faces, pooled light.
void AScytheArena::NeonBlade(const FVector& Base, float Dir, const FLinearColor& Color, int32 Seed)
{
	FRandomStream R(Seed);
	const float H = R.FRandRange(520.f, 760.f);
	// Dir = +1: wall at +Y (blade grows toward -Y); Dir = -1: wall at -Y
	const float Out = 170.f;
	Part(TEXT("Cube"), Base + FVector(0, -Dir * Out * 0.5f, H * 0.5f), FVector(14.f, Out * 0.5f, H * 0.5f), FRotator::ZeroRotator, FLinearColor(0.012f, 0.012f, 0.016f), false);
	Part(TEXT("Cube"), Base + FVector(0, -Dir * Out, H * 0.5f), FVector(10.f, 10.f, H * 0.5f + 6.f), FRotator::ZeroRotator, Color * 2.5f, false, true);
	float Z = 40.f;
	while (Z < H - 60.f)
	{
		const float Seg = R.FRandRange(50.f, 130.f);
		const float Off = R.FRandRange(-34.f, 34.f) * 0.5f;
		const float Wd = R.FRandRange(24.f, 52.f);
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			Part(TEXT("Cube"), Base + FVector(Side * 17.f, -Dir * (Out * 0.5f + Off), Z + Seg * 0.5f), FVector(4.f, Wd, Seg * 0.5f), FRotator::ZeroRotator, Color * 3.5f, false, true);
		}
		if (R.FRand() < 0.5f)
		{
			Part(TEXT("Cube"), Base + FVector(0, -Dir * (Out * 0.5f), Z + Seg), FVector(18.f, Wd + 22.f, 4.f), FRotator::ZeroRotator, Color * 3.5f, false, true);
		}
		Z += Seg + R.FRandRange(26.f, 70.f);
	}
	AddLight(Base + FVector(0, -Dir * (Out + 80.f), H * 0.55f), Color, 42000.f, 1500.f);
}

void AScytheArena::BuildAlley(const FScytheStageDef& Def)
{
	FRandomStream R(8812);
	const float Hf = Half;
	const FLinearColor Brick(0.085f, 0.04f, 0.045f);
	const FLinearColor BrickLight(0.12f, 0.06f, 0.06f);
	const FLinearColor Concrete(0.07f, 0.075f, 0.09f);
	const FLinearColor Metal(0.025f, 0.028f, 0.035f);
	const FLinearColor Magenta(1.f, 0.08f, 0.55f), Cyan(0.05f, 0.85f, 1.f), Red(1.f, 0.06f, 0.1f), Amber(1.f, 0.55f, 0.12f);

	// ---------- ground dressing: sidewalks, lane marks, puddles, grates
	UInstancedStaticMeshComponent* Curb = Batch(TEXT("Cube"), Concrete, false);
	// floor marks are flat-coloured (no texture) and rounded (cylinders read as stains, cubes as slabs); every layer sits at its own height so far-away tops never z-fight
	GSurfOverride = TEXT("flat");
	UInstancedStaticMeshComponent* Marks = Batch(TEXT("Cube"), FLinearColor(0.34f, 0.26f, 0.06f), false);
	UInstancedStaticMeshComponent* Grime = Batch(TEXT("Cylinder"), FLinearColor(0.02f, 0.02f, 0.026f), false);
	GSurfOverride = NAME_None;
	for (int32 s = -1; s <= 1; s += 2)
	{
		Inst(Curb, FVector(0, s * (Hf - 150.f), 9.f), FVector(Hf, 150.f, 9.f));
		Inst(Curb, FVector(0, s * (Hf - 296.f), 5.f), FVector(Hf, 6.f, 5.f));
	}
	for (int32 i = -8; i <= 8; ++i) Inst(Marks, FVector(i * 210.f, 0, 1.5f), FVector(70.f, 7.f, 0.5f));
	for (int32 i = 0; i < 16; ++i)
	{
		// each stain is a cluster of three overlapping ellipses, so the outline is irregular instead of a rectangle
		const FVector C(R.FRandRange(-Hf, Hf) * 0.95f, R.FRandRange(-Hf, Hf) * 0.95f, 0.5f);
		for (int32 k = 0; k < 3; ++k)
			Inst(Grime, C + FVector(R.FRandRange(-90.f, 90.f), R.FRandRange(-70.f, 70.f), 0.f), FVector(R.FRandRange(50.f, 150.f), R.FRandRange(35.f, 100.f), 0.5f), FRotator(0.f, R.FRandRange(0.f, 180.f), 0.f));
	}
	// puddles: dark teal sheen that catches the neon
	GSurfOverride = TEXT("flat"); // plain dark water (the glow material showed as a grey checker on these flat ellipses)
	UInstancedStaticMeshComponent* Pud = Batch(TEXT("Cylinder"), FLinearColor(0.012f, 0.04f, 0.06f), false);
	GSurfOverride = NAME_None;
	for (int32 i = 0; i < 12; ++i)
	{
		const FVector C(R.FRandRange(-Hf, Hf) * 0.8f, R.FRandRange(-Hf, Hf) * 0.8f, 2.5f);
		for (int32 k = 0; k < 2; ++k)
			Inst(Pud, C + FVector(R.FRandRange(-70.f, 70.f), R.FRandRange(-50.f, 50.f), k * 0.7f), FVector(R.FRandRange(70.f, 190.f), R.FRandRange(45.f, 120.f), 0.5f), FRotator(0.f, R.FRandRange(0.f, 180.f), 0.f));
	}
	// neon reflections smeared across the wet road
	Part(TEXT("Cylinder"), FVector(-600.f, Hf - 420.f, 3.5f), FVector(34.f, 380.f, 0.5f), FRotator::ZeroRotator, Magenta * 0.55f, false, true);
	Part(TEXT("Cylinder"), FVector(520.f, -Hf + 420.f, 3.5f), FVector(30.f, 340.f, 0.5f), FRotator::ZeroRotator, Cyan * 0.5f, false, true);
	Part(TEXT("Cylinder"), FVector(-Hf + 380.f, 120.f, 3.5f), FVector(300.f, 40.f, 0.5f), FRotator::ZeroRotator, Red * 0.55f, false, true);

	// ---------- the two tall brick buildings
	UInstancedStaticMeshComponent* WinDark = Batch(TEXT("Cube"), FLinearColor(0.012f, 0.02f, 0.035f), false);
	UInstancedStaticMeshComponent* WinWarm = Batch(TEXT("Cube"), Amber * 0.85f, true);
	UInstancedStaticMeshComponent* WinCool = Batch(TEXT("Cube"), FLinearColor(0.15f, 0.55f, 1.f) * 0.9f, true);
	UInstancedStaticMeshComponent* Sill = Batch(TEXT("Cube"), Concrete * 1.4f, false);
	UInstancedStaticMeshComponent* Pilaster = Batch(TEXT("Cube"), BrickLight, false);
	UInstancedStaticMeshComponent* Mortar = Batch(TEXT("Cube"), FLinearColor(0.03f, 0.02f, 0.025f), false);
	UInstancedStaticMeshComponent* Pipes = Batch(TEXT("Cylinder"), Metal * 1.6f, false);
	UInstancedStaticMeshComponent* Cables = Batch(TEXT("Cube"), FLinearColor(0.006f, 0.006f, 0.008f), false);
	for (int32 s = -1; s <= 1; s += 2)
	{
		const float Wy = s * Hf;
		// base course and cornice
		Inst(Sill, FVector(0, Wy - s * 12.f, 150.f), FVector(Hf, 12.f, 150.f));
		Inst(Sill, FVector(0, Wy - s * 30.f, 1830.f), FVector(Hf, 30.f, 36.f));
		Inst(Sill, FVector(0, Wy - s * 18.f, 330.f), FVector(Hf, 18.f, 8.f));
		// mortar courses to read as brick
		for (float Z = 380.f; Z < 1800.f; Z += 62.f) Inst(Mortar, FVector(0, Wy - s * 2.5f, Z), FVector(Hf, 2.5f, 1.4f));
		// pilasters
		for (int32 i = -3; i <= 3; ++i) Inst(Pilaster, FVector(i * 560.f + 120.f, Wy - s * 18.f, 1000.f), FVector(48.f, 18.f, 900.f));
		// windows (some lit, some boarded, some missing where doors and signs go)
		for (int32 col = 0; col < 13; ++col)
		{
			const float X = -Hf + 170.f + col * ((Hf * 2.f - 340.f) / 12.f);
			for (int32 row = 0; row < 5; ++row)
			{
				const float Z = 520.f + row * 260.f;
				if (R.FRand() < 0.1f) continue;
				const float Roll = R.FRand();
				UInstancedStaticMeshComponent* Pick = Roll < 0.2f ? WinWarm : (Roll < 0.28f ? WinCool : WinDark);
				Inst(Pick, FVector(X, Wy - s * 7.f, Z), FVector(54.f, 7.f, 76.f));
				Inst(Sill, FVector(X, Wy - s * 16.f, Z - 84.f), FVector(70.f, 16.f, 6.f));
				if (Roll < 0.2f) Inst(WinDark, FVector(X, Wy - s * 9.f, Z + 30.f), FVector(54.f, 8.f, 8.f)); // blinds
			}
		}
		// drainpipes and a fat horizontal run
		for (int32 i = 0; i < 6; ++i)
		{
			const float X = -Hf + 300.f + i * 640.f + R.FRandRange(-80.f, 80.f);
			Inst(Pipes, FVector(X, Wy - s * 26.f, 950.f), FVector(11.f, 11.f, 960.f));
			Inst(Pipes, FVector(X, Wy - s * 26.f, 420.f + R.FRandRange(0.f, 900.f)), FVector(16.f, 16.f, 6.f));
		}
		Inst(Pipes, FVector(0, Wy - s * 40.f, 1180.f), FVector(15.f, 15.f, Hf), FRotator(0.f, 0.f, 90.f)); // horizontal along X
		Inst(Pipes, FVector(0, Wy - s * 58.f, 1215.f), FVector(8.f, 8.f, Hf), FRotator(0.f, 0.f, 90.f));
	}
	// AC units and vents high on the walls
	for (int32 i = 0; i < 7; ++i)
	{
		const int32 s = (i % 2) ? 1 : -1;
		const float X = -1500.f + i * 500.f + R.FRandRange(-60.f, 60.f);
		Part(TEXT("Cube"), FVector(X, s * (Hf - 60.f), 1180.f), FVector(70.f, 55.f, 42.f), FRotator::ZeroRotator, Concrete * 1.2f, false);
		Part(TEXT("Cylinder"), FVector(X, s * (Hf - 118.f), 1180.f), FVector(32.f, 32.f, 6.f), FRotator(90.f, 0.f, 0.f), Metal, false);
	}
	// fire escapes
	UInstancedStaticMeshComponent* Iron = Batch(TEXT("Cube"), Metal * 2.2f, false);
	for (int32 k = 0; k < 2; ++k)
	{
		const int32 s = k == 0 ? 1 : -1;
		const float Cx = k == 0 ? 760.f : -980.f;
		const float Y0 = s * (Hf - 90.f);
		const float Zs[3] = { 560.f, 1000.f, 1440.f };
		for (int32 i = 0; i < 3; ++i)
		{
			Inst(Iron, FVector(Cx, Y0, Zs[i]), FVector(190.f, 90.f, 5.f));
			Inst(Iron, FVector(Cx, Y0 - s * 88.f, Zs[i] + 46.f), FVector(190.f, 3.f, 3.f));
			for (int32 p = -3; p <= 3; ++p) Inst(Iron, FVector(Cx + p * 62.f, Y0 - s * 88.f, Zs[i] + 24.f), FVector(3.f, 3.f, 24.f));
			if (i < 2)
			{
				const float Xa = (i % 2) ? Cx - 150.f : Cx + 150.f;
				const float Xb = (i % 2) ? Cx + 150.f : Cx - 150.f;
				Seg(Iron, FVector(Xa, Y0 - s * 40.f, Zs[i] + 5.f), FVector(Xb, Y0 - s * 40.f, Zs[i + 1] + 5.f), 4.f);
				Seg(Iron, FVector(Xa, Y0 - s * 86.f, Zs[i] + 5.f), FVector(Xb, Y0 - s * 86.f, Zs[i + 1] + 5.f), 3.f);
				for (int32 st = 1; st < 9; ++st)
				{
					const float T = st / 9.f;
					Inst(Iron, FVector(FMath::Lerp(Xa, Xb, T), Y0 - s * 63.f, FMath::Lerp(Zs[i], Zs[i + 1], T) + 6.f), FVector(4.f, 26.f, 3.f));
				}
			}
		}
	}
	// overhead wires
	for (int32 i = 0; i < 7; ++i)
	{
		const float X = -1500.f + i * 500.f + R.FRandRange(-90.f, 90.f);
		const float Z0 = R.FRandRange(1480.f, 1720.f), Zs = Z0 - R.FRandRange(60.f, 140.f);
		const float Y1 = R.FRandRange(-120.f, 120.f);
		Seg(Cables, FVector(X, -Hf, Z0), FVector(X + 40.f, Y1, Zs), 3.f);
		Seg(Cables, FVector(X + 40.f, Y1, Zs), FVector(X, Hf, Z0), 3.f);
	}
	// string of warm bulbs across the alley
	{
		UInstancedStaticMeshComponent* Bulb = Batch(TEXT("Sphere"), Amber * 3.f, true);
		const float X = 150.f;
		for (int32 i = 0; i <= 18; ++i)
		{
			const float T = i / 18.f;
			const float Y = FMath::Lerp(-Hf, Hf, T);
			const float Z = 1320.f - 230.f * FMath::Sin(T * PI);
			if (i > 0) Seg(Cables, FVector(X, FMath::Lerp(-Hf, Hf, (i - 1) / 18.f), 1320.f - 230.f * FMath::Sin((i - 1) / 18.f * PI)), FVector(X, Y, Z), 2.5f);
			if (i % 2 == 1) Inst(Bulb, FVector(X, Y, Z - 14.f), FVector(8.f, 8.f, 8.f));
		}
		AddLight(FVector(X, -700.f, 1200.f), Amber, 26000.f, 1300.f);
		AddLight(FVector(X, 700.f, 1200.f), Amber, 26000.f, 1300.f);
	}

	// ---------- the dead-end: heavy steel shutter with hazard stripes (the boss gate stands in front of it)
	Part(TEXT("Cube"), FVector(Hf - 14.f, 0, 340.f), FVector(14.f, 520.f, 340.f), FRotator::ZeroRotator, Metal * 2.f, false);
	for (int32 i = 0; i < 12; ++i) Part(TEXT("Cube"), FVector(Hf - 30.f, 0, 40.f + i * 56.f), FVector(6.f, 520.f, 3.f), FRotator::ZeroRotator, Metal * 0.7f, false);
	for (int32 i = -9; i <= 9; ++i)
	{
		Part(TEXT("Cube"), FVector(Hf - 32.f, i * 56.f, 700.f), FVector(5.f, 14.f, 38.f), FRotator(0.f, 0.f, 28.f), (i % 2) ? FLinearColor(0.5f, 0.38f, 0.02f) : FLinearColor(0.012f, 0.012f, 0.012f), false);
	}
	Part(TEXT("Cube"), FVector(Hf - 30.f, 0, 760.f), FVector(8.f, 540.f, 6.f), FRotator::ZeroRotator, Amber, false, true);
	// west end: lower brick wall with a broken neon bar sign
	Part(TEXT("Cube"), FVector(-Hf + 20.f, 0, 1000.f), FVector(10.f, Hf, 1000.f), FRotator::ZeroRotator, Brick, false);
	for (float Z = 380.f; Z < 1800.f; Z += 62.f) Part(TEXT("Cube"), FVector(-Hf + 26.f, 0, Z), FVector(2.f, Hf, 1.4f), FRotator::ZeroRotator, FLinearColor(0.03f, 0.02f, 0.025f), false);
	Part(TEXT("Cube"), FVector(-Hf + 30.f, 0, 690.f), FVector(8.f, 330.f, 130.f), FRotator::ZeroRotator, FLinearColor(0.01f, 0.01f, 0.014f), false);
	for (int32 i = 0; i < 4; ++i)
	{
		const float Zc = 690.f + (i == 0 ? 130.f : (i == 1 ? -130.f : 0.f));
		if (i < 2) Part(TEXT("Cube"), FVector(-Hf + 38.f, 0, Zc), FVector(5.f, 330.f, 6.f), FRotator::ZeroRotator, Red * 3.f, false, true);
		else Part(TEXT("Cube"), FVector(-Hf + 38.f, (i == 2 ? 330.f : -330.f), 690.f), FVector(5.f, 6.f, 130.f), FRotator::ZeroRotator, Red * 3.f, false, true);
	}
	for (int32 i = -5; i <= 5; ++i)
	{
		if (R.FRand() < 0.18f) continue;
		Part(TEXT("Cube"), FVector(-Hf + 40.f, i * 52.f, 690.f), FVector(4.f, 14.f, R.FRandRange(34.f, 92.f)), FRotator::ZeroRotator, Red * 3.2f, false, true);
	}
	AddLight(FVector(-Hf + 260.f, 0, 640.f), Red, 52000.f, 1800.f);

	// ---------- neon blades on the long walls
	NeonBlade(FVector(-1230.f, Hf - 6.f, 500.f), 1.f, Magenta, 11);
	NeonBlade(FVector(80.f, Hf - 6.f, 560.f), 1.f, Cyan, 23);
	NeonBlade(FVector(1250.f, Hf - 6.f, 480.f), 1.f, Red, 37);
	NeonBlade(FVector(-880.f, -Hf + 6.f, 520.f), -1.f, Cyan, 41);
	NeonBlade(FVector(520.f, -Hf + 6.f, 500.f), -1.f, Magenta, 53);
	NeonBlade(FVector(1380.f, -Hf + 6.f, 560.f), -1.f, Amber, 67);

	// ---------- doors with awnings at street level
	for (int32 i = 0; i < 4; ++i)
	{
		const int32 s = (i % 2) ? 1 : -1;
		const float X = (i < 2 ? -420.f : 940.f) + (i % 2) * 70.f;
		Part(TEXT("Cube"), FVector(X, s * (Hf - 14.f), 120.f), FVector(60.f, 14.f, 120.f), FRotator::ZeroRotator, FLinearColor(0.018f, 0.02f, 0.026f), false);
		Part(TEXT("Cube"), FVector(X + 28.f, s * (Hf - 20.f), 130.f), FVector(4.f, 6.f, 60.f), FRotator::ZeroRotator, Amber * 0.7f, false, true);
		Part(TEXT("Cube"), FVector(X, s * (Hf - 70.f), 282.f), FVector(96.f, 70.f, 5.f), FRotator(0.f, 0.f, -s * 14.f), (i % 2) ? FLinearColor(0.2f, 0.02f, 0.05f) : FLinearColor(0.04f, 0.08f, 0.1f), false);
	}

	// ---------- props: cover for the fight, kept out of the middle
	auto Dumpster = [&](const FVector& P, float Yaw, const FLinearColor& Col)
	{
		Part(TEXT("Cube"), P + FVector(0, 0, 66.f), FVector(125.f, 66.f, 66.f), FRotator(0.f, Yaw, 0.f), Col, true);
		Part(TEXT("Cube"), P + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(-8.f, 0, 138.f)), FVector(130.f, 70.f, 6.f), FRotator(7.f, Yaw, 0.f), Col * 0.55f, false);
		Part(TEXT("Cube"), P + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(0, 0, 14.f)), FVector(120.f, 60.f, 10.f), FRotator(0.f, Yaw, 0.f), Metal, false);
	};
	Dumpster(FVector(-1300.f, Hf - 420.f, 0.f), 0.f, FLinearColor(0.03f, 0.10f, 0.06f));
	Dumpster(FVector(1020.f, -Hf + 420.f, 0.f), 14.f, FLinearColor(0.05f, 0.07f, 0.12f));
	auto Crates = [&](const FVector& P, float Yaw)
	{
		const FLinearColor Wood(0.2f, 0.11f, 0.055f);
		AStaticMeshActor* C1 = Part(TEXT("Cube"), P + FVector(0, 0, 55.f), FVector(60.f, 60.f, 55.f), FRotator(0.f, Yaw, 0.f), Wood, true);
		AStaticMeshActor* C2 = Part(TEXT("Cube"), P + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(95.f, 12.f, 45.f)), FVector(48.f, 48.f, 45.f), FRotator(0.f, Yaw + 18.f, 0.f), Wood * 0.8f, true);
		AStaticMeshActor* C3 = Part(TEXT("Cube"), P + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(14.f, -6.f, 150.f)), FVector(50.f, 50.f, 45.f), FRotator(0.f, Yaw + 36.f, 0.f), Wood * 1.1f, true);
		// the blocks stay as invisible collision; real crates show instead
		if (PlaceProp(TEXT("wooden_crate_01"), P, FRotator(0.f, Yaw, 0.f), 70.f))
		{
			PlaceProp(TEXT("wooden_crate_01"), P + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(95.f, 12.f, 0.f)), FRotator(0.f, Yaw + 18.f, 0.f), 56.f);
			PlaceProp(TEXT("wooden_crate_01"), P + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(14.f, -6.f, 70.f)), FRotator(0.f, Yaw + 36.f, 0.f), 56.f);
			for (AStaticMeshActor* H : { C1, C2, C3 }) if (H) H->SetActorHiddenInGame(true);
		}
	};
	Crates(FVector(-1450.f, -Hf + 400.f, 0.f), 8.f);
	Crates(FVector(1440.f, Hf - 380.f, 0.f), -20.f);
	// barrels, one burning
	auto Barrel = [&](const FVector& P, const FLinearColor& Col, bool bFire)
	{
		AStaticMeshActor* Body = Part(TEXT("Cylinder"), P + FVector(0, 0, 48.f), FVector(32.f, 32.f, 48.f), FRotator::ZeroRotator, Col, true);
		AStaticMeshActor* Rim = Part(TEXT("Cylinder"), P + FVector(0, 0, 70.f), FVector(33.5f, 33.5f, 4.f), FRotator::ZeroRotator, Metal * 2.f, false);
		if (PlaceProp(TEXT("Barrel_01"), P, FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), 96.f))
		{
			if (Body) Body->SetActorHiddenInGame(true);
			if (Rim) Rim->SetActorHiddenInGame(true);
		}
		if (bFire)
		{
			Part(TEXT("Cylinder"), P + FVector(0, 0, 99.f), FVector(26.f, 26.f, 5.f), FRotator::ZeroRotator, Amber * 4.f, false, true);
			Part(TEXT("Cone"), P + FVector(0, 0, 135.f), FVector(20.f, 20.f, 32.f), FRotator::ZeroRotator, FLinearColor(1.f, 0.3f, 0.04f) * 3.f, false, true);
			AddLight(P + FVector(0, 0, 150.f), FLinearColor(1.f, 0.4f, 0.1f), 30000.f, 900.f);
		}
	};
	Barrel(FVector(-620.f, Hf - 360.f, 0.f), FLinearColor(0.1f, 0.03f, 0.02f), true);
	Barrel(FVector(-560.f, Hf - 300.f, 0.f), FLinearColor(0.04f, 0.05f, 0.09f), false);
	Barrel(FVector(1700.f, -Hf + 360.f, 0.f), FLinearColor(0.1f, 0.03f, 0.02f), false);
	// real props along the kerbs: rubbish, boxes, crates, spare barrels, road barriers and utility boxes
	{
		FRandomStream P(3141);
		auto Kerb = [&](float Inset) { return (P.FRand() < 0.5f ? 1.f : -1.f) * (Hf - Inset); };
		for (int32 i = 0; i < 14; ++i) PlaceProp(TEXT("trashbag"), FVector(P.FRandRange(-Hf + 260.f, Hf - 260.f), Kerb(P.FRandRange(130.f, 280.f)), 0.f), FRotator(0.f, P.FRandRange(0.f, 360.f), 0.f), P.FRandRange(42.f, 62.f));
		for (int32 i = 0; i < 9; ++i) PlaceProp(TEXT("cardboard_box_01"), FVector(P.FRandRange(-Hf + 260.f, Hf - 260.f), Kerb(P.FRandRange(120.f, 270.f)), 0.f), FRotator(0.f, P.FRandRange(0.f, 360.f), 0.f), P.FRandRange(38.f, 70.f));
		for (int32 i = 0; i < 6; ++i) PlaceProp(TEXT("plastic_crate_01"), FVector(P.FRandRange(-Hf + 260.f, Hf - 260.f), Kerb(P.FRandRange(120.f, 260.f)), 0.f), FRotator(0.f, P.FRandRange(0.f, 360.f), 0.f), 42.f);
		for (int32 i = 0; i < 4; ++i) PlaceProp(TEXT("Barrel_01"), FVector(P.FRandRange(-Hf + 300.f, Hf - 300.f), Kerb(P.FRandRange(120.f, 230.f)), 0.f), FRotator(0.f, P.FRandRange(0.f, 360.f), 0.f), 96.f);
		for (int32 i = 0; i < 4; ++i) PlaceProp(TEXT("utility_box_01"), FVector(-Hf + 500.f + i * 880.f + P.FRandRange(-60.f, 60.f), ((i % 2) ? 1.f : -1.f) * (Hf - 64.f), 0.f), FRotator(0.f, ((i % 2) ? 90.f : -90.f), 0.f), 130.f);
		PlaceProp(TEXT("concrete_road_barrier"), FVector(Hf - 190.f, -420.f, 0.f), FRotator(0.f, 90.f, 0.f), 92.f);
		PlaceProp(TEXT("concrete_road_barrier"), FVector(Hf - 190.f, 520.f, 0.f), FRotator(0.f, 84.f, 0.f), 92.f);
		PlaceProp(TEXT("concrete_road_barrier"), FVector(-Hf + 190.f, -300.f, 0.f), FRotator(0.f, 96.f, 0.f), 92.f);
		PlaceProp(TEXT("portable_generator"), FVector(1320.f, -Hf + 250.f, 0.f), FRotator(0.f, 20.f, 0.f), 80.f);
	}
	// wrecked car as solid cover on the east side
	{
		const FVector P(1050.f, 1050.f, 0.f);
		const float Yaw = 24.f;
		const FRotator Rt(0.f, Yaw, 0.f);
		const FLinearColor Body(0.06f, 0.015f, 0.03f);
		Part(TEXT("Cube"), P + FVector(0, 0, 58.f), FVector(215.f, 88.f, 38.f), Rt, Body, true);
		Part(TEXT("Cube"), P + Rt.RotateVector(FVector(-20.f, 0, 112.f)), FVector(115.f, 78.f, 28.f), Rt, Body * 1.2f, true);
		Part(TEXT("Cube"), P + Rt.RotateVector(FVector(-20.f, 0, 116.f)), FVector(118.f, 80.f, 18.f), Rt, FLinearColor(0.01f, 0.02f, 0.03f), false);
		for (int32 w = 0; w < 4; ++w)
		{
			const float Xw = (w < 2 ? 140.f : -140.f), Yw = (w % 2 ? 84.f : -84.f);
			Part(TEXT("Cylinder"), P + Rt.RotateVector(FVector(Xw, Yw, 32.f)), FVector(32.f, 32.f, 12.f), Rt + FRotator(0.f, 0.f, 90.f), FLinearColor(0.008f, 0.008f, 0.01f), false);
		}
		Part(TEXT("Cube"), P + Rt.RotateVector(FVector(214.f, 56.f, 62.f)), FVector(4.f, 18.f, 10.f), Rt, FLinearColor(1.f, 0.9f, 0.6f) * 2.f, false, true);
		Part(TEXT("Cube"), P + Rt.RotateVector(FVector(214.f, -56.f, 62.f)), FVector(4.f, 18.f, 10.f), Rt, FLinearColor(0.2f, 0.05f, 0.05f), false);
		AddLight(P + Rt.RotateVector(FVector(300.f, 0, 80.f)), FLinearColor(1.f, 0.85f, 0.55f), 14000.f, 700.f);
	}
	// vending machine
	Part(TEXT("Cube"), FVector(-250.f, -Hf + 60.f, 100.f), FVector(48.f, 40.f, 100.f), FRotator::ZeroRotator, FLinearColor(0.02f, 0.03f, 0.05f), true);
	Part(TEXT("Cube"), FVector(-250.f, -Hf + 98.f, 118.f), FVector(36.f, 2.f, 70.f), FRotator::ZeroRotator, FLinearColor(0.5f, 0.95f, 1.f) * 1.4f, false, true);
	AddLight(FVector(-250.f, -Hf + 220.f, 130.f), Cyan, 9000.f, 520.f);
	// street lamps
	for (int32 i = 0; i < 2; ++i)
	{
		const float X = i == 0 ? -900.f : 1250.f;
		const float Y = i == 0 ? -Hf + 330.f : Hf - 330.f;
		const float Dir = i == 0 ? 1.f : -1.f;
		Part(TEXT("Cylinder"), FVector(X, Y, 330.f), FVector(8.f, 8.f, 330.f), FRotator::ZeroRotator, Metal * 2.f, true);
		Part(TEXT("Cube"), FVector(X, Y + Dir * 70.f, 668.f), FVector(8.f, 80.f, 5.f), FRotator::ZeroRotator, Metal * 2.f, false);
		Part(TEXT("Cube"), FVector(X, Y + Dir * 140.f, 660.f), FVector(26.f, 28.f, 7.f), FRotator::ZeroRotator, FLinearColor(1.f, 0.75f, 0.4f) * 4.f, false, true);
		AddLight(FVector(X, Y + Dir * 140.f, 600.f), FLinearColor(1.f, 0.62f, 0.3f), 52000.f, 1900.f);
	}
	// trash bags, cardboard, manholes
	UInstancedStaticMeshComponent* Bags = Batch(TEXT("Sphere"), FLinearColor(0.012f, 0.012f, 0.016f), false);
	for (int32 i = 0; i < 16; ++i)
	{
		const int32 s = (i % 2) ? 1 : -1;
		const float X = R.FRandRange(-Hf + 200.f, Hf - 300.f);
		Inst(Bags, FVector(X, s * (Hf - R.FRandRange(60.f, 200.f)), 28.f), FVector(R.FRandRange(26.f, 44.f), R.FRandRange(26.f, 40.f), R.FRandRange(22.f, 34.f)), FRotator(0.f, R.FRandRange(0.f, 180.f), 0.f));
	}
	UInstancedStaticMeshComponent* Boxes = Batch(TEXT("Cube"), FLinearColor(0.14f, 0.09f, 0.05f), false);
	for (int32 i = 0; i < 9; ++i)
	{
		const int32 s = (i % 2) ? 1 : -1;
		Inst(Boxes, FVector(R.FRandRange(-Hf + 300.f, Hf - 300.f), s * (Hf - R.FRandRange(60.f, 150.f)), 25.f), FVector(R.FRandRange(28.f, 50.f), R.FRandRange(24.f, 40.f), R.FRandRange(18.f, 32.f)), FRotator(0.f, R.FRandRange(0.f, 180.f), 0.f));
	}
	Part(TEXT("Cylinder"), FVector(300.f, -200.f, 2.f), FVector(58.f, 58.f, 1.5f), FRotator::ZeroRotator, Metal * 1.6f, false);
	Part(TEXT("Cylinder"), FVector(-700.f, 240.f, 2.f), FVector(58.f, 58.f, 1.5f), FRotator::ZeroRotator, Metal * 1.6f, false);

	// ---------- night sky: a black lid so the open top reads as a dark rainy night, not a blue backdrop
	Part(TEXT("Cube"), FVector(0, 0, 2300.f), FVector(Hf + 900.f, Hf + 900.f, 40.f), FRotator::ZeroRotator, FLinearColor(0.004f, 0.005f, 0.012f), false);
	// moon-ish glow smeared behind cloud: faint cold slab high up
	Part(TEXT("Cube"), FVector(-300.f, 200.f, 2240.f), FVector(700.f, 500.f, 4.f), FRotator::ZeroRotator, FLinearColor(0.05f, 0.08f, 0.2f) * 0.8f, false, true);

	// ---------- overhead fill so the fight space itself reads: cold + warm pools
	AddLight(FVector(-100.f, 0.f, 900.f), FLinearColor(0.35f, 0.5f, 1.f), 26000.f, 2400.f);
	AddLight(FVector(900.f, -300.f, 800.f), FLinearColor(1.f, 0.45f, 0.35f), 18000.f, 1800.f);
	SetupRain();
}

// Outdoor areas only: a light curtain of thin streaks around the camera. Faint on purpose; it must never hide a fighter.
void AScytheArena::SetupRain()
{
	RainISM = Batch(TEXT("Cube"), FLinearColor(0.6f, 0.7f, 0.9f), false);
	if (!RainISM) return;
	RainISM->SetCastShadow(false);
	// translucent unlit streaks: they do not write depth or normals, so the ink pass leaves them alone
	if (UMaterialInterface* RainMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Rain.M_Rain"))) RainISM->SetMaterial(0, RainMat);
	else { RainISM->SetVisibility(false); RainISM = nullptr; return; }
	FRandomStream R(777);
	RainPos.Reset();
	for (int32 i = 0; i < 180; ++i)
	{
		const FVector P = Origin + FVector(R.FRandRange(-1200.f, 1200.f), R.FRandRange(-1200.f, 1200.f), R.FRandRange(0.f, 1500.f));
		RainPos.Add(P);
		Inst(RainISM, P, FVector(0.6f, 0.6f, 45.f));
	}
}

void AScytheArena::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!RainISM || RainPos.Num() == 0) return;
	UWorld* W = GetWorld();
	FVector Ref = Origin;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(W, 0))
	{
		if (PC->PlayerCameraManager) Ref = PC->PlayerCameraManager->GetCameraLocation();
	}
	TArray<FTransform> T;
	T.SetNum(RainPos.Num());
	const FRotator Slant(8.f, 0.f, 0.f);
	for (int32 i = 0; i < RainPos.Num(); ++i)
	{
		FVector& P = RainPos[i];
		P.Z -= 2300.f * Dt;
		P.X -= 190.f * Dt;
		if (P.Z < 0.f || FMath::Abs(P.X - Ref.X) > 1300.f || FMath::Abs(P.Y - Ref.Y) > 1300.f)
		{
			P = FVector(Ref.X + FMath::FRandRange(-1200.f, 1200.f), Ref.Y + FMath::FRandRange(-1200.f, 1200.f), FMath::FRandRange(900.f, 1500.f));
		}
		// streaks close to the lens read as fat dark rods: hide them inside 6 m of the camera
		const bool bNear = FVector::DistSquared(P, Ref) < 600.f * 600.f;
		T[i] = FTransform(Slant, P, bNear ? FVector(0.f) : FVector(0.012f, 0.012f, 0.9f));
	}
	RainISM->BatchUpdateInstancesTransforms(0, T, true, true, true);
}


// ============================================================ ground destruction

void AScytheArena::Rubble(UWorld* World, const FVector& FloorLoc, int32 Count, float Radius, float Power)
{
	if (!World) return;
	UStaticMesh* Cube = Shape(TEXT("Cube"));
	UStaticMesh* Cone = Shape(TEXT("Cone"));
	if (!Cube) return;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto Tint = [](float K) { return ColorMat(FLinearColor(0.045f * K, 0.045f * K, 0.055f * K)); };

	// torn slabs standing up around the impact, leaning outward like broken pavement
	const int32 Slabs = FMath::Clamp(Count / 2, 4, 9);
	for (int32 i = 0; i < Slabs; ++i)
	{
		const float Yaw = (360.f / Slabs) * i + FMath::FRandRange(-12.f, 12.f);
		const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
		const float W = FMath::FRandRange(55.f, 95.f), H = FMath::FRandRange(70.f, 140.f);
		AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FloorLoc + Dir * Radius * FMath::FRandRange(0.55f, 0.85f) + FVector(0, 0, H * 0.4f), FRotator(FMath::FRandRange(-38.f, -22.f), Yaw, FMath::FRandRange(-10.f, 10.f)), SP);
		if (!A) continue;
		UStaticMeshComponent* C = A->GetStaticMeshComponent();
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(Cube);
		C->SetWorldScale3D(FVector(0.16f, W / 100.f, H / 100.f));
		if (UMaterialInstanceDynamic* M = Tint(FMath::FRandRange(0.8f, 1.5f))) C->SetMaterial(0, M);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		A->SetLifeSpan(FMath::FRandRange(1.6f, 2.4f));
	}
	// flying chunks (real physics)
	for (int32 i = 0; i < Count; ++i)
	{
		const float Yaw = FMath::FRandRange(0.f, 360.f);
		const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
		const float S = FMath::FRandRange(10.f, 30.f);
		const bool bCone = Cone && FMath::FRand() < 0.35f;
		AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FloorLoc + Dir * FMath::FRandRange(0.f, Radius * 0.6f) + FVector(0, 0, 20.f), FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0.f), SP);
		if (!A) continue;
		UStaticMeshComponent* C = A->GetStaticMeshComponent();
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(bCone ? Cone : Cube);
		C->SetWorldScale3D(FVector(S, S * FMath::FRandRange(0.6f, 1.2f), S * FMath::FRandRange(0.5f, 1.1f)) / 100.f);
		if (UMaterialInstanceDynamic* M = Tint(FMath::FRandRange(0.7f, 1.6f))) C->SetMaterial(0, M);
		C->SetCollisionProfileName(TEXT("PhysicsActor"));
		C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		C->SetSimulatePhysics(true);
		C->SetCastShadow(false);
		C->AddImpulse(Dir * Power * FMath::FRandRange(0.4f, 1.f) * 60.f + FVector(0, 0, Power * FMath::FRandRange(0.8f, 1.6f) * 60.f), NAME_None, true);
		C->AddAngularImpulseInDegrees(FVector(FMath::FRandRange(-400.f, 400.f), FMath::FRandRange(-400.f, 400.f), FMath::FRandRange(-400.f, 400.f)), NAME_None, true);
		A->SetLifeSpan(FMath::FRandRange(1.5f, 2.4f));
	}
}

void AScytheArena::Crack(UWorld* World, const FVector& FloorLoc, float Radius, float Life)
{
	if (!World) return;
	UStaticMesh* Cube = Shape(TEXT("Cube"));
	if (!Cube) return;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const int32 N = 11;
	for (int32 i = 0; i < N; ++i)
	{
		const float Yaw = (360.f / N) * i + FMath::FRandRange(-14.f, 14.f);
		const float Len = Radius * FMath::FRandRange(0.7f, 1.35f);
		const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
		// a main crack with one forked branch
		for (int32 k = 0; k < 2; ++k)
		{
			const float L2 = k == 0 ? Len : Len * 0.45f;
			const float Off = k == 0 ? 0.f : Len * 0.35f;
			const float Yw = k == 0 ? Yaw : Yaw + (i % 2 ? 38.f : -38.f);
			const FVector C0 = FloorLoc + Dir * (Off + (k == 0 ? L2 * 0.5f : 0.f)) + FRotator(0.f, Yw, 0.f).Vector() * (k == 0 ? 0.f : L2 * 0.5f) + FVector(0, 0, 3.f);
			AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), C0, FRotator(0.f, Yw, 0.f), SP);
			if (!A) continue;
			UStaticMeshComponent* C = A->GetStaticMeshComponent();
			C->SetMobility(EComponentMobility::Movable);
			C->SetStaticMesh(Cube);
			C->SetWorldScale3D(FVector(L2 / 100.f, (k == 0 ? 7.f : 4.5f) / 100.f, 0.03f));
			if (UMaterialInstanceDynamic* M = ColorMat(FLinearColor(0.004f, 0.004f, 0.006f))) C->SetMaterial(0, M);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(false);
			A->SetLifeSpan(Life);
		}
	}
	// glowing core
	if (UMaterialInterface* Base = AScytheBloodDrop::GetBloodMaterial())
	{
		AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FloorLoc + FVector(0, 0, 4.f), FRotator::ZeroRotator, SP);
		if (A)
		{
			UStaticMeshComponent* C = A->GetStaticMeshComponent();
			C->SetMobility(EComponentMobility::Movable);
			C->SetStaticMesh(Shape(TEXT("Cylinder")));
			C->SetWorldScale3D(FVector(Radius * 0.5f / 100.f, Radius * 0.5f / 100.f, 0.03f));
			if (UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, GetTransientPackage())) { M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.7f, 0.02f, 0.03f)); C->SetMaterial(0, M); }
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(false);
			A->SetLifeSpan(Life * 0.5f);
		}
	}
}


// ============================================================ stage 2: the dead school

void AScytheArena::BuildSchool(const FScytheStageDef& Def)
{
	FRandomStream R(4471);
	const float Hf = Half;
	const FLinearColor Tile(0.09f, 0.1f, 0.095f), TileDark(0.065f, 0.074f, 0.07f);
	const FLinearColor Locker(0.05f, 0.1f, 0.09f), Wood(0.07f, 0.035f, 0.02f), Plaster(0.1f, 0.11f, 0.1f);
	const FLinearColor Moon(0.5f, 0.65f, 1.f), Sick(0.5f, 1.f, 0.55f), BloodRed(1.f, 0.03f, 0.05f);

	// checker floor, scuffed with blood and drag marks
	GSurfOverride = TEXT("dirty_tiles");
	UInstancedStaticMeshComponent* TA = Batch(TEXT("Cube"), Tile, false);
	UInstancedStaticMeshComponent* TB = Batch(TEXT("Cube"), TileDark, false);
	GSurfOverride = NAME_None;
	const float T = 300.f;
	for (int32 i = -6; i <= 5; ++i)
		for (int32 j = -6; j <= 5; ++j)
			Inst(((i + j) & 1) ? TA : TB, FVector(i * T + T * 0.5f, j * T + T * 0.5f, 1.f), FVector(T * 0.5f - 1.f, T * 0.5f - 1.f, 1.f));
	GSurfOverride = TEXT("flat");
	UInstancedStaticMeshComponent* Drag = Batch(TEXT("Cylinder"), FLinearColor(0.2f, 0.005f, 0.01f), false);
	GSurfOverride = NAME_None;
	for (int32 i = 0; i < 9; ++i) Inst(Drag, FVector(R.FRandRange(-Hf, Hf) * 0.8f, R.FRandRange(-Hf, Hf) * 0.8f, 3.f), FVector(R.FRandRange(150.f, 420.f), R.FRandRange(14.f, 30.f), 0.5f), FRotator(0.f, R.FRandRange(0.f, 180.f), 0.f));

	// north wall: tall windows, moon beams slanting across the floor
	UInstancedStaticMeshComponent* Frame = Batch(TEXT("Cube"), Plaster * 0.6f, false);
	UInstancedStaticMeshComponent* Pane = Batch(TEXT("Cube"), Moon * 0.55f, true);
	UInstancedStaticMeshComponent* Beam = Batch(TEXT("Cube"), Moon * 0.14f, true);
	for (int32 i = 0; i < 6; ++i)
	{
		const float X = -Hf + 330.f + i * 560.f;
		Inst(Pane, FVector(X, Hf - 6.f, 560.f), FVector(110.f, 4.f, 260.f));
		Inst(Frame, FVector(X, Hf - 10.f, 560.f), FVector(8.f, 8.f, 262.f));
		Inst(Frame, FVector(X, Hf - 10.f, 560.f), FVector(112.f, 8.f, 8.f));
		Inst(Frame, FVector(X - 112.f, Hf - 10.f, 560.f), FVector(6.f, 8.f, 264.f));
		Inst(Frame, FVector(X + 112.f, Hf - 10.f, 560.f), FVector(6.f, 8.f, 264.f));
		// light shaft: a thin slab leaning from the window to the floor
		(void)Beam; // (the old slanted light-shaft slabs read as floating planks; the window glow does the job)
	}
	AddLight(FVector(0, Hf - 260.f, 520.f), Moon, 90000.f, 2600.f);

	// south wall: lockers (some hanging open) and classroom doors with lit number plates
	UInstancedStaticMeshComponent* Lk = Batch(TEXT("Cube"), Locker, false);
	UInstancedStaticMeshComponent* LkDark = Batch(TEXT("Cube"), FLinearColor(0.01f, 0.012f, 0.012f), false);
	UInstancedStaticMeshComponent* Vent = Batch(TEXT("Cube"), FLinearColor(0.02f, 0.025f, 0.03f), false);
	for (int32 i = 0; i < 24; ++i)
	{
		const float X = -Hf + 90.f + i * 148.f;
		if (i >= 9 && i <= 11) continue; // doorway
		Inst(Lk, FVector(X, -Hf + 24.f, 170.f), FVector(60.f, 22.f, 170.f));
		Inst(LkDark, FVector(X, -Hf + 46.f, 255.f), FVector(10.f, 2.f, 40.f)); // vents
		Inst(Vent, FVector(X, -Hf + 47.f, 90.f), FVector(48.f, 2.f, 3.f));
		if (R.FRand() < 0.28f) // open door slab
			Inst(Lk, FVector(X + 40.f, -Hf + 90.f, 170.f), FVector(4.f, 52.f, 160.f), FRotator(0.f, R.FRandRange(-35.f, 35.f), 0.f));
	}
	Part(TEXT("Cube"), FVector(-Hf + 90.f + 10.f * 148.f, -Hf + 18.f, 190.f), FVector(150.f, 14.f, 190.f), FRotator::ZeroRotator, Wood, false);
	Part(TEXT("Cube"), FVector(-Hf + 90.f + 10.f * 148.f, -Hf + 38.f, 395.f), FVector(60.f, 3.f, 18.f), FRotator::ZeroRotator, Sick * 0.9f, false, true);
	AddLight(FVector(-Hf + 90.f + 10.f * 148.f, -Hf + 220.f, 330.f), Sick, 40000.f, 900.f);

	// west wall: the blackboard, covered in a red scrawl
	Part(TEXT("Cube"), FVector(-Hf + 14.f, 0.f, 330.f), FVector(10.f, 520.f, 150.f), FRotator::ZeroRotator, FLinearColor(0.01f, 0.03f, 0.022f), false);
	Part(TEXT("Cube"), FVector(-Hf + 10.f, 0.f, 490.f), FVector(8.f, 530.f, 10.f), FRotator::ZeroRotator, Wood * 1.4f, false);
	Part(TEXT("Cube"), FVector(-Hf + 10.f, 0.f, 170.f), FVector(8.f, 530.f, 10.f), FRotator::ZeroRotator, Wood * 1.4f, false);
	UInstancedStaticMeshComponent* Scrawl = Batch(TEXT("Cube"), BloodRed * 0.9f, true);
	for (int32 i = 0; i < 7; ++i)
	{
		const float Y = -440.f + i * 150.f + R.FRandRange(-30.f, 30.f);
		Inst(Scrawl, FVector(-Hf + 20.f, Y, 270.f + R.FRandRange(0.f, 120.f)), FVector(3.f, R.FRandRange(40.f, 120.f), 3.5f), FRotator(R.FRandRange(-12.f, 12.f), 0.f, R.FRandRange(-18.f, 18.f)));
		Inst(Scrawl, FVector(-Hf + 20.f, Y + 30.f, 340.f + R.FRandRange(0.f, 80.f)), FVector(3.f, 4.f, R.FRandRange(25.f, 55.f)), FRotator(0.f, 0.f, R.FRandRange(-10.f, 10.f)));
	}
	AddLight(FVector(-Hf + 220.f, 0.f, 260.f), BloodRed, 50000.f, 800.f);

	// ceiling beams and dead fluorescent tubes, one hanging by a wire
	UInstancedStaticMeshComponent* Beam2 = Batch(TEXT("Cube"), Plaster * 0.5f, false);
	UInstancedStaticMeshComponent* Tube = Batch(TEXT("Cube"), Sick * 0.8f, true);
	for (int32 i = -3; i <= 3; ++i) Inst(Beam2, FVector(i * 560.f, 0.f, 1020.f), FVector(40.f, Hf, 36.f));
	for (int32 i = -3; i <= 3; i += 2)
	{
		Inst(Tube, FVector(i * 560.f, R.FRandRange(-500.f, 500.f), 960.f), FVector(10.f, 150.f, 6.f), FRotator(0.f, 0.f, i == 1 ? 18.f : 0.f));
		AddLight(FVector(i * 560.f, 0.f, 880.f), Sick, 24000.f, 1000.f);
	}

	// desks and chairs: clusters, some overturned
	UInstancedStaticMeshComponent* Desk = Batch(TEXT("Cube"), Wood, false);
	UInstancedStaticMeshComponent* Leg = Batch(TEXT("Cube"), FLinearColor(0.03f, 0.03f, 0.035f), false);
	for (int32 c = 0; c < 5; ++c)
	{
		const FVector Ctr(R.FRandRange(-Hf * 0.65f, Hf * 0.65f), R.FRandRange(-Hf * 0.45f, Hf * 0.45f), 0.f);
		for (int32 k = 0; k < 4; ++k)
		{
			const FVector P = Ctr + FVector((k % 2) * 170.f, (k / 2) * 150.f, 0.f);
			const bool bOver = R.FRand() < 0.35f;
			const float Yaw = R.FRandRange(-30.f, 30.f);
			if (bOver && PlaceProp(TEXT("SchoolDesk_01"), P + FVector(0, 0, 30.f), FRotator(R.FRandRange(75.f, 105.f), Yaw, R.FRandRange(-10.f, 10.f)), 76.f))
			{
				PlaceProp(TEXT("SchoolChair_01"), P + FVector(-90.f, 40.f, 0.f), FRotator(0.f, Yaw + 140.f, 0.f), 85.f);
			}
			else if (!bOver && PlaceProp(TEXT("SchoolDesk_01"), P, FRotator(0.f, Yaw, 0.f), 76.f))
			{
				PlaceProp(TEXT("SchoolChair_01"), P + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(-62.f, 0.f, 0.f)), FRotator(0.f, Yaw, 0.f), 85.f);
			}
			else if (bOver)
			{
				Inst(Desk, P + FVector(0, 0, 38.f), FVector(52.f, 38.f, 4.f), FRotator(R.FRandRange(70.f, 110.f), Yaw, 0.f));
			}
			else
			{
				Inst(Desk, P + FVector(0, 0, 76.f), FVector(52.f, 38.f, 4.f), FRotator(0.f, Yaw, 0.f));
				for (int32 lx = -1; lx <= 1; lx += 2)
					for (int32 ly = -1; ly <= 1; ly += 2) Inst(Leg, P + FVector(lx * 44.f, ly * 30.f, 38.f), FVector(2.5f, 2.5f, 38.f));
				Inst(Desk, P + FVector(-70.f, 0, 46.f), FVector(22.f, 22.f, 3.f), FRotator(0.f, Yaw, 0.f));
				Inst(Desk, P + FVector(-88.f, 0, 80.f), FVector(3.f, 22.f, 30.f), FRotator(0.f, Yaw, 0.f));
			}
		}
	}
	// scattered papers glowing faintly under the moon
	UInstancedStaticMeshComponent* Paper = Batch(TEXT("Cube"), FLinearColor(0.35f, 0.34f, 0.3f), false);
	for (int32 i = 0; i < 40; ++i) Inst(Paper, FVector(R.FRandRange(-Hf, Hf) * 0.9f, R.FRandRange(-Hf, Hf) * 0.9f, 2.5f), FVector(11.f, 15.f, 0.3f), FRotator(0.f, R.FRandRange(0.f, 360.f), 0.f));
	PlaceProp(TEXT("metal_office_desk"), FVector(-Hf + 330.f, -560.f, 0.f), FRotator(0.f, 0.f, 0.f), 78.f); // the teacher's desk
	// an old piano against the east wall as a landmark, keys and all
	Part(TEXT("Cube"), FVector(Hf - 160.f, 560.f, 70.f), FVector(70.f, 130.f, 70.f), FRotator::ZeroRotator, FLinearColor(0.012f, 0.012f, 0.015f), false);
	Part(TEXT("Cube"), FVector(Hf - 238.f, 560.f, 100.f), FVector(10.f, 120.f, 6.f), FRotator::ZeroRotator, FLinearColor(0.5f, 0.5f, 0.45f), false);
	AddLight(FVector(0.f, 0.f, 600.f), FLinearColor(0.45f, 0.6f, 0.9f), 50000.f, 2800.f);
}

// ============================================================ stage 3: the rooftops

void AScytheArena::BuildRooftop(const FScytheStageDef& Def)
{
	FRandomStream R(9031);
	const float Hf = Half;
	const FLinearColor Tar(0.04f, 0.04f, 0.05f), Concrete(0.08f, 0.08f, 0.095f), Metal(0.03f, 0.033f, 0.04f);
	const FLinearColor Red(1.f, 0.05f, 0.08f), Amber(1.f, 0.55f, 0.14f), Cyan(0.1f, 0.8f, 1.f);

	// gravel patches and painted marks on the tar
	GSurfOverride = TEXT("flat");
	UInstancedStaticMeshComponent* Patch = Batch(TEXT("Cylinder"), FLinearColor(0.05f, 0.05f, 0.06f), false);
	GSurfOverride = NAME_None;
	for (int32 i = 0; i < 18; ++i)
	{
		const FVector C(R.FRandRange(-Hf, Hf) * 0.95f, R.FRandRange(-Hf, Hf) * 0.95f, 0.5f);
		for (int32 k = 0; k < 3; ++k)
			Inst(Patch, C + FVector(R.FRandRange(-80.f, 80.f), R.FRandRange(-80.f, 80.f), 0.f), FVector(R.FRandRange(45.f, 140.f), R.FRandRange(40.f, 120.f), 0.5f), FRotator(0.f, R.FRandRange(0.f, 180.f), 0.f));
	}
	UInstancedStaticMeshComponent* Paint = Batch(TEXT("Cube"), FLinearColor(0.3f, 0.26f, 0.05f), false);
	for (int32 i = 0; i < 4; ++i) // helipad ring and cross
	{
		const float A = i * PI * 0.5f;
		Inst(Paint, FVector(0, 0, 1.6f), FVector(520.f, 12.f, 0.5f), FRotator(0.f, FMath::RadiansToDegrees(A) + 45.f, 0.f));
	}
	for (int32 i = 0; i < 28; ++i)
	{
		const float A = i * 2.f * PI / 28.f;
		Inst(Paint, FVector(FMath::Cos(A) * 480.f, FMath::Sin(A) * 480.f, 1.6f), FVector(46.f, 10.f, 0.5f), FRotator(0.f, FMath::RadiansToDegrees(A) + 90.f, 0.f));
	}

	// parapet all around, with a lit edge strip
	UInstancedStaticMeshComponent* Para = Batch(TEXT("Cube"), Concrete, false);
	UInstancedStaticMeshComponent* Edge = Batch(TEXT("Cube"), Red * 0.5f, true);
	for (int32 s = -1; s <= 1; s += 2)
	{
		Inst(Para, FVector(0, s * (Hf + 20.f), 80.f), FVector(Hf + 80.f, 30.f, 80.f));
		Inst(Para, FVector(s * (Hf + 20.f), 0, 80.f), FVector(30.f, Hf + 80.f, 80.f));
		Inst(Edge, FVector(0, s * (Hf - 8.f), 166.f), FVector(Hf + 60.f, 3.f, 2.f));
		Inst(Edge, FVector(s * (Hf - 8.f), 0, 166.f), FVector(3.f, Hf + 60.f, 2.f));
	}

	// the skyline: rings of towers beyond the edge, windows lit in warm and cold
	UInstancedStaticMeshComponent* Tower = Batch(TEXT("Cube"), FLinearColor(0.012f, 0.014f, 0.025f), false);
	UInstancedStaticMeshComponent* WinW = Batch(TEXT("Cube"), Amber * 0.7f, true);
	UInstancedStaticMeshComponent* WinC = Batch(TEXT("Cube"), Cyan * 0.55f, true);
	UInstancedStaticMeshComponent* WinR = Batch(TEXT("Cube"), Red * 0.65f, true);
	for (int32 i = 0; i < 46; ++i)
	{
		const float A = i * 2.f * PI / 46.f + R.FRandRange(-0.04f, 0.04f);
		const float D = Hf * 1.0f + R.FRandRange(700.f, 2200.f);
		const FVector C(FMath::Cos(A) * D, FMath::Sin(A) * D, 0.f);
		const float Hh = R.FRandRange(500.f, 2600.f), W = R.FRandRange(260.f, 520.f);
		const FRotator Face(0.f, FMath::RadiansToDegrees(A), 0.f);
		Inst(Tower, C + FVector(0, 0, Hh - 400.f), FVector(W, W, Hh), Face);
		const FVector Dir = FVector(-FMath::Cos(A), -FMath::Sin(A), 0.f);
		const FVector Side(-Dir.Y, Dir.X, 0.f);
		for (int32 row = 0; row < 12; ++row)
		{
			const float Z = -300.f + row * 220.f;
			if (Z > Hh * 2.f - 500.f) break;
			for (int32 col = -2; col <= 2; ++col)
			{
				if (R.FRand() < 0.5f) continue;
				const float Roll = R.FRand();
				UInstancedStaticMeshComponent* Pick = Roll < 0.6f ? WinW : (Roll < 0.9f ? WinC : WinR);
				Inst(Pick, C + Dir * (W + 3.f) + Side * (col * 90.f) + FVector(0, 0, Z + 40.f), FVector(4.f, 28.f, 40.f), Face);
			}
		}
		if (R.FRand() < 0.4f) AddLight(C + FVector(0, 0, Hh * 0.5f) + Dir * 600.f, R.FRand() < 0.5f ? Red : Cyan, 30000.f, 2200.f);
	}

	// roof furniture: water tanks, AC blocks, stair housing, vents, antenna
	UInstancedStaticMeshComponent* Tank = Batch(TEXT("Cylinder"), Metal * 2.f, false);
	UInstancedStaticMeshComponent* Leg = Batch(TEXT("Cube"), Metal, false);
	for (int32 k = 0; k < 2; ++k)
	{
		const FVector C(k ? 1050.f : -1150.f, k ? -1100.f : 1050.f, 0.f);
		Inst(Tank, C + FVector(0, 0, 330.f), FVector(130.f, 130.f, 120.f));
		for (int32 lx = -1; lx <= 1; lx += 2)
			for (int32 ly = -1; ly <= 1; ly += 2) Inst(Leg, C + FVector(lx * 95.f, ly * 95.f, 100.f), FVector(8.f, 8.f, 100.f));
	}
	for (int32 i = 0; i < 8; ++i)
	{
		const FVector C(R.FRandRange(-Hf, Hf) * 0.82f, R.FRandRange(-Hf, Hf) * 0.82f, 0.f);
		if (C.Size2D() < 700.f) continue;
		const FVector Hext(R.FRandRange(60.f, 110.f), R.FRandRange(60.f, 100.f), R.FRandRange(40.f, 70.f));
		Part(TEXT("Cube"), C + FVector(0, 0, Hext.Z), Hext, FRotator(0.f, R.FRandRange(0.f, 90.f), 0.f), Concrete * 1.3f, true);
		Part(TEXT("Cylinder"), C + FVector(0, 0, Hext.Z * 2.f + 4.f), FVector(Hext.Y * 0.7f, Hext.Y * 0.7f, 4.f), FRotator::ZeroRotator, Metal, false);
	}
	// stair housing to the east with the boss door
	Part(TEXT("Cube"), FVector(Hf - 200.f, -700.f, 190.f), FVector(160.f, 200.f, 190.f), FRotator::ZeroRotator, Concrete, true);
	Part(TEXT("Cube"), FVector(Hf - 36.f, -700.f, 120.f), FVector(6.f, 60.f, 110.f), FRotator::ZeroRotator, FLinearColor(0.02f, 0.02f, 0.025f), false);
	// antenna masts with blinking red lamps
	for (int32 k = 0; k < 3; ++k)
	{
		const FVector C(-300.f + k * 700.f, -Hf + 220.f + k * 80.f, 0.f);
		Part(TEXT("Cylinder"), C + FVector(0, 0, 420.f), FVector(6.f, 6.f, 420.f), FRotator::ZeroRotator, Metal * 2.f, false);
		Part(TEXT("Cube"), C + FVector(0, 0, 640.f), FVector(70.f, 3.f, 3.f), FRotator::ZeroRotator, Metal * 2.f, false);
		Part(TEXT("Sphere"), C + FVector(0, 0, 850.f), FVector(10.f, 10.f, 10.f), FRotator::ZeroRotator, Red * 2.f, false, true);
		AddLight(C + FVector(0, 0, 840.f), Red, 12000.f, 900.f);
	}
	// laundry line, a tarp, puddles
	UInstancedStaticMeshComponent* Cloth = Batch(TEXT("Cube"), FLinearColor(0.2f, 0.04f, 0.05f), false);
	Seg(Leg, FVector(-1400.f, 500.f, 210.f), FVector(-400.f, 700.f, 210.f), 2.f);
	for (int32 i = 0; i < 6; ++i) Inst(Cloth, FVector(-1300.f + i * 160.f, 520.f + i * 30.f, 170.f), FVector(4.f, 28.f, 34.f), FRotator(0.f, 11.f, R.FRandRange(-6.f, 6.f)));
	GSurfOverride = TEXT("flat");
	UInstancedStaticMeshComponent* Pud = Batch(TEXT("Cylinder"), FLinearColor(0.012f, 0.035f, 0.055f), false);
	GSurfOverride = NAME_None;
	for (int32 i = 0; i < 9; ++i)
	{
		const FVector C(R.FRandRange(-Hf, Hf) * 0.8f, R.FRandRange(-Hf, Hf) * 0.8f, 3.f);
		for (int32 k = 0; k < 2; ++k)
			Inst(Pud, C + FVector(R.FRandRange(-60.f, 60.f), R.FRandRange(-50.f, 50.f), k * 0.7f), FVector(R.FRandRange(70.f, 170.f), R.FRandRange(45.f, 110.f), 0.5f), FRotator(0.f, R.FRandRange(0.f, 180.f), 0.f));
	}

	// real roof clutter: generators, gas tanks, electrical boxes, crates, a ladder, jersey barriers along the parapet
	{
		FRandomStream P(2718);
		PlaceProp(TEXT("portable_generator"), FVector(-300.f, Hf - 230.f, 0.f), FRotator(0.f, 180.f, 0.f), 85.f);
		PlaceProp(TEXT("portable_generator"), FVector(900.f, -Hf + 240.f, 0.f), FRotator(0.f, 0.f, 0.f), 85.f);
		for (int32 i = 0; i < 6; ++i) PlaceProp(TEXT("propane_tank"), FVector(-700.f + i * 90.f, Hf - 150.f, 0.f), FRotator(0.f, P.FRandRange(0.f, 360.f), 0.f), 62.f);
		for (int32 i = 0; i < 4; ++i) PlaceProp(TEXT("utility_box_01"), FVector(-Hf + 600.f + i * 800.f, ((i % 2) ? 1.f : -1.f) * (Hf - 70.f), 0.f), FRotator(0.f, ((i % 2) ? 90.f : -90.f), 0.f), 130.f);
		PlaceProp(TEXT("power_box_01"), FVector(-Hf + 90.f, -300.f, 0.f), FRotator(0.f, 0.f, 0.f), 95.f);
		PlaceProp(TEXT("power_box_01"), FVector(-Hf + 90.f, 640.f, 0.f), FRotator(0.f, 0.f, 0.f), 95.f);
		for (int32 i = 0; i < 9; ++i) PlaceProp(TEXT("wooden_crate_01"), FVector(P.FRandRange(-Hf + 250.f, Hf - 250.f), (P.FRand() < 0.5f ? 1.f : -1.f) * (Hf - P.FRandRange(120.f, 260.f)), 0.f), FRotator(0.f, P.FRandRange(0.f, 360.f), 0.f), P.FRandRange(44.f, 64.f));
		for (int32 i = 0; i < 6; ++i) PlaceProp(TEXT("concrete_road_barrier"), FVector(-Hf + 260.f + i * 560.f, -Hf + 130.f, 0.f), FRotator(0.f, 0.f, 0.f), 90.f);
		PlaceProp(TEXT("wooden_ladder"), FVector(Hf - 120.f, 700.f, 0.f), FRotator(0.f, 90.f, 0.f), 230.f);
		for (int32 i = 0; i < 8; ++i) PlaceProp(TEXT("trashbag"), FVector(P.FRandRange(-Hf + 300.f, Hf - 300.f), (P.FRand() < 0.5f ? 1.f : -1.f) * (Hf - P.FRandRange(120.f, 240.f)), 0.f), FRotator(0.f, P.FRandRange(0.f, 360.f), 0.f), P.FRandRange(42.f, 60.f));
	}

	AddLight(FVector(0, 0, 900.f), FLinearColor(0.35f, 0.4f, 0.9f), 120000.f, 3600.f);
	AddLight(FVector(-Hf + 200.f, 0, 400.f), Red, 60000.f, 2400.f);
	// night sky lid: nothing daytime-blue may show between the skyline blocks
	Part(TEXT("Cube"), FVector(0, 0, 2300.f), FVector(Hf + 7000.f, Hf + 7000.f, 40.f), FRotator::ZeroRotator, FLinearColor(0.004f, 0.006f, 0.016f), false);
	AddLight(FVector(Hf - 300.f, 0, 400.f), Cyan, 40000.f, 2400.f);
	SetupRain();
}
