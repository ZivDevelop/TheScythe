#include "ScytheHUD.h"
#include "ScythePlayer.h"
#include "ScytheFoe.h"
#include "ScytheDirector.h"
#include "ScytheBoss.h"
#include "ScytheSession.h"
#include "ScytheSave.h"
#include "ScytheStages.h"

#include "Engine/Canvas.h"
#include "Styling/CoreStyle.h"
#include "Fonts/CompositeFont.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "Misc/App.h"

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
	N.SlotX = (float)((NumSlot++ % 4) - 1) * 52.f - 26.f + 52.f * 0.5f; // neighbours fan out sideways instead of stacking
	N.Value = Value;
	N.Age = 0.f;
	N.bCrit = bCrit;
	Nums.Add(N);
}

// Text uses a UFont rasterised at the exact pixel size (cached per size) and drawn at scale 1. The old path drew a small
// font stretched by `Scale`, which is what made every label look blurry.
// A UFont whose glyphs are rasterised at exactly `Px` pixels (cached per size). Drawing it at scale 1 keeps text crisp.
UFont* AScytheHUD::SizedFont(float Scale, bool bLarge)
{
	const float Res = Canvas ? FMath::Clamp(Canvas->SizeY / 1000.f, 0.75f, 1.8f) : 1.f;
	const int32 Px = FMath::Max(9, FMath::RoundToInt((bLarge ? 24.f : 15.f) * FMath::Max(Scale, 0.3f) * Res));
	const int32 Key = Px * 2 + (bLarge ? 1 : 0);
	if (TObjectPtr<UFont>* Hit = FontCache.Find(Key)) return *Hit;
	// The engine's own canvas fonts are pre-rendered bitmaps (hence the blur when scaled), so build a runtime
	// font from the same Roboto composite Slate uses; glyphs are then rasterised at exactly Px.
	const FCompositeFont* Composite = FCoreStyle::GetDefaultFontStyle(bLarge ? "Bold" : "Regular", Px).GetCompositeFont();
	if (!Composite) return nullptr;
	UFont* F = NewObject<UFont>(this);
	F->FontCacheType = EFontCacheType::Runtime;
	F->CompositeFont = *Composite;
	F->LegacyFontSize = Px;
	FontCache.Add(Key, F);
	return F;
}

FVector2D AScytheHUD::TextSize(const FString& S, float Scale, bool bLarge)
{
	float W = 0.f, H = 0.f;
	GetTextSize(S, W, H, SizedFont(Scale, bLarge), 1.f);
	return FVector2D(W, H);
}

void AScytheHUD::Txt(const FString& S, float X, float Y, const FLinearColor& C, float Scale, bool bCenter, UFont* F)
{
	if (!Canvas || S.IsEmpty()) return;
	const bool bLarge = F && GEngine && F == GEngine->GetLargeFont();
	UFont* Font = SizedFont(Scale, bLarge);
	if (!Font) return;
	if (bCenter) X -= TextSize(S, Scale, bLarge).X * 0.5f;
	DrawText(S, FLinearColor(0.f, 0.f, 0.f, C.A * 0.8f), X + 1.f, Y + 1.f, Font, 1.f);
	DrawText(S, C, X, Y, Font, 1.f);
}

void AScytheHUD::Bar(float X, float Y, float W, float H, float Ratio, const FLinearColor& Fill, const FLinearColor& Back)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), X - 2.f, Y - 2.f, W + 4.f, H + 4.f);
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

void AScytheHUD::DrawEdgeBlood(float Strength)
{
	if (!Canvas || Strength <= 0.01f) return;
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const int32 NumLayers = 10;
	for (int32 i = 0; i < NumLayers; ++i)
	{
		const float A = Strength * (1.f - i / static_cast<float>(NumLayers)) * 0.12f;
		const float Th = 4.f + i * 10.f;
		const FLinearColor C(0.55f, 0.0f, 0.02f, A);
		DrawRect(C, 0.f, 0.f, W, Th);
		DrawRect(C, 0.f, H - Th, W, Th);
		DrawRect(C, 0.f, 0.f, Th, H);
		DrawRect(C, W - Th, 0.f, Th, H);
	}
}

bool AScytheHUD::Hot(float X, float Y, float W, float H) const
{
	return MouseX >= X && MouseX <= X + W && MouseY >= Y && MouseY <= Y + H;
}

FString AScytheHUD::FormatTime(float Seconds)
{
	const int32 S = FMath::Max(0, FMath::FloorToInt(Seconds));
	return FString::Printf(TEXT("%02d:%02d"), S / 60, S % 60);
}

void AScytheHUD::Slash(float X0, float Y0, float X1, float Y1, float Thick, const FLinearColor& C)
{
	DrawLine(X0, Y0, X1, Y1, C, Thick);
}

// ------------------------------------------------------------------ main loop

void AScytheHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas || !GetWorld()) return;

	Dt = FApp::GetDeltaTime();
	const float T = GetWorld()->GetRealTimeSeconds();
	UScytheDirector* D = GetWorld()->GetSubsystem<UScytheDirector>();
	AScythePlayer* P = D ? D->GetPlayer() : nullptr;
	APlayerController* PC = GetOwningPlayerController();

	// mouse (menus + blessing cards)
	bClick = false;
	bMouseMoved = false;
	if (PC)
	{
		PC->GetMousePosition(MouseX, MouseY);
		bMouseMoved = FMath::Abs(MouseX - LastMouseX) + FMath::Abs(MouseY - LastMouseY) > 0.5f;
		LastMouseX = MouseX;
		LastMouseY = MouseY;
		const bool bDown = PC->IsInputKeyDown(EKeys::LeftMouseButton);
		bClick = bDown && !bMousePrev;
		bMousePrev = bDown;
	}

	if (PC)
	{
		const bool bPadNow = FMath::Abs(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX)) > 0.3f || FMath::Abs(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY)) > 0.3f ||
			FMath::Abs(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX)) > 0.3f || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Left) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom) ||
			PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis) > 0.3f || PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis) > 0.3f || PC->IsInputKeyDown(EKeys::Gamepad_RightShoulder);
		float Mx = 0.f, My = 0.f;
		PC->GetInputMouseDelta(Mx, My);
		const bool bKbNow = PC->IsInputKeyDown(EKeys::W) || PC->IsInputKeyDown(EKeys::A) || PC->IsInputKeyDown(EKeys::S) || PC->IsInputKeyDown(EKeys::D) ||
			PC->IsInputKeyDown(EKeys::LeftMouseButton) || PC->IsInputKeyDown(EKeys::SpaceBar) || FMath::Abs(Mx) + FMath::Abs(My) > 2.f;
		if (bPadNow) bUsingPad = true; else if (bKbNow) bUsingPad = false;
	}

	if (!D) return;

	const bool bMenuFlow = (D->Flow == EScytheFlow::MainMenu || D->Flow == EScytheFlow::DifficultyPick ||
		D->Flow == EScytheFlow::Leaderboard || D->Flow == EScytheFlow::Settings || D->Flow == EScytheFlow::Hub || D->Flow == EScytheFlow::Results);

	// ---- gameplay layer ----
	if (P && D->IsRunFlow())
	{
		const float LowHp = FMath::Clamp(1.f - (P->Health / FMath::Max(P->MaxHealth, 1.f)) * 2.f, 0.f, 1.f);
		// (no screen-space rain: the rain is world geometry now, outdoors only)
		DrawEdgeBlood(FMath::Max(P->HurtFlash, LowHp * (0.5f + 0.5f * FMath::Sin(T * 6.f))));
		if (P->bHybrid) DrawEdgeBlood(0.55f);
		DrawEnemies(P);
		DrawLockOn(P, T);
		DrawFeedback(P, T);
		DrawPlayerHud(P, D, T);
		DrawBossBar(D);
		if (D->Flow == EScytheFlow::GateOpen) DrawGateMarker(D, P, T);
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
		if (PC && PC->ProjectWorldLocationToScreen(N.Pos + FVector(0.f, 0.f, N.Age * 140.f), Screen))
		{
			const float A = 1.f - N.Age / 0.9f;
			const FLinearColor C = N.bCrit ? FLinearColor(1.f, 0.85f, 0.1f, A) : FLinearColor(1.f, 0.35f, 0.3f, A);
			Txt(FString::FromInt(N.Value) + (N.bCrit ? TEXT("!") : TEXT("")), Screen.X + N.SlotX, Screen.Y, C, N.bCrit ? 1.7f : 1.15f, true, GEngine->GetLargeFont());
		}
	}

	if (D->Flow == EScytheFlow::BossIntro) DrawBossIntro(D);
	if (D->Flow == EScytheFlow::Intermission || D->Flow == EScytheFlow::Active || D->Flow == EScytheFlow::GateOpen ||
		D->Flow == EScytheFlow::BossFight || D->Flow == EScytheFlow::StageClear || D->Flow == EScytheFlow::Dying)
	{
		DrawBanner(D, P);
	}
	if (D->bUpgradePending && D->Flow == EScytheFlow::Intermission) DrawBlessings(D);

	// ---- menu layer ----
	if (bMenuFlow || D->bPaused)
	{
		DrawMenuBackdrop(D, T);
		if (D->Flow == EScytheFlow::MainMenu && !D->bPaused) DrawMainTitle(T);
		if (D->Flow == EScytheFlow::Leaderboard && !D->bPaused) DrawLeaderboard(D);
		if (D->Flow == EScytheFlow::Results && !D->bPaused) DrawResults(D, T);
	}
}

// ------------------------------------------------------------------ menus

void AScytheHUD::DrawMenuBackdrop(UScytheDirector* D, float T)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const bool bResults = (D->Flow == EScytheFlow::Results && !D->bPaused);

	DrawRect(FLinearColor(0.f, 0.f, 0.f, (D->bPaused || bResults) ? 0.68f : 0.28f), 0.f, 0.f, W, H);
	if (!bResults)
	{
		// dark gradient panel on the left for the list
		const int32 Steps = 28;
		for (int32 i = 0; i < Steps; ++i)
		{
			const float A = 0.78f * FMath::Square(1.f - i / static_cast<float>(Steps));
			DrawRect(FLinearColor(0.02f, 0.f, 0.01f, A), i * W * 0.012f, 0.f, W * 0.012f + 1.f, H);
		}
		// blood slashes
		for (int32 i = 0; i < 3; ++i)
		{
			const float X = W * (0.04f + 0.012f * i);
			Slash(X, 0.f, X + H * 0.16f, H, 3.f - i, FLinearColor(0.6f, 0.02f, 0.05f, 0.5f - i * 0.12f));
		}
	}

	if (D->bPaused)
	{
		Txt(D->GetMenuTitle(), W * 0.5f, H * 0.2f, BrightBlood, 4.f, true, GEngine->GetLargeFont());
		DrawMenuItems(D, W * 0.5f, H * 0.38f, 62.f, 1.8f, true, 420.f);
		return;
	}

	switch (D->Flow)
	{
	case EScytheFlow::MainMenu:
		DrawMenuItems(D, W * 0.075f, H * 0.46f, 56.f, 1.7f, false, 420.f);
		break;
	case EScytheFlow::DifficultyPick:
		Txt(D->GetMenuTitle(), W * 0.075f, H * 0.2f, BrightBlood, 2.8f, false, GEngine->GetLargeFont());
		DrawMenuItems(D, W * 0.075f, H * 0.36f, 58.f, 1.7f, false, 420.f);
		{
			const FString Hint = D->GetMenuHint(D->MenuIndex);
			Txt(Hint, W * 0.075f, H * 0.36f + 58.f * 5.f + 24.f, FLinearColor(0.93f, 0.9f, 0.82f, 0.85f), 1.0f, false);
		}
		break;
	case EScytheFlow::Settings:
		Txt(D->GetMenuTitle(), W * 0.075f, H * 0.2f, BrightBlood, 2.8f, false, GEngine->GetLargeFont());
		DrawMenuItems(D, W * 0.075f, H * 0.36f, 58.f, 1.5f, false, 620.f);
		Txt(TEXT("Left / Right or click the left / right half to change.  Esc / Backspace to go back."), W * 0.075f, H * 0.36f + 58.f * 5.f + 24.f, FLinearColor(1.f, 1.f, 1.f, 0.6f), 0.9f, false);
		break;
	case EScytheFlow::Hub:
	{
		const float Step = FMath::Min(52.f, H * 0.062f);
		const float K = Step / 52.f;
		Txt(D->GetMenuTitle(), W * 0.075f, H * 0.08f, BrightBlood, 2.8f * FMath::Max(K, 0.7f), false, GEngine->GetLargeFont());
		DrawMenuItems(D, W * 0.075f, H * 0.2f, Step, 1.35f * K, false, 760.f * K);
		Txt(D->GetMenuHint(D->MenuIndex), W * 0.075f, H * 0.2f + Step * 8.f + 14.f, FLinearColor(0.93f, 0.9f, 0.82f, 0.85f), FMath::Max(0.8f, K), false);
	}
		break;
	case EScytheFlow::Leaderboard:
		DrawMenuItems(D, W * 0.075f, H * 0.86f, 58.f, 1.6f, false, 300.f);
		break;
	case EScytheFlow::Results:
		DrawMenuItems(D, W * 0.5f, H * 0.78f, 52.f, 1.6f, true, 360.f);
		break;
	default:
		break;
	}
}

