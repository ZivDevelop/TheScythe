#include "ScytheHUD.h"
#include "ScythePlayer.h"
#include "ScytheEnemy.h"
#include "ScytheDirector.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"

namespace
{
	const FLinearColor Blood(0.62f, 0.02f, 0.05f, 1.f);
	const FLinearColor BrightBlood(0.95f, 0.05f, 0.08f, 1.f);
	const FLinearColor Bone(0.93f, 0.9f, 0.82f, 1.f);
	const FLinearColor Ink(0.02f, 0.0f, 0.01f, 0.85f);
}

void AScytheHUD::AddDamageNumber(const FVector& WorldPos, int32 Value, bool bCrit)
{
	FDmgNum N;
	N.Pos = WorldPos + FVector(FMath::FRandRange(-25.f, 25.f), FMath::FRandRange(-25.f, 25.f), 0.f);
	N.Value = Value;
	N.Age = 0.f;
	N.bCrit = bCrit;
	Nums.Add(N);
}

void AScytheHUD::Txt(const FString& S, float X, float Y, const FLinearColor& C, float Scale, bool bCenter, UFont* F)
{
	UFont* Font = F ? F : (GEngine ? GEngine->GetMediumFont() : nullptr);
	if (bCenter)
	{
		float W = 0.f, H = 0.f;
		GetTextSize(S, W, H, Font, Scale);
		X -= W * 0.5f;
	}
	// drop shadow for readability
	DrawText(S, FLinearColor(0.f, 0.f, 0.f, C.A * 0.9f), X + 2.f, Y + 2.f, Font, Scale);
	DrawText(S, C, X, Y, Font, Scale);
}

void AScytheHUD::Bar(float X, float Y, float W, float H, float Ratio, const FLinearColor& Fill, const FLinearColor& Back)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.9f), X - 3.f, Y - 3.f, W + 6.f, H + 6.f);
	DrawRect(Back, X, Y, W, H);
	DrawRect(Fill, X, Y, W * FMath::Clamp(Ratio, 0.f, 1.f), H);
}

void AScytheHUD::Skull(float Cx, float Cy, float S, bool bX, const FLinearColor& C)
{
	// cranium
	DrawRect(C, Cx - S * 0.5f, Cy - S * 0.55f, S, S * 0.75f);
	DrawRect(C, Cx - S * 0.62f, Cy - S * 0.3f, S * 1.24f, S * 0.35f);
	// jaw
	DrawRect(C, Cx - S * 0.35f, Cy + S * 0.2f, S * 0.7f, S * 0.3f);
	// eyes + nose
	const FLinearColor Dark(0.03f, 0.f, 0.01f, 1.f);
	DrawRect(Dark, Cx - S * 0.38f, Cy - S * 0.15f, S * 0.28f, S * 0.28f);
	DrawRect(Dark, Cx + S * 0.10f, Cy - S * 0.15f, S * 0.28f, S * 0.28f);
	DrawRect(Dark, Cx - S * 0.05f, Cy + S * 0.12f, S * 0.10f, S * 0.12f);
	// teeth
	for (int32 i = -2; i <= 2; ++i)
	{
		DrawRect(Dark, Cx + i * S * 0.13f - 1.f, Cy + S * 0.33f, 2.f, S * 0.17f);
	}
	if (bX)
	{
		DrawLine(Cx - S * 0.8f, Cy - S * 0.8f, Cx + S * 0.8f, Cy + S * 0.8f, BrightBlood, 6.f);
		DrawLine(Cx + S * 0.8f, Cy - S * 0.8f, Cx - S * 0.8f, Cy + S * 0.8f, BrightBlood, 6.f);
	}
}

void AScytheHUD::DrawRain(float T)
{
	if (!Canvas) return;
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const int32 Drops = 140;
	for (int32 i = 0; i < Drops; ++i)
	{
		const float Seed = i * 12.9898f;
		const float X0 = FMath::Frac(FMath::Sin(Seed) * 43758.5453f) * (W + 200.f);
		const float Spd = 1100.f + 600.f * FMath::Frac(FMath::Sin(Seed * 1.7f) * 9631.3f);
		const float Y0 = FMath::Frac(FMath::Sin(Seed * 3.1f) * 2753.7f) * H;
		const float Y = FMath::Fmod(Y0 + T * Spd, H + 80.f) - 40.f;
		const float X = X0 - (Y * 0.18f) - 60.f;
		const float Len = 16.f + 20.f * FMath::Frac(Seed);
		DrawLine(X, Y, X - Len * 0.18f, Y + Len, FLinearColor(0.7f, 0.75f, 0.85f, 0.16f), 1.f);
	}
}

