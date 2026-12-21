// Procedural devil models for the bosses. Everything is built from engine primitives (cube, sphere,
// cylinder, cone) and animated in code. Visual language: chainsaw limbs with scrolling teeth, saw-blade
// halos and hearts, leech-mouth hands, jaws crowded with teeth, gaunt over-long limbs, rib cages, horns.
// Units here are authored for a 180uu humanoid with the feet at z=0; the Visual root scales them by Size.

#include "ScytheBoss.h"
#include "ScytheArena.h"
#include "ScytheBlood.h"

#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RotationMatrix.h"

// ------------------------------------------------------------------ primitives

USceneComponent* AScytheBoss::MakePivot(USceneComponent* Parent, const FVector& Loc)
{
	USceneComponent* C = NewObject<USceneComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetupAttachment(Parent);
	C->RegisterComponent();
	C->SetRelativeLocation(Loc);
	return C;
}

UMaterialInterface* AScytheBoss::GetMat(const FLinearColor& Color, bool bGlow)
{
	auto Q = [](float V) { return static_cast<int64>(FMath::Clamp(V, 0.f, 50.f) * 40.f) & 0xFFFF; };
	const int64 Key = Q(Color.R) | (Q(Color.G) << 16) | (Q(Color.B) << 32) | (static_cast<int64>(bGlow ? 1 : 0) << 48);
	if (TObjectPtr<UMaterialInterface>* Found = MatCache.Find(Key))
	{
		return Found->Get();
	}

	UMaterialInterface* Result = nullptr;
	if (bGlow)
	{
		if (UMaterialInterface* Base = AScytheBloodDrop::GetBloodMaterial())
		{
			if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, this))
			{
				MID->SetVectorParameterValue(TEXT("Color"), Color);
				Result = MID;
			}
		}
	}
	if (!Result) Result = AScytheArena::ColorMat(Color);
	if (Result) MatCache.Add(Key, Result);
	return Result;
}

UStaticMeshComponent* AScytheBoss::MakePart(USceneComponent* Parent, const TCHAR* ShapeName, const FVector& Loc, const FVector& SizeUU, const FRotator& Rot, const FLinearColor& Color, bool bGlow)
{
	UStaticMesh* ShapeMesh = AScytheArena::Shape(ShapeName);
	if (!ShapeMesh) return nullptr;

	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(ShapeMesh);
	C->SetupAttachment(Parent);
	C->RegisterComponent();
	C->SetRelativeLocation(Loc);
	C->SetRelativeRotation(Rot);
	C->SetRelativeScale3D(SizeUU / 100.0);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(true);
	if (UMaterialInterface* M = GetMat(Color, bGlow)) C->SetMaterial(0, M);

	VisualParts.Add(C);
	return C;
}

// A bone / limb segment from A to B. Cones put their tip at B.
UStaticMeshComponent* AScytheBoss::Bone(USceneComponent* P, const FVector& A, const FVector& B, float Thick, const FLinearColor& C, bool bGlow, const TCHAR* ShapeName)
{
	const FVector D = B - A;
	const float Len = static_cast<float>(D.Size());
	if (Len < 0.5f) return nullptr;
	const FRotator Rot = FRotationMatrix::MakeFromZ(D).Rotator();
	return MakePart(P, ShapeName, (A + B) * 0.5f, FVector(Thick, Thick, Len), Rot, C, bGlow);
}

// ------------------------------------------------------------------ face parts

void AScytheBoss::AddTeeth(USceneComponent* P, const FVector& Center, float Width, int32 Count, float Len, float Thick, bool bHang, int32 Seed)
{
	FRandomStream R(Seed);
	for (int32 i = 0; i < Count; ++i)
	{
		const float Y = -Width * 0.5f + (i + 0.5f) * Width / Count;
		const float L = Len * R.FRandRange(0.6f, 1.2f);
		MakePart(P, TEXT("Cone"), Center + FVector(0.f, Y, bHang ? -L * 0.5f : L * 0.5f), FVector(Thick, Thick, L),
			bHang ? FRotator(180.f, 0.f, 0.f) : FRotator::ZeroRotator, CTooth, false);
	}
}

// A mouth: glowing throat plus an upper and lower row of teeth. Faces +X.
void AScytheBoss::AddMouth(USceneComponent* P, const FVector& Center, float Width, float Gap, int32 Count, float Len, float Thick, int32 Seed)
{
	MakePart(P, TEXT("Cube"), Center + FVector(-Thick * 0.4f, 0.f, 0.f), FVector(Thick * 1.4f, Width * 1.02f, Gap + Len * 0.5f), FRotator::ZeroRotator, CAccent * 0.55f, true);
	AddTeeth(P, Center + FVector(0.f, 0.f, Gap * 0.5f), Width, Count, Len, Thick, true, Seed);
	AddTeeth(P, Center + FVector(0.f, 0.f, -Gap * 0.5f), Width, Count - 1, Len * 0.9f, Thick, false, Seed + 7);
}

void AScytheBoss::AddEye(USceneComponent* P, const FVector& Loc, float EyeSize)
{
	MakePart(P, TEXT("Sphere"), Loc - FVector(EyeSize * 0.15f, 0.f, 0.f), FVector(EyeSize * 1.7f), FRotator::ZeroRotator, CDark * 0.3f, false); // socket
	MakePart(P, TEXT("Sphere"), Loc + FVector(EyeSize * 0.15f, 0.f, 0.f), FVector(EyeSize * 1.15f), FRotator::ZeroRotator, CAccent, true);       // burning iris
}

// ------------------------------------------------------------------ chainsaw / saw parts