void AScytheHUD::DrawMenuItems(UScytheDirector* D, float X, float Y0, float Spacing, float Scale, bool bCenter, float Width)
{
	const TArray<FString> Labels = D->GetMenuLabels();
	for (int32 i = 0; i < Labels.Num(); ++i)
	{
		const float Y = Y0 + i * Spacing;
		const float RectX = bCenter ? X - Width * 0.5f : X - 14.f;
		const float RectW = Width;
		const float RectH = Spacing - 8.f;

		const bool bHot = Hot(RectX, Y - 4.f, RectW, RectH);
		if (bHot && bMouseMoved) D->MenuHover(i);
		const bool bSel = (D->MenuIndex == i);

		if (bSel)
		{
			const float Pulse = 0.75f + 0.25f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 8.f);
			DrawRect(FLinearColor(0.5f, 0.0f, 0.04f, 0.55f * Pulse), RectX, Y - 4.f, RectW, RectH);
			DrawRect(BrightBlood, RectX, Y - 4.f, 5.f, RectH);
			Slash(RectX + RectW - 40.f, Y - 4.f + RectH, RectX + RectW, Y - 4.f, 2.f, FLinearColor(1.f, 0.1f, 0.1f, 0.8f));
		}
		const FLinearColor C = bSel ? FLinearColor(1.f, 0.96f, 0.9f, 1.f) : FLinearColor(0.72f, 0.66f, 0.62f, 0.9f);
		Txt(Labels[i], bCenter ? X : X + 12.f, Y + 2.f, C, Scale, bCenter);

		if (bHot && bClick)
		{
			if (D->Flow == EScytheFlow::Settings && !D->bPaused && i < 4)
			{
				D->MenuHover(i);
				D->MenuAdjust(MouseX < RectX + RectW * 0.5f ? -1 : +1);
			}
			else
			{
				D->MenuActivate(i);
			}
			break; // the menu may have changed under us
		}
	}
}

void AScytheHUD::DrawMainTitle(float T)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	UFont* Big = GEngine->GetLargeFont();
	const float X = W * 0.075f;

	// a big skull that breathes behind the title
	Skull(W * 0.72f, H * 0.42f, 190.f + 8.f * FMath::Sin(T * 1.6f), false, FLinearColor(0.35f, 0.02f, 0.04f, 0.55f));
	Slash(W * 0.50f, H * 0.12f, W * 0.95f, H * 0.78f, 4.f, FLinearColor(0.7f, 0.03f, 0.06f, 0.35f));

	Txt(TEXT("THE"), X, H * 0.10f, BrightBlood, 2.2f, false, Big);
	Txt(TEXT("SCYTHE"), X, H * 0.15f, FLinearColor(0.96f, 0.93f, 0.86f, 1.f), 5.2f, false, Big);
	const float TitleH = TextSize(TEXT("SCYTHE"), 5.2f, true).Y;
	Txt(TEXT("BLOOD  DEVIL  ARENA"), X + 6.f, H * 0.15f + TitleH + 6.f, BrightBlood, 1.5f, false);
	Txt(TEXT("WASD / arrows + Enter, or the mouse"), X + 6.f, H - 40.f, FLinearColor(1.f, 1.f, 1.f, 0.45f), 0.85f, false);
}

