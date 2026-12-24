#include "CityHUD.h"
#include "CityGameMode.h"
#include "CityGenerator.h"
#include "CityMap.h"
#include "Wanderer.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

void ACityHUD::DrawCentred(const FString& Text, float Y, float Scale, float Alpha)
{
	UFont* Face = GEngine->GetLargeFont();
	float Width = 0.f;
	float Height = 0.f;
	GetTextSize(Text, Width, Height, Face, Scale);
	DrawText(Text, FLinearColor(0.82f, 0.85f, 0.88f, Alpha), (Canvas->ClipX - Width) * 0.5f, Y, Face, Scale);
}

void ACityHUD::Stroke(const FVector2D& A, const FVector2D& B, int32 Seed)
{
	// Two slightly wrong lines look like a pencil.
	FRandomStream Hand(Seed);
	for (int32 i = 0; i < 2; ++i)
	{
		DrawLine(A.X + Hand.FRandRange(-1.8f, 1.8f), A.Y + Hand.FRandRange(-1.8f, 1.8f), B.X + Hand.FRandRange(-1.8f, 1.8f), B.Y + Hand.FRandRange(-1.8f, 1.8f), FLinearColor(0.8f, 0.82f, 0.85f, 0.7f), 1.2f);
	}
}

void ACityHUD::DrawSketchMap(const ACityGenerator* City)
{
	const float Size = FMath::Min((Canvas->ClipY - 80.f) / CityMap::Height, 18.f);
	const float Left = (Canvas->ClipX - Size * CityMap::Width) * 0.5f;
	const float Bottom = (Canvas->ClipY + Size * CityMap::Height) * 0.5f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.82f), Left - 40.f, Bottom - Size * CityMap::Height - 20.f, Size * CityMap::Width + 80.f, Size * CityMap::Height + 40.f);

	for (int32 Row = 0; Row < CityMap::Height; ++Row)
	{
		for (int32 Col = 0; Col < CityMap::Width; ++Col)
		{
			const FIntPoint Here(Row, Col);
			const FCityCell* Cell = City->Find(Here);
			if (!Cell || !Cell->bExplored || !Cell->bFloor || Cell->Mark == TEXT('#'))
			{
				continue;
			}
			// Forward is up. Outline only the edges of open floor.
			const float X = Left + Col * Size;
			const float Y = Bottom - (Row + 1) * Size;
			const int32 Seed = Row * 100 + Col;
			const auto IsOpen = [City](int32 R, int32 C)
			{
				const FCityCell* Other = City->Find(FIntPoint(R, C));
				return Other && Other->bFloor && Other->Mark != TEXT('#');
			};
			if (!IsOpen(Row + 1, Col)) { Stroke(FVector2D(X, Y), FVector2D(X + Size, Y), Seed); }
			if (!IsOpen(Row - 1, Col)) { Stroke(FVector2D(X, Y + Size), FVector2D(X + Size, Y + Size), Seed + 1); }
			if (!IsOpen(Row, Col - 1)) { Stroke(FVector2D(X, Y), FVector2D(X, Y + Size), Seed + 2); }
			if (!IsOpen(Row, Col + 1)) { Stroke(FVector2D(X + Size, Y), FVector2D(X + Size, Y + Size), Seed + 3); }
			if (Cell->Mark == TEXT('H'))
			{
				Stroke(FVector2D(X + 3.f, Y + Size * 0.5f), FVector2D(X + Size - 3.f, Y + Size * 0.5f), Seed + 4);
			}
		}
	}

	if (const APawn* Pawn = GetOwningPawn())
	{
		const FIntPoint At = City->WorldToCell(Pawn->GetActorLocation());
		const float X = Left + (At.Y + 0.5f) * Size;
		const float Y = Bottom - (At.X + 0.5f) * Size;
		Stroke(FVector2D(X - 5.f, Y - 5.f), FVector2D(X + 5.f, Y + 5.f), 7);
		Stroke(FVector2D(X - 5.f, Y + 5.f), FVector2D(X + 5.f, Y - 5.f), 8);
	}
}

void ACityHUD::DrawHUD()
{
	Super::DrawHUD();
	const ACityGameMode* Mode = GetWorld()->GetAuthGameMode<ACityGameMode>();
	if (!Mode || !Canvas || !GEngine)
	{
		return;
	}
	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const AWanderer* Player = Cast<AWanderer>(GetOwningPawn());

	if (Player && Player->IsMapHeld() && Mode->IsPlaying() && Mode->GetCity())
	{
		DrawSketchMap(Mode->GetCity());
	}
	if (Mode->GetFade() > 0.f)
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, Mode->GetFade()), 0.f, 0.f, W, H);
	}

	if (Mode->GetPhase() == ECityPhase::Title)
	{
		DrawCentred(TEXT("BLAME!"), H * 0.34f, 3.f, 1.f);
		DrawCentred(TEXT("an adaptation"), H * 0.34f + 90.f, 1.f, 0.6f);
		DrawCentred(TEXT("WASD move    Shift run    C sneak    Space jump"), H * 0.66f, 1.f, 0.7f);
		DrawCentred(TEXT("Hold left mouse: emitter    Q scan    Hold Tab: map"), H * 0.66f + 34.f, 1.f, 0.7f);
		DrawCentred(TEXT("Press W to walk"), H * 0.66f + 90.f, 1.f, 0.9f);
	}
	else if (Mode->GetPhase() == ECityPhase::Ended && Mode->GetFade() > 0.95f)
	{
		DrawCentred(TEXT("The City continues."), H * 0.45f, 1.6f, 1.f);
		DrawCentred(TEXT("R  start again"), H * 0.45f + 80.f, 1.f, 0.6f);
	}
	else
	{
		if (!Mode->GetLine().IsEmpty())
		{
			DrawCentred(Mode->GetLine(), H * 0.82f, 1.15f, 0.95f);
		}
		if (!Mode->GetPrompt().IsEmpty() && Mode->GetFade() < 0.1f)
		{
			DrawCentred(Mode->GetPrompt(), H * 0.9f, 1.f, 0.55f);
		}
	}
}