// A chainsaw bar. Starts at Start, extends along Dir. The teeth scroll along it (AnimateExtras).
void AScytheBoss::AddChainBar(USceneComponent* P, const FVector& Start, const FVector& Dir, float Len, float Width, const FLinearColor& BodyCol, float Speed)
{
	USceneComponent* Piv = MakePivot(P, Start);
	Piv->SetRelativeRotation(FRotationMatrix::MakeFromZ(-Dir).Rotator()); // the bar extends along local -Z

	MakePart(Piv, TEXT("Cube"), FVector(0.f, 0.f, -Len * 0.5f), FVector(Width * 0.34f, Width, Len), FRotator::ZeroRotator, BodyCol, false);
	MakePart(Piv, TEXT("Sphere"), FVector(0.f, 0.f, -Len), FVector(Width * 0.34f, Width, Width), FRotator::ZeroRotator, BodyCol, false);
	MakePart(Piv, TEXT("Cube"), FVector(Width * 0.18f, 0.f, -Len * 0.5f), FVector(Width * 0.08f, Width * 0.35f, Len * 0.96f), FRotator::ZeroRotator, CAccent * 0.5f, true); // blood groove
	MakePart(Piv, TEXT("Cylinder"), FVector(0.f, 0.f, 0.f), FVector(Width * 1.25f, Width * 1.25f, Width * 0.5f), FRotator(0.f, 0.f, 90.f), CDark * 1.5f, false); // motor housing

	FChainAnim A;
	A.Spacing = FMath::Max(6.f, Width * 0.55f);
	A.Count = FMath::Max(3, static_cast<int32>(Len / A.Spacing));
	A.Speed = Speed;
	for (int32 i = 0; i < A.Count; ++i)
	{
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			// diamond-shaped teeth read as saw teeth from any angle
			UStaticMeshComponent* T = MakePart(Piv, TEXT("Cube"), FVector(0.f, Side * Width * 0.56f, -i * A.Spacing),
				FVector(Width * 0.3f, Width * 0.34f, Width * 0.34f), FRotator(0.f, 0.f, 45.f), CSteel, false);
			if (T)
			{
				A.Teeth.Add(T);
				A.Index.Add(i);
			}
		}
	}
	ChainAnims.Add(A);
}

// A circular saw disc facing +X that spins about X.
void AScytheBoss::AddSawDisc(USceneComponent* P, const FVector& Center, float Radius, int32 TeethCount, const FLinearColor& DiscCol, float Speed)
{
	USceneComponent* Piv = MakePivot(P, Center);
	MakePart(Piv, TEXT("Cylinder"), FVector::ZeroVector, FVector(Radius * 2.f, Radius * 2.f, Radius * 0.1f), FRotator(90.f, 0.f, 0.f), DiscCol, false);
	MakePart(Piv, TEXT("Cylinder"), FVector(Radius * 0.04f, 0.f, 0.f), FVector(Radius * 0.9f, Radius * 0.9f, Radius * 0.14f), FRotator(90.f, 0.f, 0.f), CAccent * 0.6f, true);
	MakePart(Piv, TEXT("Sphere"), FVector(Radius * 0.06f, 0.f, 0.f), FVector(Radius * 0.34f), FRotator::ZeroRotator, CAccent, true);
	for (int32 i = 0; i < TeethCount; ++i)
	{
		const float Ang = 360.f * i / TeethCount;
		const float Rad = FMath::DegreesToRadians(Ang);
		MakePart(Piv, TEXT("Cube"), FVector(0.f, FMath::Cos(Rad) * Radius, FMath::Sin(Rad) * Radius),
			FVector(Radius * 0.12f, Radius * 0.22f, Radius * 0.22f), FRotator(0.f, 0.f, Ang + 45.f), CSteel, false);
	}
	FSpinAnim S;
	S.Pivot = Piv;
	S.Speed = Speed;
	SpinAnims.Add(S);
}

// ------------------------------------------------------------------ organic parts

// Returns the last pivot so something can be attached to the tip.
USceneComponent* AScytheBoss::AddTentacle(USceneComponent* P, const FVector& Origin, const FRotator& BaseRot, float Len, int32 Segs, float Thick, const FLinearColor& Col, float PhaseOffset, float Amp, float Curl, bool bTipGlow)
{
	USceneComponent* Cur = MakePivot(P, Origin);
	Cur->SetRelativeRotation(BaseRot);

	FTentacleAnim T;
	T.Base = BaseRot;
	T.Phase = PhaseOffset;
	T.Amp = Amp;
	T.Curl = Curl;

	const float SegLen = Len / Segs;
	for (int32 s = 0; s < Segs; ++s)
	{
		const float Th = Thick * (1.f - 0.7f * s / Segs);
		MakePart(Cur, TEXT("Cylinder"), FVector(0.f, 0.f, -SegLen * 0.5f), FVector(Th, Th, SegLen * 1.08f), FRotator::ZeroRotator, Col, false);
		MakePart(Cur, TEXT("Sphere"), FVector::ZeroVector, FVector(Th * 1.15f), FRotator::ZeroRotator, Col, false);
		T.Segs.Add(Cur);
		USceneComponent* Next = MakePivot(Cur, FVector(0.f, 0.f, -SegLen));
		if (s + 1 < Segs) Next->SetRelativeRotation(FRotator(Curl, 0.f, 0.f));
		Cur = Next;
	}
	if (bTipGlow)
	{
		MakePart(Cur, TEXT("Cone"), FVector(0.f, 0.f, -Thick * 0.8f), FVector(Thick * 0.7f, Thick * 0.7f, Thick * 2.f), FRotator(180.f, 0.f, 0.f), CAccent, true);
	}
	TentacleAnims.Add(T);
	return Cur;
}

// A toothed circular mouth (a leech). Facing = direction the mouth opens towards.
void AScytheBoss::AddLeechMouth(USceneComponent* P, const FVector& Loc, float Radius, int32 TeethCount, const FVector& Facing)
{
	USceneComponent* Piv = MakePivot(P, Loc);
	Piv->SetRelativeRotation(FRotationMatrix::MakeFromZ(Facing).Rotator()); // local +Z = opening direction

	MakePart(Piv, TEXT("Cylinder"), FVector(0.f, 0.f, -Radius * 0.05f), FVector(Radius * 2.5f, Radius * 2.5f, Radius * 0.3f), FRotator::ZeroRotator, CBody * 1.2f, false); // lip
	MakePart(Piv, TEXT("Cylinder"), FVector(0.f, 0.f, Radius * 0.05f), FVector(Radius * 2.0f, Radius * 2.0f, Radius * 0.2f), FRotator::ZeroRotator, CAccent * 0.6f, true); // throat
	for (int32 i = 0; i < TeethCount; ++i)
	{
		const float Rad = FMath::DegreesToRadians(360.f * i / TeethCount);
		const FVector Pos(FMath::Cos(Rad) * Radius * 0.88f, FMath::Sin(Rad) * Radius * 0.88f, Radius * 0.1f);
		const FVector Tip(0.f, 0.f, Radius * 0.55f);
		const FVector D = (Tip - Pos).GetSafeNormal();
		const float L = Radius * 0.6f;
		MakePart(Piv, TEXT("Cone"), Pos + D * (L * 0.5f), FVector(Radius * 0.2f, Radius * 0.2f, L), FRotationMatrix::MakeFromZ(D).Rotator(), CTooth, false);
	}
}

