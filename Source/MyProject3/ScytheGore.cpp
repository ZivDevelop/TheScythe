#include "ScytheGore.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "ScytheBlood.h"
#include "ScytheSession.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/Package.h"

namespace
{
	TArray<TWeakObjectPtr<AScytheLimb>> GLimbs;
	constexpr int32 MaxLimbs = 18;

	UStaticMesh* BasicShape(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name));
	}

	// glow = emissive blood material (reads as wet flesh), otherwise a plain tinted shape
	UMaterialInstanceDynamic* MakeMat(const FLinearColor& Color, bool bGlow)
	{
		UMaterialInterface* Base = bGlow ? AScytheBloodDrop::GetBloodMaterial() : nullptr;
		if (!Base) Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		if (!Base) return nullptr;
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, GetTransientPackage());
		if (MID) MID->SetVectorParameterValue(TEXT("Color"), Color);
		return MID;
	}

	int32 FindBoneOne(const USkeletalMeshComponent* Body, const TCHAR* Suffix)
	{
		int32 Best = INDEX_NONE;
		int32 BestLen = MAX_int32;
		const int32 Num = Body->GetNumBones();
		for (int32 i = 0; i < Num; ++i)
		{
			const FString Name = Body->GetBoneName(i).ToString();
			if (Name.EndsWith(Suffix, ESearchCase::IgnoreCase) && Name.Len() < BestLen)
			{
				Best = i;
				BestLen = Name.Len();
			}
		}
		return Best;
	}

	// several rigs share the game: a part lists its bone names separated by '|' and the first one that exists wins
	int32 FindBone(const USkeletalMeshComponent* Body, const TCHAR* Names)
	{
		TArray<FString> Alts;
		FString(Names).ParseIntoArray(Alts, TEXT("|"));
		for (const FString& A : Alts)
		{
			const int32 I = FindBoneOne(Body, *A);
			if (I != INDEX_NONE) return I;
		}
		return INDEX_NONE;
	}

	struct FPartDef
	{
		const TCHAR* RootBone;
		const TCHAR* TipBone;
		float RadiusFrac;
		FLinearColor Color;
	};

	const FLinearColor SuitColor(0.10f, 0.10f, 0.13f);
	const FLinearColor SkinColor(0.60f, 0.41f, 0.33f);

	const FPartDef& PartDef(uint8 Part)
	{
		static const FPartDef Defs[ScytheGore::PartCount] = {
			{ TEXT("Head"),      TEXT("HeadTop_End|Head_end"), 0.50f, SkinColor },
			{ TEXT("LeftArm|UpperArm_L"),   TEXT("LeftHand|Middle1_L"),    0.13f, SuitColor },
			{ TEXT("RightArm|UpperArm_R"),  TEXT("RightHand|Middle1_R"),   0.13f, SuitColor },
			{ TEXT("LeftUpLeg|UpperLeg_L"), TEXT("LeftFoot|Foot_L"),    0.12f, SuitColor },
			{ TEXT("RightUpLeg|UpperLeg_R"),TEXT("RightFoot|Foot_R"),   0.12f, SuitColor },
		};
		return Defs[FMath::Min<uint8>(Part, ScytheGore::PartCount - 1)];
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Limb
// ---------------------------------------------------------------------------------------------------------------------

AScytheLimb::AScytheLimb()
{
	PrimaryActorTick.bCanEverTick = true;
	Chunk = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Chunk"));
	RootComponent = Chunk;
	Chunk->SetMobility(EComponentMobility::Movable);
	Chunk->SetCastShadow(false);
	Stump = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Stump"));
	Stump->SetupAttachment(Chunk);
	Stump->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Stump->SetCastShadow(false);
	InitialLifeSpan = 14.f;
}

void AScytheLimb::Init(const FVector& JointLoc, const FVector& Axis, float Length, float Radius, const FLinearColor& Color, bool bIsHead, const FVector& Velocity, uint8 Part)
{
	UStaticMesh* Shape = BasicShape(bIsHead ? TEXT("Sphere") : TEXT("Cylinder"));
	UStaticMesh* Disc = BasicShape(TEXT("Cylinder"));
	if (!Shape || !Disc)
	{
		Destroy();
		return;
	}

	// keep the number of live chunks bounded
	GLimbs.RemoveAll([](const TWeakObjectPtr<AScytheLimb>& L) { return !L.IsValid(); });
	while (GLimbs.Num() >= MaxLimbs)
	{
		if (AScytheLimb* Old = GLimbs[0].Get()) Old->Destroy();
		GLimbs.RemoveAt(0);
	}
	GLimbs.Add(this);

	const FVector Dir = Axis.GetSafeNormal();
	const float Len = bIsHead ? Radius * 2.f : Length;
	SetActorLocationAndRotation(JointLoc + Dir * Len * 0.5f, FRotationMatrix::MakeFromZ(Dir).Rotator());

	Chunk->SetStaticMesh(Shape);
	const float Width = Radius * 2.f / 100.f;
	Chunk->SetWorldScale3D(FVector(Width, Width, Len / 100.f));
	if (UMaterialInstanceDynamic* M = MakeMat(Color, false)) Chunk->SetMaterial(0, M);

	// open wound at the joint end: a thin glossy red disc, so the cut reads from every angle
	Stump->SetStaticMesh(Disc);
	if (UMaterialInstanceDynamic* M = MakeMat(FLinearColor(0.85f, 0.04f, 0.06f), true)) Stump->SetMaterial(0, M);
	const float ParentZ = FMath::Max(Chunk->GetComponentScale().Z, 0.01f);
	Stump->SetRelativeLocation(FVector(0.f, 0.f, bIsHead ? -46.f : -50.5f));
	Stump->SetRelativeScale3D(FVector(bIsHead ? 0.55f : 1.04f, bIsHead ? 0.55f : 1.04f, 0.035f / ParentZ));

	// dress the capsule up as the part it was: a hand or a foot at the far end, horns and eyes on a head
	{
		const FVector S = Chunk->GetComponentScale();
		auto AddPiece = [&](const TCHAR* ShapeName, const FLinearColor& C, bool bGlow, const FVector& LocalPos, const FVector& WorldSizeCm, const FRotator& RelRot)
		{
			UStaticMesh* M = BasicShape(ShapeName);
			if (!M) return;
			UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(this);
			P->SetMobility(EComponentMobility::Movable);
			P->SetStaticMesh(M);
			P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			P->SetCastShadow(false);
			P->SetupAttachment(Chunk);
			P->RegisterComponent();
			P->SetRelativeLocation(LocalPos);
			P->SetRelativeRotation(RelRot);
			P->SetRelativeScale3D(FVector(WorldSizeCm.X / 100.f / S.X, WorldSizeCm.Y / 100.f / S.Y, WorldSizeCm.Z / 100.f / S.Z));
			if (UMaterialInstanceDynamic* Mat = MakeMat(C, bGlow)) P->SetMaterial(0, Mat);
			Pieces.Add(P);
		};
		const FLinearColor Light(FMath::Min(Color.R * 2.4f + 0.25f, 1.f), FMath::Min(Color.G * 2.4f + 0.18f, 1.f), FMath::Min(Color.B * 2.0f + 0.18f, 1.f));
		if (bIsHead)
		{
			const float R = Radius;
			const float K = 50.f / FMath::Max(R, 1.f);     // cm on the head -> local units of the sphere
			AddPiece(TEXT("Cone"), FLinearColor(0.9f, 0.85f, 0.7f), false, FVector(-31.f, 0.f, 44.f), FVector(R * 0.55f, R * 0.55f, R * 1.1f), FRotator(0.f, 0.f, 24.f));
			AddPiece(TEXT("Cone"), FLinearColor(0.9f, 0.85f, 0.7f), false, FVector(31.f, 0.f, 44.f), FVector(R * 0.55f, R * 0.55f, R * 1.1f), FRotator(0.f, 0.f, -24.f));
			AddPiece(TEXT("Sphere"), FLinearColor(3.f, 2.4f, 0.1f), true, FVector(-17.f, 44.f, 6.f), FVector(R * 0.32f), FRotator::ZeroRotator);
			AddPiece(TEXT("Sphere"), FLinearColor(3.f, 2.4f, 0.1f), true, FVector(17.f, 44.f, 6.f), FVector(R * 0.32f), FRotator::ZeroRotator);
			(void)K;
		}
		else if (Part == ScytheGore::ArmL || Part == ScytheGore::ArmR)
		{
			const float Hd = Radius * 3.4f;
			AddPiece(TEXT("Sphere"), Light, false, FVector(0.f, 0.f, 50.f + 100.f * (Hd * 0.45f) / FMath::Max(Len, 1.f)), FVector(Hd), FRotator::ZeroRotator);
			AddPiece(TEXT("Cone"), FLinearColor(0.9f, 0.85f, 0.7f), false, FVector(0.f, 0.f, 50.f + 100.f * (Hd * 1.05f) / FMath::Max(Len, 1.f)), FVector(Radius * 0.9f, Radius * 0.9f, Radius * 2.6f), FRotator::ZeroRotator);
		}
		else if (Part == ScytheGore::LegL || Part == ScytheGore::LegR)
		{
			const float Fh = Radius * 1.7f;
			AddPiece(TEXT("Cube"), Light * 0.8f, false, FVector(0.f, 0.f, 50.f + 100.f * (Fh * 0.5f) / FMath::Max(Len, 1.f)), FVector(Radius * 3.4f, Radius * 2.4f, Fh), FRotator::ZeroRotator);
		}
	}

	Chunk->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Chunk->SetCollisionObjectType(ECC_PhysicsBody);
	Chunk->SetCollisionResponseToAllChannels(ECR_Ignore);
	Chunk->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Chunk->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Chunk->SetNotifyRigidBodyCollision(true);
	Chunk->OnComponentHit.AddDynamic(this, &AScytheLimb::OnLimbHit);
	Chunk->SetSimulatePhysics(true);
	Chunk->SetEnableGravity(true);
	Chunk->SetMassOverrideInKg(NAME_None, bIsHead ? 5.f : 8.f, true);
	Chunk->SetLinearDamping(0.12f);
	Chunk->SetAngularDamping(0.5f);
	Chunk->SetPhysicsLinearVelocity(Velocity);
	Chunk->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * FMath::FRandRange(240.f, 720.f));
}