void AScytheHUD::DrawLeaderboard(UScytheDirector* D)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float X = W * 0.075f;
	const float PanelX = W * 0.30f;
	const float PanelW = W * 0.62f;

	Txt(D->GetMenuTitle(), X, H * 0.12f, BrightBlood, 2.8f, false, GEngine->GetLargeFont());

	// tabs
	const float TabW = PanelW / 5.f;
	for (int32 t = 0; t < 5; ++t)
	{
		const float TX = PanelX + t * TabW;
		const bool bSel = (D->LbTab == t);
		const bool bHot = Hot(TX, H * 0.12f, TabW - 6.f, 40.f);
		if (bHot && bClick) D->LbTab = t;
		DrawRect(bSel ? FLinearColor(0.5f, 0.0f, 0.04f, 0.9f) : FLinearColor(0.f, 0.f, 0.f, 0.6f), TX, H * 0.12f, TabW - 6.f, 40.f);
		Txt(UScytheDirector::LbTabName(t), TX + (TabW - 6.f) * 0.5f, H * 0.12f + 8.f, bSel ? Bone : FLinearColor(0.7f, 0.65f, 0.6f, 1.f), 1.0f, true);
	}
	Txt(TEXT("Left / Right to switch board"), PanelX, H * 0.12f + 50.f, FLinearColor(1.f, 1.f, 1.f, 0.4f), 0.8f, false);
	if (D->LbTab == 4)
	{
		Txt(TEXT("THIS WEEK:  ") + ScytheSession::WeeklyDescription(), PanelX, H * 0.12f + 70.f, FLinearColor(1.f, 0.7f, 0.3f, 0.9f), 0.85f, false);
	}

	const TArray<FScytheScoreEntry> Rows = UScytheSave::GetBoard(D->LeaderboardKey());
	const float Y0 = H * 0.26f;
	const float RowH = 44.f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), PanelX, Y0 - 10.f, PanelW, RowH * 10.f + 20.f);
	Txt(TEXT("#"), PanelX + 16.f, Y0 - 4.f, FLinearColor(0.8f, 0.3f, 0.3f, 1.f), 0.8f, false);
	Txt(TEXT("SCORE"), PanelX + 70.f, Y0 - 4.f, FLinearColor(0.8f, 0.3f, 0.3f, 1.f), 0.8f, false);
	Txt(TEXT("STAGES"), PanelX + PanelW * 0.36f, Y0 - 4.f, FLinearColor(0.8f, 0.3f, 0.3f, 1.f), 0.8f, false);
	Txt(TEXT("TIME"), PanelX + PanelW * 0.52f, Y0 - 4.f, FLinearColor(0.8f, 0.3f, 0.3f, 1.f), 0.8f, false);
	Txt(TEXT("RANK"), PanelX + PanelW * 0.66f, Y0 - 4.f, FLinearColor(0.8f, 0.3f, 0.3f, 1.f), 0.8f, false);
	Txt(TEXT("DATE"), PanelX + PanelW * 0.78f, Y0 - 4.f, FLinearColor(0.8f, 0.3f, 0.3f, 1.f), 0.8f, false);

	for (int32 i = 0; i < 10; ++i)
	{
		const float Y = Y0 + 24.f + i * (RowH - 6.f);
		if (i < Rows.Num())
		{
			const FScytheScoreEntry& E = Rows[i];
			const FLinearColor C = E.bVictory ? FLinearColor(1.f, 0.85f, 0.45f, 1.f) : Bone;
			Txt(FString::FromInt(i + 1), PanelX + 16.f, Y, C, 1.1f, false);
			Txt(FString::Printf(TEXT("%lld"), E.Score), PanelX + 70.f, Y, C, 1.1f, false);
			Txt(FString::Printf(TEXT("%d / 5"), E.Stages), PanelX + PanelW * 0.36f, Y, C, 1.1f, false);
			Txt(FormatTime(E.Time), PanelX + PanelW * 0.52f, Y, C, 1.1f, false);
			Txt(E.Rank, PanelX + PanelW * 0.66f, Y, C, 1.1f, false);
			Txt(E.Date, PanelX + PanelW * 0.78f, Y, FLinearColor(0.7f, 0.65f, 0.6f, 1.f), 0.9f, false);
		}
		else
		{
			Txt(FString::FromInt(i + 1) + TEXT("   -"), PanelX + 16.f, Y, FLinearColor(0.4f, 0.35f, 0.35f, 1.f), 1.0f, false);
		}
	}
}

void AScytheHUD::DrawResults(UScytheDirector* D, float T)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	UFont* Big = GEngine->GetLargeFont();
	const FScytheRunResult& R = D->Result;
	const float Fade = FMath::Clamp(D->FlowTime * 1.5f, 0.f, 1.f);

	Txt(D->GetMenuTitle(), W * 0.5f, H * 0.08f, R.bVictory ? FLinearColor(1.f, 0.85f, 0.45f, Fade) : FLinearColor(0.85f, 0.04f, 0.06f, Fade), 5.f, true, Big);
	Txt(FString::Printf(TEXT("%s  -  %s"), ScytheSession::bWeekly ? TEXT("WEEKLY CHALLENGE") : ScytheSession::DifficultyName(), *FormatTime(R.Time)), W * 0.5f, H * 0.08f + 100.f, FLinearColor(0.93f, 0.9f, 0.82f, Fade), 1.3f, true);

	const float X0 = W * 0.34f;
	const float X1 = W * 0.66f;
	// The rows use fixed pixel steps, so shrink them on short screens or the record line runs into the buttons.
	const float Sc = FMath::Clamp(H / 1080.f, 0.62f, 1.f);
	float Y = H * (Sc < 1.f ? 0.28f : 0.32f);
	auto Line = [&](const FString& L, const FString& V, bool bBig)
	{
		const float S = (bBig ? 1.7f : 1.15f) * FMath::Max(Sc, 0.75f);
		Txt(L, X0, Y, FLinearColor(0.75f, 0.7f, 0.65f, Fade), S, false);
		const float TW = TextSize(V, S, false).X;
		Txt(V, X1 - TW, Y, bBig ? FLinearColor(1.f, 0.85f, 0.45f, Fade) : FLinearColor(0.95f, 0.92f, 0.85f, Fade), S, false);
		Y += (bBig ? 62.f : 40.f) * Sc;
	};
	Line(TEXT("Stages cleared"), FString::Printf(TEXT("%d / %d"), R.Stages, ScytheStages::Count), false);
	Line(TEXT("Combat score"), FString::Printf(TEXT("%lld"), R.BaseScore), false);
	Line(TEXT("Devil bonus"), FString::Printf(TEXT("%lld"), R.BossBonus), false);
	Line(TEXT("Speed bonus"), FString::Printf(TEXT("%lld"), R.TimeBonus), false);
	Line(TEXT("Difficulty multiplier"), FString::Printf(TEXT("x %.1f"), ScytheSession::ScoreMult()), false);
	DrawRect(FLinearColor(0.7f, 0.05f, 0.08f, Fade), X0, Y - 6.f, X1 - X0, 3.f);
	Y += 8.f * Sc;
	Line(TEXT("TOTAL"), FString::Printf(TEXT("%lld"), R.Total), true);
	Line(TEXT("Best style rank"), R.Rank, false);
	Line(TEXT("Ashes earned"), FString::Printf(TEXT("+%d"), R.Ashes), false);

	if (R.Placement >= 0)
	{
		const float Pulse = 0.7f + 0.3f * FMath::Sin(T * 6.f);
		Txt(R.Placement == 0 ? TEXT("NEW RECORD!") : FString::Printf(TEXT("#%d  ON THE LEADERBOARD"), R.Placement + 1), W * 0.5f, Y + 6.f, FLinearColor(1.f, 0.8f, 0.2f, Fade * Pulse), 1.6f, true, Big);
	}
	else
	{
		Txt(TEXT("Did not place in the top 10"), W * 0.5f, Y + 6.f, FLinearColor(0.6f, 0.55f, 0.5f, Fade), 1.0f, true);
	}
}