void AScytheBoss::AddRibs(USceneComponent* P, float Z0, int32 Count, float Spread)
{
	MakePart(P, TEXT("Cube"), FVector(2.f, 0.f, Z0 + Count * 4.f), FVector(8.f, Spread * 1.5f, Count * 8.f), FRotator::ZeroRotator, CAccent * 0.45f, true); // glowing cavity
	for (int32 i = 0; i < Count; ++i)
	{
		const float Z = Z0 + i * 8.f;
		const float W = Spread * (1.f - 0.07f * FMath::Abs(i - Count * 0.4f));
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			Bone(P, FVector(-8.f, 0.f, Z), FVector(14.f, Side * W, Z - 2.f), 4.5f, CBone);
			Bone(P, FVector(14.f, Side * W, Z - 2.f), FVector(22.f, Side * W * 0.15f, Z - 5.f), 4.f, CBone);
		}
	}
	Bone(P, FVector(-8.f, 0.f, Z0 - 6.f), FVector(-8.f, 0.f, Z0 + Count * 8.f + 4.f), 7.f, CBone); // spine
}

void AScytheBoss::AddChainLine(USceneComponent* P, const FVector& A, const FVector& B, float LinkSize, const FLinearColor& Col)
{
	const FVector D = B - A;
	const float Dist = static_cast<float>(D.Size());
	const int32 N = FMath::Max(2, static_cast<int32>(Dist / (LinkSize * 0.75f)));
	FRotator Base = FRotationMatrix::MakeFromZ(D).Rotator();
	for (int32 i = 0; i <= N; ++i)
	{
		FRotator R = Base;
		R.Roll += (i & 1) ? 90.f : 0.f;
		MakePart(P, TEXT("Cube"), A + D * (static_cast<float>(i) / N), FVector(LinkSize * 0.55f, LinkSize * 0.22f, LinkSize), R, Col, false);
	}
}

// ------------------------------------------------------------------ the bosses

void AScytheBoss::BuildVisuals()
{
	Visual = MakePivot(GetCapsuleComponent(), FVector(0.f, 0.f, -90.f * Size));
	Visual->SetRelativeScale3D(FVector(Size));

	static const FLinearColor Body[5]   = { FLinearColor(0.20f, 0.03f, 0.03f), FLinearColor(0.30f, 0.03f, 0.11f), FLinearColor(0.15f, 0.14f, 0.17f), FLinearColor(0.045f, 0.05f, 0.07f), FLinearColor(0.035f, 0.01f, 0.07f) };
	static const FLinearColor Accent[5] = { FLinearColor(3.f, 0.12f, 0.06f),   FLinearColor(3.f, 0.08f, 0.55f),   FLinearColor(3.f, 1.3f, 0.35f),    FLinearColor(2.6f, 0.12f, 0.12f),  FLinearColor(1.8f, 0.2f, 4.f) };
	CBody = Body[BossId];
	CDark = CBody * 0.45f;
	CAccent = Accent[BossId];
	CBone = FLinearColor(0.72f, 0.66f, 0.56f);
	CTooth = FLinearColor(0.92f, 0.88f, 0.78f);
	CSteel = FLinearColor(0.5f, 0.52f, 0.58f);

	// every boss shares these pivots so the generic animation can pose them
	LegPivotL = MakePivot(Visual, FVector(0.f, -18.f, 94.f));
	LegPivotR = MakePivot(Visual, FVector(0.f, 18.f, 94.f));

	if (BossId == 1 && LoadSkeletalVisuals()) return;

	switch (BossId)
	{
	case 0: BuildGorewarden(); break;
	case 1: BuildLeechQueen(); break;
	case 2: BuildBellringer(); break;
	case 3: BuildStalker(); break;
	default: BuildAbyssalScythe(); break;
	}
}