void AScytheLimb::OnLimbHit(UPrimitiveComponent* HitComp, AActor* Other, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	// a wet slap on the floor: leave a smear (first few landings only, rate limited)
	if (SplatCooldown > 0.f || Splats >= 4 || NormalImpulse.Size() < 400.f) return;
	SplatCooldown = 0.35f;
	++Splats;
	AScytheBloodDrop::Splat(GetWorld(), Hit.ImpactPoint + FVector(0.f, 0.f, 10.f), 2.6f - 0.3f * Splats, Chunk->GetComponentVelocity());
	AScytheBloodDrop::Burst(GetWorld(), Hit.ImpactPoint + FVector(0.f, 0.f, 6.f), Hit.ImpactNormal, 6, 0.35f, 0.8f);
}

void AScytheLimb::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	SplatCooldown -= DeltaSeconds;

	// blood trail while it is fresh
	if (Age < 2.2f)
	{
		DripTimer += DeltaSeconds;
		const float Interval = 0.045f + Age * 0.06f;
		if (DripTimer >= Interval)
		{
			DripTimer = 0.f;
			const FVector Vel = Chunk->GetComponentVelocity();
			AScytheBloodDrop::Burst(GetWorld(), GetActorLocation() - Vel.GetSafeNormal() * 20.f, -Vel.GetSafeNormal(), 1, 0.12f, 0.6f);
		}
	}
	// shrink out at the end of its life instead of popping
	const float Left = GetLifeSpan();
	if (Left > 0.f && Left < 1.f) SetActorScale3D(FVector(FMath::Max(Left, 0.05f)));
}