// ------------------------------------------------------------------ gameplay overlays

void AScytheHUD::DrawBossBar(UScytheDirector* D)
{
	AScytheBoss* B = D->GetBoss();
	if (!B) return;
	if (D->Flow != EScytheFlow::BossFight && D->Flow != EScytheFlow::BossIntro) return;

	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float BarW = FMath::Min(760.f, W * 0.42f);
	const float X = (W - BarW) * 0.5f;
	const float Y = H * 0.085f + 22.f; // top centre: never collides with the player's bars
	const float Ratio = B->GetHealthRatio();

	BossGhost = FMath::FInterpTo(BossGhost, Ratio, Dt, 2.2f);
	if (BossGhost < Ratio) BossGhost = Ratio;

	Txt(B->GetFoeName(), X, Y - TextSize(B->GetFoeName(), 1.4f, true).Y - 10.f, Bone, 1.4f, false, GEngine->GetLargeFont());
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.9f), X - 3.f, Y - 3.f, BarW + 6.f, 22.f);
	DrawRect(FLinearColor(0.12f, 0.f, 0.02f, 1.f), X, Y, BarW, 16.f);
	DrawRect(FLinearColor(0.9f, 0.7f, 0.2f, 0.9f), X, Y, BarW * BossGhost, 16.f);   // recent damage trail
	DrawRect(FLinearColor(0.72f, 0.03f, 0.06f, 1.f), X, Y, BarW * Ratio, 16.f);
	// phase notches
	const int32 Notches = (B->GetBossId() == 4) ? 2 : 1;
	for (int32 i = 1; i <= Notches; ++i)
	{
		const float F = (Notches == 2) ? (i == 1 ? 0.66f : 0.33f) : 0.5f;
		DrawRect(Bone, X + BarW * F - 1.f, Y - 3.f, 2.f, 22.f);
	}

	// poise
	const float Poise = B->GetPoiseRatio();
	const bool bBroken = B->IsPoiseBroken();
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.8f), X - 2.f, Y + 22.f, BarW * 0.5f + 4.f, 10.f);
	DrawRect(bBroken ? FLinearColor(1.f, 0.2f, 0.2f, 1.f) : FLinearColor(0.95f, 0.9f, 0.6f, 1.f), X, Y + 24.f, BarW * 0.5f * Poise, 6.f);
	if (bBroken)
	{
		const float Pulse = 0.6f + 0.4f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 14.f);
		Txt(TEXT("BROKEN  -  RIPOSTE!"), X + BarW * 0.5f + 16.f, Y + 18.f, FLinearColor(1.f, 0.25f, 0.2f, Pulse), 1.2f, false);
	}
}

void AScytheHUD::DrawBossIntro(UScytheDirector* D)
{
	AScytheBoss* B = D->GetBoss();
	if (!B) return;
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float T = D->FlowTime;
	UFont* Big = GEngine->GetLargeFont();

	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.9f), 0.f, 0.f, W, H * 0.12f);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.9f), 0.f, H * 0.88f, W, H * 0.12f);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, FMath::Clamp(1.f - T / 0.9f, 0.f, 1.f)), 0.f, 0.f, W, H); // fade in from the fog

	const float A = FMath::Clamp((T - 0.5f) / 0.7f, 0.f, 1.f);
	const float Shake = FMath::Clamp(1.f - T / 3.f, 0.f, 1.f) * 3.f;
	Slash(W * 0.15f, H * 0.62f, W * 0.85f, H * 0.58f, 3.f, FLinearColor(0.8f, 0.03f, 0.06f, A));
	Txt(B->GetFoeName(), W * 0.5f + FMath::FRandRange(-Shake, Shake), H * 0.66f, FLinearColor(0.96f, 0.93f, 0.86f, A), 4.4f, true, Big);
	Txt(FString(ScytheStages::BossTitle(B->GetBossId())), W * 0.5f, H * 0.66f + 90.f, FLinearColor(0.9f, 0.1f, 0.12f, FMath::Clamp((T - 1.f) / 0.7f, 0.f, 1.f)), 1.6f, true);
}