void AScytheHUD::DrawEdgeBlood(float Strength)
{
	if (!Canvas || Strength <= 0.01f) return;
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const int32 Layers = 10;
	for (int32 i = 0; i < Layers; ++i)
	{
		const float A = Strength * (1.f - i / static_cast<float>(Layers)) * 0.22f;
		const float Th = 6.f + i * 16.f;
		const FLinearColor C(0.55f, 0.0f, 0.02f, A);
		DrawRect(C, 0.f, 0.f, W, Th);
		DrawRect(C, 0.f, H - Th, W, Th);
		DrawRect(C, 0.f, 0.f, Th, H);
		DrawRect(C, W - Th, 0.f, Th, H);
	}
}

void AScytheHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas || !GetWorld()) return;

	Dt = GetWorld()->GetDeltaSeconds();
	const float T = GetWorld()->GetRealTimeSeconds();
	UScytheDirector* D = GetWorld()->GetSubsystem<UScytheDirector>();
	AScythePlayer* P = D ? D->GetPlayer() : nullptr;

	DrawRain(T);

	if (D && D->LightningFlash > 0.01f)
	{
		DrawRect(FLinearColor(0.85f, 0.88f, 1.f, D->LightningFlash * 0.28f), 0.f, 0.f, Canvas->SizeX, Canvas->SizeY);
	}

	if (P)
	{
		const float LowHp = FMath::Clamp(1.f - (P->Health / FMath::Max(P->MaxHealth, 1.f)) * 2.f, 0.f, 1.f);
		DrawEdgeBlood(FMath::Max(P->HurtFlash, LowHp * (0.5f + 0.5f * FMath::Sin(T * 6.f))));
		if (P->bHybrid)
		{
			DrawEdgeBlood(0.55f);
		}
		DrawEnemies(P);
		DrawPlayerHud(P, D, T);
	}

	// damage numbers
	for (int32 i = Nums.Num() - 1; i >= 0; --i)
	{
		FDmgNum& N = Nums[i];
		N.Age += Dt;
		if (N.Age > 0.9f)
		{
			Nums.RemoveAtSwap(i);
			continue;
		}
		FVector2D Screen;
		if (GetOwningPlayerController() && GetOwningPlayerController()->ProjectWorldLocationToScreen(N.Pos + FVector(0.f, 0.f, N.Age * 140.f), Screen))
		{
			const float A = 1.f - N.Age / 0.9f;
			const FLinearColor C = N.bCrit ? FLinearColor(1.f, 0.85f, 0.1f, A) : FLinearColor(1.f, 0.35f, 0.3f, A);
			Txt(FString::FromInt(N.Value) + (N.bCrit ? TEXT("!") : TEXT("")), Screen.X, Screen.Y, C, N.bCrit ? 1.7f : 1.15f, true, GEngine->GetLargeFont());
		}
	}

	if (D) DrawBanner(D, P);
}

void AScytheHUD::DrawEnemies(AScythePlayer* P)
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC) return;

	for (TActorIterator<AScytheEnemy> It(GetWorld()); It; ++It)
	{
		AScytheEnemy* E = *It;
		if (!E || E->IsDead()) continue;
		const FVector Head = E->GetActorLocation() + FVector(0.f, 0.f, 150.f * (E->GetEnemyType() >= ScytheEnemyType::Brute ? 1.5f : 1.f));
		FVector2D S;
		if (!PC->ProjectWorldLocationToScreen(Head, S)) continue;
		const float Dist = FVector::Dist(E->GetActorLocation(), P->GetActorLocation());
		if (Dist > 2400.f) continue;

		if (E->GetHealthRatio() < 0.999f || E->GetEnemyType() >= ScytheEnemyType::Brute)
		{
			const float W = E->GetEnemyType() >= ScytheEnemyType::Brute ? 120.f : 60.f;
			Bar(S.X - W * 0.5f, S.Y, W, 6.f, E->GetHealthRatio(), BrightBlood, Ink);
		}
		if (E->IsTelegraphing())
		{
			const float Pr = E->GetWindupProgress();
			Txt(TEXT("!"), S.X, S.Y - 60.f - Pr * 6.f, FLinearColor(1.f, 0.1f + (1.f - Pr) * 0.6f, 0.05f, 1.f), 2.4f, true, GEngine->GetLargeFont());
		}
	}

	// Abyssal Charge mark above the locked target
	if (P->IsCharging())
	{
		if (const AScytheEnemy* T = P->GetChargeTarget())
		{
			FVector2D S;
			if (PC->ProjectWorldLocationToScreen(T->GetActorLocation() + FVector(0.f, 0.f, 230.f), S))
			{
				const bool bExec = P->IsChargeTargetExecutable();
				const float Pr = FMath::Clamp(P->GetChargeTime() / AScythePlayer::ChargeNeeded, 0.f, 1.f);
				const float Size = 26.f + 16.f * Pr;
				// Pure skull = ready for the end; skull with X = too healthy to execute
				Skull(S.X, S.Y, Size, !bExec, bExec ? Bone : FLinearColor(0.7f, 0.65f, 0.6f, 1.f));
				Bar(S.X - 50.f, S.Y + Size + 14.f, 100.f, 6.f, Pr, Pr >= 1.f ? FLinearColor(1.f, 1.f, 0.8f, 1.f) : BrightBlood, Ink);
				if (Pr >= 1.f) Txt(TEXT("RELEASE"), S.X, S.Y + Size + 26.f, Bone, 1.0f, true);
			}
		}
		else
		{
			Txt(TEXT("no target in sight"), Canvas->SizeX * 0.5f, Canvas->SizeY * 0.62f, FLinearColor(1.f, 1.f, 1.f, 0.5f), 1.0f, true);
		}
	}
}