// ---------------------------------------------------------------------------------------------------------------------
// Spurt
// ---------------------------------------------------------------------------------------------------------------------

AScytheSpurt::AScytheSpurt()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	StumpCap = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StumpCap"));
	StumpCap->SetupAttachment(Root);
	StumpCap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StumpCap->SetCastShadow(false);
}

void AScytheSpurt::Init(USkeletalMeshComponent* Body, FName Bone, const FVector& OutDir, float StumpRadius, float Duration)
{
	Dir = OutDir.GetSafeNormal();
	Life = Duration;
	if (UStaticMesh* Sphere = BasicShape(TEXT("Sphere")))
	{
		StumpCap->SetStaticMesh(Sphere);
		StumpCap->SetWorldScale3D(FVector(StumpRadius * 2.f / 100.f));
		if (UMaterialInstanceDynamic* M = MakeMat(FLinearColor(0.9f, 0.03f, 0.05f), true)) StumpCap->SetMaterial(0, M);
	}
	if (Body)
	{
		AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Bone);
	}
	SetLifeSpan(Life + 3.f);
}

void AScytheSpurt::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age > Life) return;

	// heartbeat pulses: strong gush, short pause, weaker as the blood runs out
	const float Fade = 1.f - Age / Life;
	const float Pulse = FMath::Max(0.f, FMath::Sin(Age * 13.f));
	Acc += DeltaSeconds * (10.f + 70.f * Pulse * Pulse) * Fade;
	const int32 N = FMath::FloorToInt(Acc);
	if (N > 0)
	{
		Acc -= N;
		AScytheBloodDrop::Burst(GetWorld(), GetActorLocation(), Dir, FMath::Min(N, 5), (0.5f + 0.55f * Pulse) * (0.5f + Fade), 0.7f);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Slash flash
// ---------------------------------------------------------------------------------------------------------------------

AScytheSlashFlash::AScytheSlashFlash()
{
	PrimaryActorTick.bCanEverTick = true;
	Glow = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Glow"));
	RootComponent = Glow;
	Core = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Core"));
	Core->SetupAttachment(Glow);
	for (UInstancedStaticMeshComponent* C : { Glow.Get(), Core.Get() })
	{
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
	}
	InitialLifeSpan = 0.3f;
}

void AScytheSlashFlash::Init(const FVector& Center, const FVector& Dir, float InSize)
{
	Size = InSize;
	UStaticMesh* Cube = BasicShape(TEXT("Cube"));
	if (!Cube)
	{
		Destroy();
		return;
	}
	Glow->SetStaticMesh(Cube);
	Core->SetStaticMesh(Cube);
	if (UMaterialInstanceDynamic* M = MakeMat(FLinearColor(5.f, 0.15f, 0.2f), true)) Glow->SetMaterial(0, M);
	if (UMaterialInstanceDynamic* M = MakeMat(FLinearColor(9.f, 8.f, 8.f), true)) Core->SetMaterial(0, M);
	// the blade lies in the plane of the cut direction and a randomly rolled "up", so it bows a different way each time
	Roll = FMath::FRandRange(0.f, 360.f);
	Bend = FMath::FRandRange(0.38f, 0.62f);
	const FVector D = Dir.GetSafeNormal();
	const FVector Up = FMath::Abs(D.Z) > 0.95f ? FVector::ForwardVector : FVector::UpVector;
	FRotator Base = FRotationMatrix::MakeFromXZ(D, Up).Rotator();
	Base.Roll += Roll;
	SetActorLocationAndRotation(Center, Base);
	for (int32 i = 0; i < Segs; ++i)
	{
		Glow->AddInstance(FTransform(FVector(0, 0, -9999.f)), false);
		Core->AddInstance(FTransform(FVector(0, 0, -9999.f)), false);
	}
}

void AScytheSlashFlash::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	constexpr float Life = 0.2f;
	const float T = FMath::Clamp(Age / Life, 0.f, 1.f);
	// the tip shoots across first, then the tail catches up and the blade is gone: a quick, clean cut
	const float Head = FMath::InterpEaseOut(0.f, 1.f, FMath::Min(T * 3.2f, 1.f), 3.f);
	const float Tail = FMath::Clamp((T - 0.3f) / 0.7f, 0.f, 1.f);
	const float Radius = Size * 0.5f / FMath::Sin(Bend);               // chord ~ Size
	const float Width = Size * 0.021f;                                  // peak thickness in cm (about 10 cm for a big cut, 5 for a small one)
	TArray<FTransform> G, C;
	G.SetNum(Segs);
	C.SetNum(Segs);
	for (int32 i = 0; i < Segs; ++i)
	{
		const float U = (i + 0.5f) / Segs;                              // 0..1 along the blade
		const float Hidden = (U > Head || U < Tail) ? 1.f : 0.f;
		const float S = U * 2.f - 1.f;                                  // -1..1
		const float Ang = S * Bend;
		// point on the arc, in the actor's X/Z plane; tangent pitch follows the arc
		const FVector P(Radius * FMath::Sin(Ang), 0.f, Radius * (1.f - FMath::Cos(Ang)) - Radius * (1.f - FMath::Cos(Bend)) * 0.5f);
		const FRotator Rot(FMath::RadiansToDegrees(Ang), 0.f, 0.f);
		// needle taper: razor tips, fullest just behind the middle, thinner as it fades
		const float Profile = FMath::Pow(FMath::Max(0.f, FMath::Cos(S * HALF_PI)), 1.4f);
		const float Fade = 1.f - T * 0.55f;
		const float Th = FMath::Max(0.04f, Width * Profile * Fade) / 100.f;
		const float Len = (2.f * Radius * Bend / Segs) * 1.35f / 100.f;
		const FVector Scale = Hidden > 0.f ? FVector(0.001f) : FVector(Len, Th * 0.9f, Th);
		G[i] = FTransform(Rot, P, Scale);
		C[i] = FTransform(Rot, P, Hidden > 0.f ? FVector(0.001f) : FVector(Len * 0.98f, Th * 0.4f, Th * 0.4f));
	}
	Glow->BatchUpdateInstancesTransforms(0, G, false, true, true);
	Core->BatchUpdateInstancesTransforms(0, C, false, true, true);
	if (T >= 1.f) Destroy();
}