void AScytheHUD::DrawBlessings(UScytheDirector* D)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const bool bDoors = D->bDoorPhase;
	const int32 N = bDoors ? 2 : 3;
	const float CardW = bDoors ? FMath::Min(420.f, W * 0.32f) : FMath::Min(300.f, W * 0.24f);
	const float CardH = bDoors ? 190.f : 130.f;
	const float Gap = 30.f;
	const float Total = CardW * N + Gap * (N - 1);
	const float X0 = (W - Total) * 0.5f;
	const float Y0 = H * 0.42f;
	for (int32 i = 0; i < N; ++i)
	{
		const float X = X0 + i * (CardW + Gap);
		const bool bHot = Hot(X, Y0, CardW, CardH);
		const int32 Id = bDoors ? D->DoorChoices[i] : D->UpgradeChoices[i];
		const FLinearColor Tint = bDoors ? (Id == 1 ? FLinearColor(0.5f, 0.03f, 0.04f) : (Id == 2 ? FLinearColor(0.5f, 0.32f, 0.08f) : FLinearColor(0.25f, 0.25f, 0.32f))) : BrightBlood;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.8f), X - 3.f, Y0 - 3.f, CardW + 6.f, CardH + 6.f);
		DrawRect(bHot ? FLinearColor(0.35f, 0.02f, 0.05f, 0.98f) : FLinearColor(0.18f, 0.01f, 0.03f, 0.95f), X, Y0, CardW, CardH);
		DrawRect(Tint, X, Y0, CardW, 4.f);
		if (bDoors)
		{
			// a door: arch frame with a glow slit
			const float Dw = CardW * 0.22f, Dh = CardH * 0.55f;
			DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 1.f), X + CardW * 0.5f - Dw * 0.5f, Y0 + 18.f, Dw, Dh);
			DrawRect(Tint, X + CardW * 0.5f - Dw * 0.5f + 5.f, Y0 + 24.f, Dw - 10.f, 4.f);
		}
		Txt(FString::Printf(TEXT("[%d]"), i + 1), X + 12.f, Y0 + 14.f, Bone, 1.0f, false);
		Txt(bDoors ? UScytheDirector::DoorName(Id) : UScytheDirector::UpgradeName(Id), X + CardW * 0.5f, Y0 + (bDoors ? CardH * 0.62f : 44.f), FLinearColor(1.f, 0.86f, 0.5f, 1.f), 1.45f, true);
		Txt(bDoors ? UScytheDirector::DoorDesc(Id) : UScytheDirector::UpgradeDesc(Id), X + CardW * 0.5f, Y0 + (bDoors ? CardH * 0.8f : 84.f), Bone, 0.95f, true);
		if (bHot && bClick)
		{
			D->PickUpgrade(i);
			return;
		}
	}
}

void AScytheHUD::DrawGateMarker(UScytheDirector* D, AScythePlayer* P, float T)
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC || !P) return;
	const float W = Canvas->SizeX;
	const FVector Gate = D->GetGateLocation() + FVector(0.f, 0.f, 220.f);
	const float Dist = FVector::Dist2D(Gate, P->GetActorLocation()) / 100.f;
	const float Pulse = 0.65f + 0.35f * FMath::Sin(T * 5.f);

	FVector2D S;
	if (PC->ProjectWorldLocationToScreen(Gate, S) && S.X > 0.f && S.X < W && S.Y > 0.f && S.Y < Canvas->SizeY)
	{
		Skull(S.X, S.Y, 22.f, false, FLinearColor(1.f, 0.2f, 0.2f, Pulse));
		Txt(TEXT("FOG GATE"), S.X, S.Y + 34.f, FLinearColor(1.f, 0.85f, 0.8f, Pulse), 1.1f, true);
		Txt(FString::Printf(TEXT("%dm"), FMath::RoundToInt(Dist)), S.X, S.Y + 56.f, FLinearColor(1.f, 1.f, 1.f, 0.6f), 0.9f, true);
	}
	else
	{
		Txt(FString::Printf(TEXT("FOLLOW THE RED GLOW  -  fog gate %dm away"), FMath::RoundToInt(Dist)), W * 0.5f, 100.f, FLinearColor(1.f, 0.4f, 0.35f, Pulse), 1.1f, true);
	}
}

void AScytheHUD::DrawLockOn(AScythePlayer* P, float T)
{
	APlayerController* PC = GetOwningPlayerController();
	AScytheFoe* L = P ? P->GetLockTarget() : nullptr;
	if (!PC || !L || L->IsDead()) return;

	FVector2D S;
	const float HalfH = L->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (!PC->ProjectWorldLocationToScreen(L->GetActorLocation() + FVector(0.f, 0.f, HalfH * 0.55f), S)) return;

	const float R = 26.f + 3.f * FMath::Sin(T * 7.f);
	const FLinearColor C(1.f, 0.15f, 0.12f, 0.95f);
	const float A = R * 0.45f;
	DrawLine(S.X - R, S.Y - R, S.X - R + A, S.Y - R, C, 2.f); DrawLine(S.X - R, S.Y - R, S.X - R, S.Y - R + A, C, 2.f);
	DrawLine(S.X + R, S.Y - R, S.X + R - A, S.Y - R, C, 2.f); DrawLine(S.X + R, S.Y - R, S.X + R, S.Y - R + A, C, 2.f);
	DrawLine(S.X - R, S.Y + R, S.X - R + A, S.Y + R, C, 2.f); DrawLine(S.X - R, S.Y + R, S.X - R, S.Y + R - A, C, 2.f);
	DrawLine(S.X + R, S.Y + R, S.X + R - A, S.Y + R, C, 2.f); DrawLine(S.X + R, S.Y + R, S.X + R, S.Y + R - A, C, 2.f);
}

void AScytheHUD::DrawFeedback(AScythePlayer* P, float T)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	UFont* Big = GEngine->GetLargeFont();

	if (P->ParryFlash > 0.01f)
	{
		DrawRect(FLinearColor(0.75f, 0.85f, 1.f, P->ParryFlash * 0.22f), 0.f, 0.f, W, H);
		Txt(TEXT("PARRIED"), W * 0.5f, H * 0.34f, FLinearColor(0.8f, 0.9f, 1.f, P->ParryFlash), 3.4f, true, Big);
	}
	if (P->RiposteFlash > 0.01f)
	{
		DrawRect(FLinearColor(1.f, 0.1f, 0.05f, P->RiposteFlash * 0.18f), 0.f, 0.f, W, H);
		Txt(TEXT("RIPOSTE"), W * 0.5f + FMath::Sin(T * 60.f) * 3.f, H * 0.3f, FLinearColor(1.f, 0.82f, 0.25f, P->RiposteFlash), 4.f, true, Big);
	}
}

