#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ScytheHUD.generated.h"

class AScythePlayer;
class UScytheDirector;

// Canvas HUD: blood-red comic style, no widget assets needed.
UCLASS()
class MYPROJECT3_API AScytheHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	void AddDamageNumber(const FVector& WorldPos, int32 Value, bool bCrit);

private:
	struct FDmgNum
	{
		FVector Pos;
		int32 Value;
		float Age;
		bool bCrit;
	};
	TArray<FDmgNum> Nums;

	void Txt(const FString& S, float X, float Y, const FLinearColor& C, float Scale, bool bCenter, UFont* F = nullptr);
	void Bar(float X, float Y, float W, float H, float Ratio, const FLinearColor& Fill, const FLinearColor& Back);
	void Skull(float Cx, float Cy, float Size, bool bX, const FLinearColor& C);
	void DrawRain(float T);
	void DrawEdgeBlood(float Strength);
	void DrawPlayerHud(AScythePlayer* P, UScytheDirector* D, float T);
	void DrawEnemies(AScythePlayer* P);
	void DrawBanner(UScytheDirector* D, AScythePlayer* P);

	float Dt = 0.f;
};