void AScytheHUD::DrawPlayerHud(AScythePlayer* P, UScytheDirector* D, float T)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float Pad = 40.f;
	UFont* Big = GEngine->GetLargeFont();

	// HP
	const float BarW = FMath::Min(520.f, W * 0.34f);
	Bar(Pad, H - 110.f, BarW, 22.f, P->Health / P->MaxHealth, Blood, Ink);
	Txt(FString::Printf(TEXT("HP  %d / %d"), FMath::CeilToInt(P->Health), FMath::RoundToInt(P->MaxHealth)), Pad + 8.f, H - 140.f, Bone, 1.0f, false);

	// Blood
	const FLinearColor BloodFill = P->bHybrid ? FLinearColor(1.f, 0.2f, 0.1f, 1.f) : FLinearColor(0.78f, 0.f, 0.22f, 1.f);
	Bar(Pad, H - 70.f, BarW * 0.8f, 14.f, P->Blood / P->MaxBlood, BloodFill, Ink);
	const float Bw = BarW * 0.8f;
	for (float Cost : { AScythePlayer::ChargeCost, AScythePlayer::HealCost, AScythePlayer::HybridCost })
	{
		const float X = Pad + Bw * (Cost / P->MaxBlood);
		DrawLine(X, H - 74.f, X, H - 52.f, Bone, 2.f);
	}
	const FLinearColor BloodText = P->NeedBloodFlash > 0.f ? FLinearColor(1.f, 0.2f, 0.2f, 1.f) : Bone;
	Txt(FString::Printf(TEXT("BLOOD  %d    [E] Hybrid 50   [Q] Heal 40   [RMB] Charge 20"), FMath::FloorToInt(P->Blood)), Pad + 8.f, H - 94.f, BloodText, 0.9f, false);

	if (P->bHybrid)
	{
		Bar(Pad, H - 40.f, Bw, 8.f, P->HybridTimeLeft / 12.f, FLinearColor(1.f, 0.55f, 0.1f, 1.f), Ink);
		Txt(TEXT("HYBRID FORM"), Pad + 8.f, H - 62.f, FLinearColor(1.f, 0.5f, 0.1f, 1.f), 0.9f, false);
	}

	// Style rank + combo (right side)
	const float RX = W - 160.f;
	const FString Rank = P->GetRankName();
	const float Shake = P->GetRankIndex() >= 4 ? FMath::Sin(T * 40.f) * 2.f : 0.f;
	Txt(Rank, RX + Shake, H * 0.35f, BrightBlood, 5.f, true, Big);
	Bar(RX - 70.f, H * 0.35f + 90.f, 140.f, 8.f, P->GetRankProgress(), BrightBlood, Ink);
	if (P->Combo > 1)
	{
		Txt(FString::Printf(TEXT("%d HITS"), P->Combo), RX, H * 0.35f + 108.f, Bone, 1.5f, true, Big);
	}
	Txt(FString::Printf(TEXT("SCORE  %lld"), P->Score), RX, H * 0.35f + 150.f, Bone, 1.0f, true);

	// Wave counter (top centre)
	if (D && D->Wave > 0)
	{
		const int32 Left = D->EnemiesAlive + D->EnemiesQueued;
		Txt(FString::Printf(TEXT("WAVE %d"), D->Wave), W * 0.5f, 24.f, Bone, 1.6f, true, Big);
		Txt(FString::Printf(TEXT("%d devils remain   |   %d slain"), Left, P->Kills), W * 0.5f, 62.f, FLinearColor(0.9f, 0.6f, 0.6f, 1.f), 1.0f, true);
	}

	// crosshair dot
	DrawRect(FLinearColor(1.f, 0.f, 0.1f, 0.7f), W * 0.5f - 2.f, H * 0.5f - 2.f, 4.f, 4.f);

	// controls hint (first seconds)
	if (D && D->Wave <= 1 && D->PhaseTime < 14.f)
	{
		const float A = FMath::Clamp((14.f - D->PhaseTime) / 3.f, 0.f, 1.f);
		const FLinearColor C(1.f, 1.f, 1.f, 0.7f * A);
		Txt(TEXT("WASD move   MOUSE look   LMB combo (3rd hit = finisher)   SPACE dodge (i-frames: perfect dodge = bullet time)"), W * 0.5f, H - 190.f, C, 0.85f, true);
		Txt(TEXT("SHIFT run   tap + hold SHIFT fast run   CTRL walk   hold RMB 2s = Abyssal Charge (blink behind target)"), W * 0.5f, H - 168.f, C, 0.85f, true);
	}
}