// ---- 0: GOREWARDEN - hunched butcher, chainsaw-cleaver arms, saw in the chest, split maw -----------
void AScytheBoss::BuildGorewarden()
{
	USceneComponent* V = Visual;
	LegPivotL->SetRelativeLocation(FVector(0.f, -30.f, 88.f));
	LegPivotR->SetRelativeLocation(FVector(0.f, 30.f, 88.f));

	// thick stomping legs with bone spurs
	for (USceneComponent* Leg : { LegPivotL.Get(), LegPivotR.Get() })
	{
		Bone(Leg, FVector(0.f, 0.f, 0.f), FVector(6.f, 0.f, -44.f), 32.f, CBody);
		MakePart(Leg, TEXT("Sphere"), FVector(6.f, 0.f, -44.f), FVector(30.f), FRotator::ZeroRotator, CDark, false);
		Bone(Leg, FVector(10.f, 0.f, -42.f), FVector(32.f, 0.f, -34.f), 9.f, CBone, false, TEXT("Cone")); // knee spur
		Bone(Leg, FVector(6.f, 0.f, -44.f), FVector(0.f, 0.f, -84.f), 25.f, CBody);
		MakePart(Leg, TEXT("Cube"), FVector(14.f, 0.f, -86.f), FVector(50.f, 32.f, 12.f), FRotator::ZeroRotator, CDark, false);
		for (int32 c = -1; c <= 1; ++c) Bone(Leg, FVector(36.f, 9.f * c, -86.f), FVector(52.f, 11.f * c, -86.f), 7.f, CBone, false, TEXT("Cone"));
	}

	// belly, chest, shoulders
	MakePart(V, TEXT("Sphere"), FVector(2.f, 0.f, 102.f), FVector(88.f, 98.f, 72.f), FRotator::ZeroRotator, CBody, false);
	MakePart(V, TEXT("Sphere"), FVector(10.f, 0.f, 140.f), FVector(82.f, 132.f, 76.f), FRotator::ZeroRotator, CBody, false);
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		MakePart(V, TEXT("Sphere"), FVector(0.f, Side * 66.f, 152.f), FVector(54.f), FRotator::ZeroRotator, CDark, false);
		for (int32 k = 0; k < 3; ++k) Bone(V, FVector(0.f, Side * (60.f + k * 6.f), 160.f), FVector(-4.f - k * 6.f, Side * (74.f + k * 12.f), 188.f + k * 4.f), 9.f, CBone, false, TEXT("Cone"));
	}
	// butcher's apron stitched from skin
	MakePart(V, TEXT("Cube"), FVector(44.f, 0.f, 100.f), FVector(6.f, 66.f, 82.f), FRotator(0.f, 0.f, 0.f), FLinearColor(0.28f, 0.02f, 0.02f), false);
	for (int32 i = 0; i < 4; ++i) MakePart(V, TEXT("Cube"), FVector(48.f, 0.f, 70.f + i * 18.f), FVector(2.f, 68.f, 3.f), FRotator::ZeroRotator, CBone, false);
	// the saw in his chest
	AddSawDisc(V, FVector(52.f, 0.f, 142.f), 26.f, 12, CSteel, 420.f);
	// spine spikes
	for (int32 i = 0; i < 7; ++i)
	{
		const float Z = 96.f + i * 15.f;
		Bone(V, FVector(-38.f, 0.f, Z), FVector(-64.f - (i % 2) * 8.f, 0.f, Z + 22.f), 12.f, CBone, false, TEXT("Cone"));
	}
	// pull-cord with a ring handle hanging off his back
	Bone(V, FVector(-40.f, 40.f, 160.f), FVector(-60.f, 52.f, 100.f), 3.f, CBone);
	MakePart(V, TEXT("Cylinder"), FVector(-60.f, 52.f, 94.f), FVector(16.f, 16.f, 3.f), FRotator(90.f, 0.f, 0.f), CSteel, false);

	// head: low and wide, huge mouth, three burning eyes, saw crest
	HeadPivot = MakePivot(V, FVector(30.f, 0.f, 176.f));
	MakePart(HeadPivot, TEXT("Sphere"), FVector::ZeroVector, FVector(54.f, 66.f, 50.f), FRotator::ZeroRotator, CBody, false);
	MakePart(HeadPivot, TEXT("Cube"), FVector(14.f, 0.f, 14.f), FVector(38.f, 64.f, 9.f), FRotator::ZeroRotator, CDark, false); // heavy brow
	AddEye(HeadPivot, FVector(26.f, 0.f, 8.f), 10.f);
	AddEye(HeadPivot, FVector(22.f, -20.f, 5.f), 6.f);
	AddEye(HeadPivot, FVector(22.f, 20.f, 5.f), 6.f);
	MakePart(HeadPivot, TEXT("Cube"), FVector(18.f, 0.f, -26.f), FVector(36.f, 56.f, 10.f), FRotator::ZeroRotator, CDark, false); // jaw
	AddMouth(HeadPivot, FVector(26.f, 0.f, -14.f), 58.f, 14.f, 11, 16.f, 5.5f, 11);
	AddSawDisc(HeadPivot, FVector(-4.f, 0.f, 36.f), 20.f, 9, CSteel, 600.f);
	for (int32 Side = -1; Side <= 1; Side += 2)
		Bone(HeadPivot, FVector(-6.f, Side * 24.f, 16.f), FVector(-20.f, Side * 40.f, 54.f), 11.f, CDark * 2.f, false, TEXT("Cone"));

	// arms: stubby upper arm, then a giant chainsaw bar where the forearm should be
	ArmPivotL = MakePivot(V, FVector(0.f, -72.f, 152.f));
	ArmPivotR = MakePivot(V, FVector(0.f, 72.f, 152.f));
	for (USceneComponent* Arm : { ArmPivotL.Get(), ArmPivotR.Get() })
	{
		Bone(Arm, FVector::ZeroVector, FVector(0.f, 0.f, -50.f), 28.f, CBody);
		MakePart(Arm, TEXT("Sphere"), FVector(0.f, 0.f, -50.f), FVector(34.f), FRotator::ZeroRotator, CDark, false);
	}
	AddChainBar(ArmPivotL, FVector(0.f, 0.f, -50.f), FVector(0.f, 0.f, -1.f), 135.f, 32.f, CDark * 1.6f, 240.f);
	AddChainBar(ArmPivotR, FVector(0.f, 0.f, -50.f), FVector(0.f, 0.f, -1.f), 185.f, 40.f, CDark * 1.6f, 280.f);
	WeaponPivot = MakePivot(ArmPivotR, FVector(0.f, 0.f, -235.f));

	EyeLight->SetRelativeLocation(FVector(70.f, 0.f, 175.f) * Size);
}

