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
		float SlotX = 0.f;
	};
	TArray<FDmgNum> Nums;
	int32 NumSlot = 0;

	void Txt(const FString& S, float X, float Y, const FLinearColor& C, float Scale, bool bCenter, UFont* F = nullptr);
	UFont* SizedFont(float Scale, bool bLarge);
	FVector2D TextSize(const FString& S, float Scale, bool bLarge);
	UPROPERTY(Transient) TMap<int32, TObjectPtr<UFont>> FontCache;
	void Bar(float X, float Y, float W, float H, float Ratio, const FLinearColor& Fill, const FLinearColor& Back);
	void Skull(float Cx, float Cy, float Size, bool bX, const FLinearColor& C);
	void DrawEdgeBlood(float Strength);
	void DrawPlayerHud(AScythePlayer* P, UScytheDirector* D, float T);
	void DrawEnemies(AScythePlayer* P);
	void DrawBanner(UScytheDirector* D, AScythePlayer* P);

	// menus
	void DrawMenuBackdrop(UScytheDirector* D, float T);
	void DrawMenuItems(UScytheDirector* D, float X, float Y0, float Spacing, float Scale, bool bCenter, float Width);
	void DrawMainTitle(float T);
	void DrawLeaderboard(UScytheDirector* D);
	void DrawResults(UScytheDirector* D, float T);
	void DrawBossBar(UScytheDirector* D);
	void DrawBossIntro(UScytheDirector* D);
	void DrawBlessings(UScytheDirector* D);
	void DrawGateMarker(UScytheDirector* D, AScythePlayer* P, float T);
	void DrawLockOn(AScythePlayer* P, float T);
	void DrawFeedback(AScythePlayer* P, float T);
	void Slash(float X0, float Y0, float X1, float Y1, float Thick, const FLinearColor& C);
	bool Hot(float X, float Y, float W, float H) const;
	static FString FormatTime(float Seconds);

	float Dt = 0.f;
	float MouseX = 0.f;
	float MouseY = 0.f;
	float LastMouseX = 0.f;
	float LastMouseY = 0.f;
	bool bMouseMoved = false;
	bool bClick = false;
	bool bMousePrev = false;
	bool bUsingPad = false;   // last input came from a gamepad: show pad glyphs
	float BossGhost = 1.f;
};