// ------------------------------------------------------------------ world-anchored marks

void AScytheHUD::DrawEnemies(AScythePlayer* P)
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC) return;

	for (TActorIterator<AScytheFoe> It(GetWorld()); It; ++It)
	{
		AScytheFoe* E = *It;
		if (!E || E->IsDead()) continue;
		const float HalfH = E->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const bool bHeavy = E->GetMaxHealth() >= 1500.f;
		// just above the visible body: top of the actor bounds, not a fixed guess
		FVector BoundsOrigin, BoundsExtent;
		E->GetActorBounds(true, BoundsOrigin, BoundsExtent);
		const FVector Head = FVector(BoundsOrigin.X, BoundsOrigin.Y, BoundsOrigin.Z + BoundsExtent.Z + 18.f);
		FVector2D S;
		if (!PC->ProjectWorldLocationToScreen(Head, S)) continue;
		const float Dist = FVector::Dist(E->GetActorLocation(), P->GetActorLocation());
		if (!E->IsBoss() && Dist > 2400.f) continue;

		if (!E->IsBoss() && (E->GetHealthRatio() < 0.999f || bHeavy))
		{
			const float W = bHeavy ? 120.f : 60.f;
			Bar(S.X - W * 0.5f, S.Y, W, 5.f, E->GetHealthRatio(), BrightBlood, Ink);
		}
		if (E->IsTelegraphing())
		{
			const float Pr = E->GetWindupProgress();
			Txt(TEXT("!"), S.X, S.Y - 60.f - Pr * 6.f, FLinearColor(1.f, 0.1f + (1.f - Pr) * 0.6f, 0.05f, 1.f), E->IsBoss() ? 3.6f : 2.4f, true, GEngine->GetLargeFont());
		}
	}

	// Abyssal Charge mark above the locked target
	if (P->IsCharging())
	{
		if (const AScytheFoe* T = P->GetChargeTarget())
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
	const float Res = FMath::Clamp(H / 1000.f, 0.75f, 1.8f);
	const float Pad = 36.f * Res;
	UFont* Big = GEngine->GetLargeFont();

	// ---- bottom-left: health + blood, two plain bars ----
	const float BarW = FMath::Min(440.f * Res, W * 0.3f);
	const float HpY = H - 96.f * Res;
	Bar(Pad, HpY, BarW, 14.f * Res, P->Health / P->MaxHealth, FLinearColor(0.85f, 0.12f, 0.16f, 1.f), Ink);
	Txt(TEXT("HP"), Pad, HpY - 22.f * Res, FLinearColor(0.85f, 0.85f, 0.9f, 0.8f), 0.8f, false);
	{
		const FString HpStr = FString::Printf(TEXT("%d"), FMath::CeilToInt(P->Health));
		Txt(HpStr, Pad + BarW - TextSize(HpStr, 0.8f, false).X, HpY - 22.f * Res, Bone, 0.8f, false);
	}

	const FLinearColor BloodFill = P->bHybrid ? FLinearColor(1.f, 0.5f, 0.1f, 1.f) : FLinearColor(0.78f, 0.1f, 0.45f, 1.f);
	const float BloodY = H - 62.f * Res;
	Bar(Pad, BloodY, BarW * 0.75f, 9.f * Res, P->Blood / P->MaxBlood, BloodFill, Ink);
	Txt(TEXT("BLOOD"), Pad + BarW * 0.75f + 12.f * Res, BloodY - 4.f * Res, FLinearColor(0.85f, 0.85f, 0.9f, 0.8f), 0.8f, false);
	if (P->NeedBloodFlash > 0.f)
	{
		DrawRect(FLinearColor(1.f, 0.2f, 0.2f, P->NeedBloodFlash * 0.5f), Pad, BloodY, BarW * 0.75f, 9.f * Res);
	}
	// one labelled row under the blood bar: each move lights up only when it is affordable
	{
		float HX = Pad;
		const float HY = BloodY + 18.f * Res;
		auto Hint = [&](const TCHAR* Key, const TCHAR* Name, float Cost)
		{
			const bool bOk = P->Blood >= Cost;
			const FString Label = FString::Printf(TEXT("%s %s"), Key, Name);
			Txt(Label, HX, HY, bOk ? Bone : FLinearColor(0.6f, 0.6f, 0.65f, 0.6f), 0.8f, false);
			HX += TextSize(Label, 0.8f, false).X + 22.f * Res;
		};
		Hint(bUsingPad ? TEXT("Y") : TEXT("E"), TEXT("FORM"), AScythePlayer::HybridCost);
		Hint(bUsingPad ? TEXT("B") : TEXT("Q"), TEXT("HEAL"), AScythePlayer::HealCost);
		Hint(bUsingPad ? TEXT("L2") : TEXT("RMB"), TEXT("CHARGE"), AScythePlayer::ChargeCost);
	}
	if (P->bHybrid)
	{
		Bar(Pad, BloodY + 14.f * Res, BarW * 0.75f, 4.f * Res, P->HybridTimeLeft / 12.f, FLinearColor(1.f, 0.6f, 0.15f, 1.f), Ink);
	}

	// ---- right: rank letter + combo, nothing else ----
	const float RX = W - 110.f * Res;
	const float RY = H * 0.2f;
	const float Shake = P->GetRankIndex() >= 4 ? FMath::Sin(T * 40.f) * 2.f : 0.f;
	Txt(P->GetRankName(), RX + Shake, RY, FLinearColor(1.f, 0.82f, 0.25f, 0.9f), 2.0f, true, Big);
	Bar(RX - 30.f * Res, RY + 62.f * Res, 60.f * Res, 4.f * Res, P->GetRankProgress(), FLinearColor(1.f, 0.82f, 0.25f, 1.f), Ink);
	if (P->Combo > 1)
	{
		Txt(FString::Printf(TEXT("%d HITS"), P->Combo), RX, RY + 96.f * Res, Bone, 1.0f, true, Big);
	}

	// ---- top: stage on the left, run info on the right ----
	const FScytheStageDef& Def = ScytheStages::Get(D->StageIndex);
	FString Sub;
	if (D->Flow == EScytheFlow::BossFight || D->Flow == EScytheFlow::BossIntro) Sub = TEXT("Boss");
	else if (D->Flow == EScytheFlow::GateOpen) Sub = TEXT("Enter the fog gate");
	else if (D->Flow != EScytheFlow::StageClear)
	{
		Sub = FString::Printf(TEXT("Wave %d / %d  -  %d left"), FMath::Max(1, D->WaveInStage), D->GetWavesInStage(), D->EnemiesAlive + D->EnemiesQueued);
	}
	Txt(FString::Printf(TEXT("%s"), Def.Name), Pad, 24.f * Res, Bone, 1.1f, false, Big);
	const float RowH = TextSize(Def.Name, 1.1f, true).Y + 6.f;
	Txt(Sub, Pad, 24.f * Res + RowH, FLinearColor(0.85f, 0.85f, 0.9f, 0.85f), 0.9f, false);
	const FString ScoreStr = FString::Printf(TEXT("%lld"), P->Score);
	const FString TimeStr = FormatTime(D->RunTime);
	Txt(ScoreStr, W - Pad - TextSize(ScoreStr, 1.1f, true).X, 24.f * Res, Bone, 1.1f, false, Big);
	Txt(TimeStr, W - Pad - TextSize(TimeStr, 0.9f, false).X, 24.f * Res + RowH, FLinearColor(0.85f, 0.85f, 0.9f, 0.7f), 0.9f, false);

	// controls hint: one quiet line, first seconds of a run only
	static const bool bFilming = FParse::Param(FCommandLine::Get(), TEXT("ScytheCaptureClean")) || FString(FCommandLine::Get()).Contains(TEXT("-ScytheCapture="));
	if (!bFilming && D->StageIndex == 0 && D->RunTime < 14.f)
	{
		const float A = FMath::Clamp((14.f - D->RunTime) / 3.f, 0.f, 1.f);
		Txt(bUsingPad ? TEXT("L-STICK move   X attack   A dodge   R1 parry (hold: block)   R-STICK click lock-on   L2 charge   Y form   B heal") : TEXT("WASD move   LMB attack   SPACE dodge   F parry (hold: block)   TAB lock-on"), W * 0.5f, H - 120.f * Res, FLinearColor(1.f, 1.f, 1.f, 0.75f * A), 0.9f, true);
	}
}