// ---- 1: LEECH QUEEN - lanky, flesh gown, leech-mouth hands and chest, hair of tendrils -----------------
void AScytheBoss::BuildLeechQueen()
{
	USceneComponent* V = Visual;

	// gown of flesh with ragged strips
	MakePart(V, TEXT("Cone"), FVector(0.f, 0.f, 62.f), FVector(112.f, 112.f, 124.f), FRotator::ZeroRotator, CBody, false);
	MakePart(V, TEXT("Cylinder"), FVector(0.f, 0.f, 7.f), FVector(128.f, 128.f, 14.f), FRotator::ZeroRotator, CDark, false);
	for (int32 i = 0; i < 14; ++i)
	{
		const float Ang = i * (360.f / 14.f);
		const float Rad = FMath::DegreesToRadians(Ang);
		MakePart(V, TEXT("Cube"), FVector(FMath::Cos(Rad) * 62.f, FMath::Sin(Rad) * 62.f, 22.f), FVector(3.f, 14.f, 38.f + (i % 3) * 8.f), FRotator(0.f, Ang, 0.f), CAccent * (i % 2 ? 0.3f : 0.12f), i % 2 == 0);
	}

	// torso & neck
	Bone(V, FVector(0.f, 0.f, 112.f), FVector(0.f, 0.f, 150.f), 30.f, CBody);
	MakePart(V, TEXT("Cube"), FVector(0.f, 0.f, 150.f), FVector(32.f, 46.f, 54.f), FRotator::ZeroRotator, CBody, false);
	AddLeechMouth(V, FVector(18.f, 0.f, 160.f), 9.f, 10, FVector(1.f, 0.f, 0.1f));
	AddLeechMouth(V, FVector(18.f, -13.f, 140.f), 6.5f, 9, FVector(1.f, -0.2f, 0.f));
	AddLeechMouth(V, FVector(18.f, 13.f, 140.f), 6.5f, 9, FVector(1.f, 0.2f, 0.f));
	Bone(V, FVector(0.f, 0.f, 172.f), FVector(8.f, 0.f, 208.f), 13.f, CBody);

	// head: elongated, too many eyes, a grin that splits the face
	HeadPivot = MakePivot(V, FVector(10.f, 0.f, 218.f));
	MakePart(HeadPivot, TEXT("Sphere"), FVector::ZeroVector, FVector(34.f, 34.f, 52.f), FRotator::ZeroRotator, CBody, false);
	AddEye(HeadPivot, FVector(14.f, -9.f, 12.f), 7.f);
	AddEye(HeadPivot, FVector(14.f, 9.f, 12.f), 7.f);
	AddEye(HeadPivot, FVector(13.f, -5.f, 24.f), 3.5f);
	AddEye(HeadPivot, FVector(13.f, 5.f, 24.f), 3.5f);
	AddEye(HeadPivot, FVector(12.f, -13.f, 22.f), 3.f);
	AddEye(HeadPivot, FVector(12.f, 13.f, 22.f), 3.f);
	AddMouth(HeadPivot, FVector(14.f, 0.f, -9.f), 32.f, 7.f, 16, 9.f, 2.4f, 21);

	// hair: a mass of tendrils falling behind her
	for (int32 i = 0; i < 9; ++i)
	{
		const float Ang = FMath::DegreesToRadians(i * 40.f);
		const FVector Dir = FVector(FMath::Cos(Ang) * 0.5f - 0.55f, FMath::Sin(Ang) * 0.95f, -0.55f).GetSafeNormal();
		AddTentacle(HeadPivot, FVector(-4.f + FMath::Cos(Ang) * 10.f, FMath::Sin(Ang) * 10.f, 20.f), FRotationMatrix::MakeFromZ(-Dir).Rotator(), 105.f, 5, 7.f, CBody * 0.8f, i * 0.8f, 9.f, -6.f, i % 3 == 0);
	}

	// absurdly long arms ending in leech mouths
	ArmPivotL = MakePivot(V, FVector(0.f, -28.f, 176.f));
	ArmPivotR = MakePivot(V, FVector(0.f, 28.f, 176.f));
	for (USceneComponent* Arm : { ArmPivotL.Get(), ArmPivotR.Get() })
	{
		Bone(Arm, FVector::ZeroVector, FVector(0.f, 0.f, -72.f), 13.f, CBody);
		MakePart(Arm, TEXT("Sphere"), FVector(0.f, 0.f, -72.f), FVector(17.f), FRotator::ZeroRotator, CDark, false);
		Bone(Arm, FVector(0.f, 0.f, -72.f), FVector(3.f, 0.f, -138.f), 10.f, CBody);
		AddLeechMouth(Arm, FVector(3.f, 0.f, -146.f), 13.f, 12, FVector(0.f, 0.f, -1.f));
	}
	WeaponPivot = MakePivot(ArmPivotR, FVector(3.f, 0.f, -150.f));

	// back tendrils ending in more mouths
	ExtraPivot = MakePivot(V, FVector(-16.f, 0.f, 168.f));
	for (int32 i = 0; i < 4; ++i)
	{
		const float Y = (i - 1.5f) * 0.8f;
		const FVector Dir = FVector(-0.8f, Y, 0.55f).GetSafeNormal();
		USceneComponent* Tip = AddTentacle(ExtraPivot, FVector(0.f, (i - 1.5f) * 14.f, 0.f), FRotationMatrix::MakeFromZ(-Dir).Rotator(), 150.f, 6, 13.f, CBody, i * 1.3f, 7.f, 11.f, false);
		AddLeechMouth(Tip, FVector(0.f, 0.f, -6.f), 10.f, 10, FVector(0.f, 0.f, -1.f));
	}

	EyeLight->SetRelativeLocation(FVector(40.f, 0.f, 215.f) * Size);
}