void AScytheHUD::DrawBanner(UScytheDirector* D, AScythePlayer* P)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	UFont* Big = GEngine->GetLargeFont();

	if (D->Phase == EScythePhase::GameOver)
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, FMath::Clamp(D->PhaseTime * 0.6f, 0.f, 0.75f)), 0.f, 0.f, W, H);
		Txt(TEXT("YOU DIED"), W * 0.5f, H * 0.32f, BrightBlood, 5.f, true, Big);
		if (P)
		{
			Txt(FString::Printf(TEXT("Wave %d    Slain %d    Score %lld"), D->Wave, P->Kills, P->Score), W * 0.5f, H * 0.32f + 120.f, Bone, 1.5f, true);
		}
		Txt(TEXT("Press R to rise again"), W * 0.5f, H * 0.32f + 170.f, FLinearColor(1.f, 1.f, 1.f, 0.6f + 0.4f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 4.f)), 1.2f, true);
		return;
	}

	if (!D->BannerTitle.IsEmpty())
	{
		const float Fade = (D->Phase == EScythePhase::Active) ? FMath::Clamp((2.5f - D->PhaseTime) / 0.8f, 0.f, 1.f) : 1.f;
		Txt(D->BannerTitle, W * 0.5f, H * 0.22f, FLinearColor(0.95f, 0.05f, 0.08f, Fade), 3.2f, true, Big);
		if (!D->BannerSub.IsEmpty())
		{
			Txt(D->BannerSub, W * 0.5f, H * 0.22f + 70.f, FLinearColor(0.93f, 0.9f, 0.82f, Fade), 1.2f, true);
		}
	}

	// blessing cards
	if (D->Phase == EScythePhase::Intermission && D->bUpgradePending)
	{
		const float CardW = FMath::Min(300.f, W * 0.24f);
		const float CardH = 130.f;
		const float Gap = 30.f;
		const float Total = CardW * 3.f + Gap * 2.f;
		const float X0 = (W - Total) * 0.5f;
		const float Y0 = H * 0.46f;
		for (int32 i = 0; i < 3; ++i)
		{
			const float X = X0 + i * (CardW + Gap);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.8f), X - 3.f, Y0 - 3.f, CardW + 6.f, CardH + 6.f);
			DrawRect(FLinearColor(0.18f, 0.01f, 0.03f, 0.95f), X, Y0, CardW, CardH);
			DrawRect(BrightBlood, X, Y0, CardW, 4.f);
			Txt(FString::Printf(TEXT("[%d]"), i + 1), X + 12.f, Y0 + 14.f, Bone, 1.0f, false);
			Txt(UScytheDirector::UpgradeName(D->UpgradeChoices[i]), X + CardW * 0.5f, Y0 + 44.f, BrightBlood, 1.3f, true);
			Txt(UScytheDirector::UpgradeDesc(D->UpgradeChoices[i]), X + CardW * 0.5f, Y0 + 84.f, Bone, 0.95f, true);
		}
	}
}