void AScytheHUD::DrawBanner(UScytheDirector* D, AScythePlayer* P)
{
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	UFont* Big = GEngine->GetLargeFont();

	if (D->Flow == EScytheFlow::Dying)
	{
		const float A = FMath::Clamp(D->FlowTime * 1.2f, 0.f, 1.f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, A * 0.55f), 0.f, 0.f, W, H);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, A * 0.85f), 0.f, H * 0.38f, W, H * 0.2f);
		Txt(TEXT("YOU DIED"), W * 0.5f, H * 0.4f, FLinearColor(0.75f, 0.03f, 0.05f, A), 6.f, true, Big);
		return;
	}
	if (D->Flow == EScytheFlow::StageClear)
	{
		const float A = FMath::Clamp(D->FlowTime * 1.5f, 0.f, 1.f) * FMath::Clamp((4.4f - D->FlowTime) / 0.6f, 0.f, 1.f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, A * 0.5f), 0.f, H * 0.36f, W, H * 0.22f);
		Txt(TEXT("DEVIL SLAIN"), W * 0.5f, H * 0.4f, FLinearColor(0.95f, 0.82f, 0.4f, A), 6.f, true, Big);
		Txt(D->BannerSub, W * 0.5f, H * 0.4f + 110.f, FLinearColor(0.93f, 0.9f, 0.82f, A), 1.3f, true);
		return;
	}

	if (D->BannerTitle.IsEmpty()) return;
	const bool bHold = D->bUpgradePending;
	const float In = FMath::Clamp(D->BannerAge / 0.25f, 0.f, 1.f);
	const float Out = bHold ? 1.f : FMath::Clamp((2.2f - D->BannerAge) / 0.5f, 0.f, 1.f);
	const float Fade = In * Out;
	if (Fade <= 0.f) return;

	// below the boss bar during a boss fight, near the top otherwise; a soft strip keeps it readable on any background
	const float BY = (D->Flow == EScytheFlow::BossFight) ? H * 0.21f : H * 0.12f;
	const FVector2D TS = TextSize(D->BannerTitle, 1.7f, true);
	const FVector2D SS = D->BannerSub.IsEmpty() ? FVector2D::ZeroVector : TextSize(D->BannerSub, 1.0f, false);
	const float StripW = FMath::Max(TS.X, SS.X) + 80.f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, Fade * 0.45f), (W - StripW) * 0.5f, BY - 8.f, StripW, TS.Y + (SS.Y > 0.f ? SS.Y + 6.f : 0.f) + 16.f);
	Txt(D->BannerTitle, W * 0.5f, BY, FLinearColor(1.f, 0.16f, 0.14f, Fade), 1.7f, true, Big);
	if (!D->BannerSub.IsEmpty())
	{
		Txt(D->BannerSub, W * 0.5f, BY + TS.Y + 6.f, FLinearColor(0.96f, 0.94f, 0.88f, Fade), 1.0f, true);
	}
}