// ---- 2: HOLLOW BELLRINGER - the lower body is a bell whose rim is a ring of teeth -----------------------
void AScytheBoss::BuildBellringer()
{
	USceneComponent* V = Visual;

	ExtraPivot = MakePivot(V, FVector(0.f, 0.f, 98.f)); // the bell sways
	MakePart(ExtraPivot, TEXT("Cone"), FVector(0.f, 0.f, -46.f), FVector(160.f, 160.f, 104.f), FRotator::ZeroRotator, CBody, false);
	MakePart(ExtraPivot, TEXT("Cylinder"), FVector(0.f, 0.f, -86.f), FVector(166.f, 166.f, 14.f), FRotator::ZeroRotator, CDark * 1.4f, false);
	for (int32 b = 0; b < 3; ++b)
	{
		const float H = 20.f + b * 26.f;
		const float R = 80.f * (1.f - H / 104.f);
		MakePart(ExtraPivot, TEXT("Cylinder"), FVector(0.f, 0.f, -98.f + H), FVector(R * 2.f + 4.f, R * 2.f + 4.f, 5.f), FRotator::ZeroRotator, CAccent * 0.5f, true);
	}
	for (int32 i = 0; i < 18; ++i) // the rim is a ring of fangs
	{
		const float Rad = FMath::DegreesToRadians(i * 20.f);
		MakePart(ExtraPivot, TEXT("Cone"), FVector(FMath::Cos(Rad) * 74.f, FMath::Sin(Rad) * 74.f, -98.f), FVector(11.f, 11.f, 30.f + (i % 2) * 8.f), FRotator(180.f, 0.f, 0.f), CTooth, false);
	}
	MakePart(ExtraPivot, TEXT("Sphere"), FVector(0.f, 0.f, -100.f), FVector(26.f), FRotator::ZeroRotator, CAccent, true); // clapper

	// emaciated torso: ribs lit from inside, wrapped in chains
	AddRibs(V, 104.f, 7, 26.f);
	AddChainLine(V, FVector(20.f, -26.f, 158.f), FVector(20.f, 26.f, 104.f), 12.f, CSteel);
	AddChainLine(V, FVector(20.f, 26.f, 158.f), FVector(20.f, -26.f, 104.f), 12.f, CSteel);
	Bone(V, FVector(-8.f, 0.f, 160.f), FVector(0.f, 0.f, 178.f), 11.f, CBone);

	// head: a small bell with a slit grin and one huge eye, crowned with nails
	HeadPivot = MakePivot(V, FVector(2.f, 0.f, 192.f));
	MakePart(HeadPivot, TEXT("Cone"), FVector(0.f, 0.f, 2.f), FVector(58.f, 58.f, 60.f), FRotator::ZeroRotator, CBody, false);
	MakePart(HeadPivot, TEXT("Cylinder"), FVector(0.f, 0.f, -26.f), FVector(62.f, 62.f, 7.f), FRotator::ZeroRotator, CDark * 1.4f, false);
	AddEye(HeadPivot, FVector(18.f, 0.f, 10.f), 11.f);
	AddEye(HeadPivot, FVector(15.f, -13.f, 2.f), 4.f);
	AddEye(HeadPivot, FVector(15.f, 13.f, 2.f), 4.f);
	AddMouth(HeadPivot, FVector(20.f, 0.f, -12.f), 36.f, 6.f, 12, 9.f, 3.f, 31);
	for (int32 i = 0; i < 10; ++i)
	{
		const float Rad = FMath::DegreesToRadians(i * 36.f);
		MakePart(HeadPivot, TEXT("Cone"), FVector(FMath::Cos(Rad) * 13.f, FMath::Sin(Rad) * 13.f, 36.f), FVector(4.f, 4.f, 24.f + (i % 2) * 8.f), FRotator::ZeroRotator, CSteel, false);
	}

	// long skeletal arms with hook fingers; the right drags a spiked bell on a chain
	ArmPivotL = MakePivot(V, FVector(0.f, -38.f, 160.f));
	ArmPivotR = MakePivot(V, FVector(0.f, 38.f, 160.f));
	for (USceneComponent* Arm : { ArmPivotL.Get(), ArmPivotR.Get() })
	{
		Bone(Arm, FVector::ZeroVector, FVector(0.f, 0.f, -78.f), 11.f, CBone);
		MakePart(Arm, TEXT("Sphere"), FVector(0.f, 0.f, -78.f), FVector(15.f), FRotator::ZeroRotator, CBone, false);
		Bone(Arm, FVector(0.f, 0.f, -78.f), FVector(5.f, 0.f, -146.f), 9.f, CBone);
		for (int32 f = -2; f <= 1; ++f) Bone(Arm, FVector(5.f, 4.f * f + 2.f, -146.f), FVector(12.f, 5.f * f + 2.5f, -182.f), 5.f, CBone, false, TEXT("Cone"));
	}
	WeaponPivot = MakePivot(ArmPivotR, FVector(5.f, 0.f, -150.f));
	AddChainLine(WeaponPivot, FVector::ZeroVector, FVector(0.f, 0.f, -84.f), 11.f, CSteel);
	MakePart(WeaponPivot, TEXT("Sphere"), FVector(0.f, 0.f, -112.f), FVector(50.f), FRotator::ZeroRotator, CSteel, false);
	MakePart(WeaponPivot, TEXT("Cylinder"), FVector(0.f, 0.f, -112.f), FVector(54.f, 54.f, 6.f), FRotator::ZeroRotator, CAccent, true);
	for (int32 i = 0; i < 12; ++i)
	{
		const float Ang = FMath::DegreesToRadians(i * 30.f);
		const float Elev = (i % 3 - 1) * 0.6f;
		const FVector Dir = FVector(FMath::Cos(Ang), FMath::Sin(Ang), Elev).GetSafeNormal();
		Bone(WeaponPivot, FVector(0.f, 0.f, -112.f) + Dir * 22.f, FVector(0.f, 0.f, -112.f) + Dir * 46.f, 10.f, CSteel * 0.9f, false, TEXT("Cone"));
	}

	EyeLight->SetRelativeLocation(FVector(46.f, 0.f, 195.f) * Size);
}