// ---------------------------------------------------------------------------------------------------------------------
// API
// ---------------------------------------------------------------------------------------------------------------------

AScytheShockwave::AScytheShockwave()
{
	PrimaryActorTick.bCanEverTick = true;
	Ring = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Ring"));
	RootComponent = Ring;
	Ring->SetMobility(EComponentMobility::Movable);
	Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ring->SetCastShadow(false);
	InitialLifeSpan = 0.6f;
}

void AScytheShockwave::Init(const FVector& FloorCenter, float InRadius)
{
	Centre = FloorCenter;
	Radius = InRadius;
	if (UStaticMesh* Cube = BasicShape(TEXT("Cube"))) Ring->SetStaticMesh(Cube);
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Shock.M_Shock"))) Ring->SetMaterial(0, M);
	else if (UMaterialInstanceDynamic* D = MakeMat(FLinearColor(6.f, 3.f, 3.f), true)) Ring->SetMaterial(0, D);
	for (int32 i = 0; i < Segs; ++i) Ring->AddInstance(FTransform(FVector(0, 0, -9999.f)), false);
}

void AScytheShockwave::Tick(float Dt)
{
	Super::Tick(Dt);
	Age += Dt;
	constexpr float Life = 0.4f;
	const float T = FMath::Clamp(Age / Life, 0.f, 1.f);
	const float R = Radius * (1.f - FMath::Pow(1.f - T, 3.f)) + 20.f;
	const float Thick = (1.f - T) * (1.f - T) * 0.28f + 0.03f;
	const float Len = (TWO_PI * R / Segs) * 1.15f / 100.f;
	TArray<FTransform> X;
	X.SetNum(Segs);
	for (int32 i = 0; i < Segs; ++i)
	{
		const float A = TWO_PI * i / Segs;
		const FVector Dir(FMath::Cos(A), FMath::Sin(A), 0.f);
		X[i] = FTransform(FRotator(0.f, FMath::RadiansToDegrees(A) + 90.f, 0.f), Centre + Dir * R + FVector(0, 0, 6.f), FVector(Len, Thick, 0.12f * (1.f - T) + 0.02f));
	}
	Ring->BatchUpdateInstancesTransforms(0, X, true, true, true);
	if (T >= 1.f) Destroy();
}

