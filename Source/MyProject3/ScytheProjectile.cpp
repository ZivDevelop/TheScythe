#include "ScytheProjectile.h"
#include "ScythePlayer.h"
#include "ScytheArena.h"
#include "ScytheBlood.h"

#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/DamageEvents.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AScytheProjectile::AScytheProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Sphere.Succeeded()) Mesh->SetStaticMesh(Sphere.Object);
	Mesh->SetWorldScale3D(FVector(0.6f));

	UPointLightComponent* Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Mesh);
	Glow->SetIntensity(8000.f);
	Glow->SetAttenuationRadius(500.f);
	Glow->SetLightColor(FLinearColor(1.f, 0.05f, 0.05f));
	Glow->SetCastShadows(false);

	InitialLifeSpan = 5.f;
}

void AScytheProjectile::Fire(const FVector& Direction, float Speed, float InDamage, AActor* InOwner)
{
	Velocity = Direction.GetSafeNormal() * Speed;
	Damage = InDamage;
	Shooter = InOwner;
	if (UMaterialInterface* Base = AScytheBloodDrop::GetBloodMaterial())
	{
		if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, this))
		{
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(4.f, 0.05f, 0.08f));
			Mesh->SetMaterial(0, MID);
		}
	}
}

void AScytheProjectile::Tick(float Dt)
{
	Super::Tick(Dt);
	SetActorLocation(GetActorLocation() + Velocity * Dt);

	if (AScythePlayer* P = Cast<AScythePlayer>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		if (!P->IsDead() && FVector::Dist(P->GetActorLocation(), GetActorLocation()) < 95.f)
		{
			P->TakeDamage(Damage, FDamageEvent(), nullptr, Shooter.Get());
			AScytheBloodDrop::Burst(GetWorld(), GetActorLocation(), -Velocity.GetSafeNormal(), 8, 0.8f);
			Destroy();
		}
	}
}