// ---- 3: RAIN STALKER - digitigrade predator, blade claws, long fanged snout, bone antlers ------------------
void AScytheBoss::BuildStalker()
{
	USceneComponent* V = Visual;
	LegPivotL->SetRelativeLocation(FVector(0.f, -15.f, 100.f));
	LegPivotR->SetRelativeLocation(FVector(0.f, 15.f, 100.f));

	// reverse-knee legs
	for (USceneComponent* Leg : { LegPivotL.Get(), LegPivotR.Get() })
	{
		Bone(Leg, FVector::ZeroVector, FVector(26.f, 0.f, -46.f), 19.f, CBody);
		MakePart(Leg, TEXT("Sphere"), FVector(26.f, 0.f, -46.f), FVector(18.f), FRotator::ZeroRotator, CDark, false);
		Bone(Leg, FVector(26.f, 0.f, -46.f), FVector(-8.f, 0.f, -92.f), 13.f, CBody);
		Bone(Leg, FVector(-8.f, 0.f, -92.f), FVector(16.f, 0.f, -102.f), 10.f, CDark);
		for (int32 c = -1; c <= 1; ++c) Bone(Leg, FVector(16.f, 4.f * c, -102.f), FVector(32.f, 7.f * c, -102.f), 5.f, CBone, false, TEXT("Cone"));
	}

	// hunched body with a ridge of spines
	MakePart(V, TEXT("Sphere"), FVector(0.f, 0.f, 100.f), FVector(32.f, 38.f, 28.f), FRotator::ZeroRotator, CBody, false);
	Bone(V, FVector(0.f, 0.f, 100.f), FVector(16.f, 0.f, 134.f), 22.f, CBody);
	MakePart(V, TEXT("Sphere"), FVector(28.f, 0.f, 152.f), FVector(44.f, 58.f, 48.f), FRotator::ZeroRotator, CBody, false);
	for (int32 i = 0; i < 8; ++i)
	{
		const float T = i / 7.f;
		const FVector P0 = FVector(FMath::Lerp(2.f, 22.f, T) - 12.f, 0.f, FMath::Lerp(106.f, 168.f, T));
		Bone(V, P0, P0 + FVector(-26.f, 0.f, 20.f), 8.f, CBone, false, TEXT("Cone"));
	}
	for (int32 i = 0; i < 4; ++i) MakePart(V, TEXT("Cube"), FVector(44.f, 0.f, 138.f + i * 9.f), FVector(3.f, 40.f, 3.f), FRotator::ZeroRotator, CAccent * 0.5f, true); // glowing rib scars
	Bone(V, FVector(36.f, 0.f, 164.f), FVector(60.f, 0.f, 176.f), 13.f, CBody);

	// head: long fanged snout, four eyes, swept-back antlers
	HeadPivot = MakePivot(V, FVector(64.f, 0.f, 178.f));
	MakePart(HeadPivot, TEXT("Sphere"), FVector(12.f, 0.f, 0.f), FVector(74.f, 30.f, 30.f), FRotator::ZeroRotator, CBody, false);
	MakePart(HeadPivot, TEXT("Cube"), FVector(14.f, 0.f, -14.f), FVector(52.f, 22.f, 6.f), FRotator(-8.f, 0.f, 0.f), CDark, false); // dropped jaw
	AddEye(HeadPivot, FVector(8.f, -12.f, 6.f), 6.f);
	AddEye(HeadPivot, FVector(8.f, 12.f, 6.f), 6.f);
	AddEye(HeadPivot, FVector(22.f, -10.f, 9.f), 3.5f);
	AddEye(HeadPivot, FVector(22.f, 10.f, 9.f), 3.5f);
	AddMouth(HeadPivot, FVector(44.f, 0.f, -6.f), 22.f, 11.f, 9, 11.f, 3.2f, 41);
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		for (int32 k = 0; k < 3; ++k)
			Bone(HeadPivot, FVector(0.f, Side * 8.f, 12.f), FVector(-34.f - k * 10.f, Side * (22.f + k * 12.f), 26.f + k * 16.f), 5.f, CBone, false, TEXT("Cone"));
	}

	// long arms ending in three blade claws with serrated edges
	ArmPivotL = MakePivot(V, FVector(30.f, -32.f, 156.f));
	ArmPivotR = MakePivot(V, FVector(30.f, 32.f, 156.f));
	for (USceneComponent* Arm : { ArmPivotL.Get(), ArmPivotR.Get() })
	{
		Bone(Arm, FVector::ZeroVector, FVector(0.f, 0.f, -64.f), 13.f, CBody);
		MakePart(Arm, TEXT("Sphere"), FVector(0.f, 0.f, -64.f), FVector(16.f), FRotator::ZeroRotator, CDark, false);
		Bone(Arm, FVector(0.f, 0.f, -64.f), FVector(4.f, 0.f, -128.f), 10.f, CBody);
		for (int32 b = -1; b <= 1; ++b)
		{
			const FVector A(4.f, 6.f * b, -130.f);
			const FVector B(12.f, 9.f * b, -222.f);
			Bone(Arm, A, B, 7.f, FLinearColor(0.7f, 0.72f, 0.78f), false, TEXT("Cone"));
			for (int32 s = 1; s <= 5; ++s) // serrations
			{
				const FVector Pt = FMath::Lerp(A, B, s / 6.f) + FVector(0.f, 4.f * (b == 0 ? 1.f : b), 0.f);
				MakePart(Arm, TEXT("Cube"), Pt, FVector(3.f, 4.f, 4.f), FRotator(0.f, 0.f, 45.f), CSteel, false);
			}
		}
	}
	WeaponPivot = MakePivot(ArmPivotR, FVector(8.f, 0.f, -170.f));

	// tattered rain cloak
	for (int32 i = 0; i < 7; ++i)
	{
		const float Y = (i - 3.f) * 11.f;
		MakePart(V, TEXT("Cube"), FVector(2.f - FMath::Abs(Y) * 0.2f, Y, 120.f), FVector(3.f, 11.f, 70.f + (i % 3) * 14.f), FRotator(10.f, 0.f, 0.f), CDark, false);
	}

	EyeLight->SetRelativeLocation(FVector(86.f, 0.f, 182.f) * Size);
}