void ScytheGore::Shockwave(UWorld* World, const FVector& FloorCenter, float Radius)
{
	if (!World) return;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AScytheShockwave* W = World->SpawnActor<AScytheShockwave>(AScytheShockwave::StaticClass(), FloorCenter, FRotator::ZeroRotator, SP))
	{
		W->Init(FloorCenter, Radius);
	}
}

void ScytheGore::SlashFlash(UWorld* World, const FVector& Center, const FVector& Dir, float Size)
{
	if (!World || !ScytheSession::Settings.bGore) return;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AScytheSlashFlash* F = World->SpawnActor<AScytheSlashFlash>(AScytheSlashFlash::StaticClass(), Center, FRotator::ZeroRotator, SP))
	{
		F->Init(Center, Dir, Size);
	}
}

bool ScytheGore::Sever(USkeletalMeshComponent* Body, uint8 Part, const FVector& SlashDir, float Power)
{
	if (!Body || !Body->GetWorld() || !ScytheSession::Settings.bGore) return false;

	const FPartDef& Def = PartDef(Part);
	const int32 RootIdx = FindBone(Body, Def.RootBone);
	const int32 TipIdx = FindBone(Body, Def.TipBone);
	if (RootIdx == INDEX_NONE || TipIdx == INDEX_NONE)
	{
		static bool bWarned = false;
		if (!bWarned)
		{
			bWarned = true;
			FString All;
			for (int32 i = 0; i < Body->GetNumBones(); ++i) All += Body->GetBoneName(i).ToString() + TEXT(" ");
			UE_LOG(LogTemp, Warning, TEXT("[ScytheGore] bones not found for part %d (%s -> %s). Bones: %s"), Part, Def.RootBone, Def.TipBone, *All);
		}
		return false;
	}

	const FName RootName = Body->GetBoneName(RootIdx);
	if (Body->IsBoneHiddenByName(RootName)) return false;

	const FVector Joint = Body->GetBoneLocation(RootName, EBoneSpaces::WorldSpace);
	FVector Tip = Body->GetBoneLocation(Body->GetBoneName(TipIdx), EBoneSpaces::WorldSpace);
	FVector Axis = Tip - Joint;
	float Len = Axis.Size();
	if (Len < 5.f)
	{
		Axis = Part == ScytheGore::Head ? FVector::UpVector : FVector::DownVector;
		Len = 40.f;
	}
	const bool bHead = (Part == ScytheGore::Head);
	const float Radius = bHead ? FMath::Clamp(Len * 0.5f, 9.f, 24.f) : FMath::Max(4.f, Len * Def.RadiusFrac);
	const FVector Dir = SlashDir.GetSafeNormal();

	// 1. the victim loses the part
	Body->HideBoneByName(RootName, PBO_None);

	// 2. a physical chunk flies off along the slash
	FVector Vel = Dir * FMath::FRandRange(380.f, 700.f) * Power + FVector(0.f, 0.f, FMath::FRandRange(220.f, 420.f) * Power);
	Vel += FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), 0.f);
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AScytheLimb* L = Body->GetWorld()->SpawnActor<AScytheLimb>(AScytheLimb::StaticClass(), Joint, FRotator::ZeroRotator, SP))
	{
		// devils are pink and purple, so their chunks take the flesh colour instead of the hero's suit
		const bool bDevilRig = FindBone(Body, TEXT("UpperArm_L")) != INDEX_NONE;
		const FLinearColor Col = bDevilRig ? (bHead ? FLinearColor(0.42f, 0.10f, 0.30f) : FLinearColor(0.30f, 0.08f, 0.26f)) : Def.Color;
		L->Init(Joint, bHead ? FVector::UpVector : Axis, Len * (bHead ? 1.f : 1.12f), Radius, Col, bHead, Vel, Part);
	}

	// 3. the stump pumps blood
	if (AScytheSpurt* S = Body->GetWorld()->SpawnActor<AScytheSpurt>(AScytheSpurt::StaticClass(), Joint, FRotator::ZeroRotator, SP))
	{
		const FVector Out = (bHead ? FVector::UpVector : Axis.GetSafeNormal()) + Dir * 0.5f;
		S->Init(Body, RootName, Out, Radius * (bHead ? 0.55f : 0.9f), bHead ? 2.4f : 1.9f);
	}

	// 4. the hit itself
	AScytheBloodDrop::Burst(Body->GetWorld(), Joint, Dir, bHead ? 26 : 18, 1.4f, 1.1f);
	SlashFlash(Body->GetWorld(), Joint, FVector::CrossProduct(Dir, FVector::UpVector).RotateAngleAxis(FMath::FRandRange(-35.f, 35.f), Dir), 260.f);
	return true;
}