// ---- 4: THE ABYSSAL SCYTHE - saw-blade halo, saw heart, chainsaw wings, colossal chain-scythe ------------
void AScytheBoss::BuildAbyssalScythe()
{
	USceneComponent* V = Visual;

	// shredded robe
	MakePart(V, TEXT("Cone"), FVector(0.f, 0.f, 62.f), FVector(104.f, 104.f, 124.f), FRotator::ZeroRotator, CBody, false);
	for (int32 i = 0; i < 16; ++i)
	{
		const float Ang = i * 22.5f;
		const float Rad = FMath::DegreesToRadians(Ang);
		MakePart(V, TEXT("Cube"), FVector(FMath::Cos(Rad) * 50.f, FMath::Sin(Rad) * 50.f, 20.f), FVector(3.f, 14.f, 36.f + (i % 3) * 10.f), FRotator(0.f, Ang, 0.f), CBody * 0.8f, false);
	}

	// skeletal torso with a saw for a heart
	AddRibs(V, 118.f, 6, 24.f);
	AddSawDisc(V, FVector(24.f, 0.f, 138.f), 27.f, 14, CSteel, 520.f);
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		MakePart(V, TEXT("Sphere"), FVector(0.f, Side * 40.f, 164.f), FVector(28.f), FRotator::ZeroRotator, CDark, false);
		Bone(V, FVector(0.f, Side * 40.f, 172.f), FVector(-8.f, Side * 52.f, 204.f), 9.f, CBone, false, TEXT("Cone"));
	}
	Bone(V, FVector(-4.f, 0.f, 166.f), FVector(2.f, 0.f, 184.f), 10.f, CBone);

	// head: pale mask, a vertical column of eyes, a stitched mouth, three pairs of horns, a saw halo
	HeadPivot = MakePivot(V, FVector(4.f, 0.f, 198.f));
	MakePart(HeadPivot, TEXT("Sphere"), FVector::ZeroVector, FVector(36.f, 34.f, 56.f), FRotator::ZeroRotator, CBone * 0.9f, false);
	for (int32 i = 0; i < 5; ++i) AddEye(HeadPivot, FVector(16.f, 0.f, 20.f - i * 8.f), 6.f - i * 0.7f);
	AddMouth(HeadPivot, FVector(14.f, 0.f, -18.f), 26.f, 6.f, 12, 8.f, 2.4f, 51);
	for (int32 i = 0; i < 5; ++i) MakePart(HeadPivot, TEXT("Cube"), FVector(18.f, -10.f + i * 5.f, -18.f), FVector(1.5f, 2.5f, 20.f), FRotator::ZeroRotator, CDark * 0.5f, false); // stitches
	for (int32 h = 0; h < 3; ++h)
		for (int32 Side = -1; Side <= 1; Side += 2)
			Bone(HeadPivot, FVector(-2.f, Side * 14.f, 18.f), FVector(-14.f - 7.f * h, Side * (36.f + 12.f * h), 56.f + 16.f * h), 9.f, CDark * 2.f, false, TEXT("Cone"));
	AddSawDisc(HeadPivot, FVector(-26.f, 0.f, 8.f), 64.f, 24, CDark * 1.3f, -140.f);

	// wings of chainsaw blades
	ExtraPivot = MakePivot(V, FVector(-14.f, 0.f, 156.f));
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		for (int32 k = 0; k < 3; ++k)
		{
			const FVector Dir = FVector(-0.35f, Side * 1.f, 0.55f - 0.55f * k).GetSafeNormal();
			AddChainBar(ExtraPivot, FVector(0.f, Side * 12.f, 0.f), Dir, 118.f - 18.f * k, 18.f, CDark * 1.6f, 320.f);
		}
	}

	// arms: the right carries the colossal scythe, the left is an open grasping hand
	ArmPivotL = MakePivot(V, FVector(0.f, -40.f, 160.f));
	ArmPivotR = MakePivot(V, FVector(0.f, 40.f, 160.f));
	for (USceneComponent* Arm : { ArmPivotL.Get(), ArmPivotR.Get() })
	{
		Bone(Arm, FVector::ZeroVector, FVector(0.f, 0.f, -66.f), 12.f, CBody);
		MakePart(Arm, TEXT("Sphere"), FVector(0.f, 0.f, -66.f), FVector(15.f), FRotator::ZeroRotator, CBone, false);
		Bone(Arm, FVector(0.f, 0.f, -66.f), FVector(4.f, 0.f, -128.f), 10.f, CBody);
	}
	for (int32 f = -2; f <= 2; ++f) Bone(ArmPivotL, FVector(4.f, 4.f * f, -128.f), FVector(10.f, 6.f * f, -176.f), 5.f, CBone, false, TEXT("Cone"));

	WeaponPivot = MakePivot(ArmPivotR, FVector(4.f, 0.f, -132.f));
	Bone(WeaponPivot, FVector(0.f, 0.f, 36.f), FVector(0.f, 0.f, -230.f), 8.f, CDark * 1.8f);
	Bone(WeaponPivot, FVector(0.f, 0.f, 36.f), FVector(0.f, 0.f, 62.f), 9.f, CSteel, false, TEXT("Cone"));
	// the blade is a crescent of chainsaw bars curving off the tip of the shaft
	FVector Cursor(0.f, 0.f, -230.f);
	const FVector Dirs[3] = { FVector(0.9f, 0.f, 0.15f), FVector(0.75f, 0.f, -0.4f), FVector(0.3f, 0.f, -0.9f) };
	for (int32 i = 0; i < 3; ++i)
	{
		const FVector D = Dirs[i].GetSafeNormal();
		const float L = 74.f - i * 8.f;
		AddChainBar(WeaponPivot, Cursor, D, L, 24.f, CDark * 1.5f, 380.f);
		Cursor += D * L;
	}

	EyeLight->SetRelativeLocation(FVector(46.f, 0.f, 200.f) * Size);
}

// ------------------------------------------------------------------ motion for the decorations

void AScytheBoss::AnimateExtras(float Dt, float T)
{
	float Boost = 1.f;
	if (State == EBossState::Windup) Boost = 2.2f;
	else if (State == EBossState::Active) Boost = 4.f;
	else if (State == EBossState::Broken || State == EBossState::Dead) Boost = 0.f;
	else if (State == EBossState::Intro || State == EBossState::PhaseChange) Boost = 3.f;

	for (FChainAnim& A : ChainAnims)
	{
		A.Offset += A.Speed * Boost * Dt;
		const float Loop = FMath::Max(1.f, A.Count * A.Spacing);
		for (int32 k = 0; k < A.Teeth.Num(); ++k)
		{
			UStaticMeshComponent* C = A.Teeth[k];
			if (!C) continue;
			FVector L = C->GetRelativeLocation();
			L.Z = -FMath::Fmod(A.Index[k] * A.Spacing + A.Offset, Loop);
			C->SetRelativeLocation(L);
		}
	}

	for (FSpinAnim& S : SpinAnims)
	{
		if (!S.Pivot) continue;
		S.Angle = FMath::Fmod(S.Angle + S.Speed * Boost * Dt, 360.f);
		S.Pivot->SetRelativeRotation(FRotator(0.f, 0.f, S.Angle));
	}

	for (FTentacleAnim& Ten : TentacleAnims)
	{
		for (int32 s = 0; s < Ten.Segs.Num(); ++s)
		{
			USceneComponent* Seg = Ten.Segs[s];
			if (!Seg) continue;
			const float W = Ten.Amp * FMath::Sin(T * Ten.Freq + Ten.Phase + s * 0.7f);
			const float W2 = Ten.Amp * 0.5f * FMath::Cos(T * Ten.Freq * 0.8f + Ten.Phase + s * 0.5f);
			FRotator R = (s == 0) ? Ten.Base : FRotator(Ten.Curl, 0.f, 0.f);
			R.Pitch += W;
			R.Roll += W2;
			Seg->SetRelativeRotation(R);
		}
	}
}
