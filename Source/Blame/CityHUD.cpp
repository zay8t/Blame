#include "CityHUD.h"
#include "CityGameMode.h"
#include "CityGenerator.h"
#include "Wanderer.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture.h"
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
	const int32 Rows = City->GetRows();
	// The acts are long, so the map follows the player.
	constexpr int32 Span = 56;
	const APawn* Walker = GetOwningPawn();
	const int32 Here0 = Walker ? City->WorldToCell(Walker->GetActorLocation()).X : 0;
	const int32 From = FMath::Clamp(Here0 - Span / 2, 0, FMath::Max(0, Rows - Span));
	const int32 Shown = FMath::Min(Span, Rows);
	const float Size = FMath::Min3((Canvas->ClipY - 80.f) / Shown, (Canvas->ClipX - 100.f) / CityActs::Width, 18.f);
	const float Left = (Canvas->ClipX - Size * CityActs::Width) * 0.5f;
	const float Bottom = (Canvas->ClipY + Size * Shown) * 0.5f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.82f), Left - 40.f, Bottom - Size * Shown - 20.f, Size * CityActs::Width + 80.f, Size * Shown + 40.f);

	for (int32 Row = From; Row < From + Shown; ++Row)
	{
		for (int32 Col = 0; Col < CityActs::Width; ++Col)
		{
			const FIntPoint Here(Row, Col);
			const FCityCell* Cell = City->Find(Here);
			if (!Cell || !Cell->bExplored || !Cell->bFloor || Cell->Mark == TEXT('#'))
			{
				continue;
			}
			// Forward is up. Outline only the edges of open floor.
			const float X = Left + Col * Size;
			const float Y = Bottom - (Row - From + 1) * Size;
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

	// Bells, listening horns and broken lamps, where the player has been.
	const auto Signs = [&](const TArray<FVector>& Spots, const TArray<FVector2D>& Shape, bool bShut)
	{
		for (const FVector& Spot : Spots)
		{
			const FIntPoint Where = City->WorldToCell(Spot);
			const FCityCell* Cell = City->Find(Where);
			if (!Cell || !Cell->bExplored || Where.X < From || Where.X >= From + Shown)
			{
				continue;
			}
			const FVector2D Middle(Left + (Where.Y + 0.5f) * Size, Bottom - (Where.X - From + 0.5f) * Size);
			for (int32 i = 0; i < Shape.Num() - (bShut ? 0 : 1); ++i)
			{
				Stroke(Middle + Shape[i], Middle + Shape[(i + 1) % Shape.Num()], Where.X * 100 + Where.Y + 5 + i);
			}
		}
	};
	if (const ACityGameMode* Mode = GetWorld()->GetAuthGameMode<ACityGameMode>())
	{
		Signs(Mode->ListBells(), { FVector2D(-7.f, 5.f), FVector2D(7.f, 5.f), FVector2D(0.f, -8.f) }, true);
		Signs(Mode->ListHorns(), { FVector2D(8.f, -8.f), FVector2D(-7.f, 0.f), FVector2D(8.f, 8.f) }, false);
		Signs(City->ListBrokenLamps(), { FVector2D(-7.f, 0.f), FVector2D(0.f, -7.f), FVector2D(7.f, 0.f), FVector2D(0.f, 7.f) }, true);
	}

	if (const APawn* Pawn = GetOwningPawn())
	{
		const FIntPoint At = City->WorldToCell(Pawn->GetActorLocation());
		const float X = Left + (At.Y + 0.5f) * Size;
		const float Y = Bottom - (At.X - From + 0.5f) * Size;
		Stroke(FVector2D(X - 5.f, Y - 5.f), FVector2D(X + 5.f, Y + 5.f), 7);
		Stroke(FVector2D(X - 5.f, Y + 5.f), FVector2D(X + 5.f, Y - 5.f), 8);
	}
}

void ACityHUD::DrawHUD()
{
	Super::DrawHUD();
	ACityGameMode* Mode = GetWorld()->GetAuthGameMode<ACityGameMode>();
	if (!Mode || !Canvas || !GEngine)
	{
		return;
	}
	Mode->PollRebind();
	if (Mode->GetPage() == EMenuPage::Photo)
	{
		if (Mode->TickPhoto())
		{
			DrawCentred(TEXT("Move and look as usual. Jump and sneak go up and down. Click to save a picture. Esc or P to leave"), Canvas->ClipY * 0.945f, 0.8f, 0.5f);
		}
		return;
	}
	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const AWanderer* Player = Cast<AWanderer>(GetOwningPawn());

	if (Player && Player->IsMapHeld() && Mode->IsPlaying() && Mode->GetCity())
	{
		DrawSketchMap(Mode->GetCity());
	}
	if (Mode->GetPhase() == ECityPhase::Film)
	{
		// The film is 2.35 to 1. It fills the width and leaves black above and below.
		DrawRect(FLinearColor::Black, 0.f, 0.f, W, H);
		if (UTexture* Film = Mode->GetFilm())
		{
			const float Tall = FMath::Min(H, W * 354.f / 832.f);
			const float Wide = Tall * 832.f / 354.f;
			DrawTexture(Film, (W - Wide) * 0.5f, (H - Tall) * 0.5f, Wide, Tall, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Opaque);
		}
		DrawCentred(Mode->GetPrompt(), H * 0.945f, 0.8f, 0.5f);
		return;
	}
	if (Mode->GetFade() > 0.f)
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, Mode->GetFade()), 0.f, 0.f, W, H);
	}

	if (Mode->GetPhase() == ECityPhase::Scene)
	{
		DrawRect(FLinearColor::Black, 0.f, 0.f, W, H * 0.11f);
		DrawRect(FLinearColor::Black, 0.f, H * 0.89f, W, H * 0.11f);
	}
	if (Mode->GetPage() != EMenuPage::None)
	{
		DrawMenu(Mode);
		return;
	}
	if (Mode->GetPhase() == ECityPhase::ActDone && Mode->GetFade() > 0.9f)
	{
		DrawCentred(Mode->GetAct().Outro, H * 0.46f, 1.3f, 0.9f);
		DrawCentred(Mode->GetResult(), H * 0.46f + 64.f, 0.95f, 0.55f);
		return;
	}
	if (Mode->GetPhase() == ECityPhase::Ended && Mode->GetPhaseTime() > 11.f)
	{
		// The credits rise past, then wait for a key.
		const float Rise = (Mode->GetPhaseTime() - 11.f) * 46.f;
		DrawCredits(H - Rise);
		if (Rise > H + 34.f * CityActs::CreditCount)
		{
			DrawCentred(TEXT("Enter  title screen"), H * 0.5f, 1.f, 0.6f);
		}
		return;
	}
	if (Mode->GetPhase() == ECityPhase::Ended && Mode->GetFade() > 0.95f)
	{
		DrawCentred(Mode->GetAct().Outro, H * 0.45f, 1.4f, 1.f);
		DrawCentred(Mode->GetResult(), H * 0.45f + 64.f, 0.95f, 0.55f);
		return;
	}
	if (Mode->IsPlaying())
	{
		// What a listening horn hears, marked even behind walls.
		const FLinearColor Mark(0.85f, 0.92f, 1.f, 0.85f * Mode->GetListenAlpha());
		for (const FVector& Heard : Mode->GetHeard())
		{
			const FVector At = Project(Heard + FVector(0.f, 0.f, 40.f));
			if (At.Z > 0.f)
			{
				const float R = H * 0.013f;
				const float X = static_cast<float>(At.X);
				const float Y = static_cast<float>(At.Y);
				// A dark line under the light one, so it shows against bright fog too.
				for (const bool bDark : { true, false })
				{
					const FLinearColor Ink = bDark ? FLinearColor(0.01f, 0.012f, 0.015f, Mark.A) : Mark;
					const float Width = bDark ? 6.f : 2.5f;
					DrawLine(X - R, Y, X, Y - R, Ink, Width);
					DrawLine(X, Y - R, X + R, Y, Ink, Width);
					DrawLine(X + R, Y, X, Y + R, Ink, Width);
					DrawLine(X, Y + R, X - R, Y, Ink, Width);
				}
			}
		}
	}
	if (Mode->GetCardAlpha() > 0.f)
	{
		DrawCentred(Mode->IsDeep() ? FString(TEXT("ENDLESS DESCENT")) : FString::Printf(TEXT("ACT %d"), Mode->GetActNumber()), H * 0.36f, 1.f, 0.7f * Mode->GetCardAlpha());
		DrawCentred(Mode->GetAct().Name, H * 0.36f + 36.f, 2.2f, Mode->GetCardAlpha());
	}
	if (!Mode->GetLine().IsEmpty())
	{
		DrawCentred(Mode->GetLine(), H * 0.82f, 1.15f, 0.95f);
	}
	if (!Mode->GetPrompt().IsEmpty() && Mode->GetFade() < 0.1f)
	{
		DrawCentred(Mode->GetPrompt(), H * (Mode->GetPhase() == ECityPhase::Scene ? 0.93f : 0.9f), 1.f, 0.55f);
	}
}

void ACityHUD::DrawCredits(float Top)
{
	float Y = Top;
	for (const TCHAR* Entry : CityActs::Credits)
	{
		const bool bHeading = Entry[0] == TEXT('#');
		if (Y > -60.f && Y < Canvas->ClipY && Entry[0] != 0)
		{
			DrawCentred(bHeading ? Entry + 1 : Entry, Y, bHeading ? 1.3f : 1.f, bHeading ? 1.f : 0.65f);
		}
		Y += bHeading ? 42.f : 32.f;
	}
}

void ACityHUD::DrawMenu(const ACityGameMode* Mode)
{
	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const EMenuPage Page = Mode->GetPage();
	DrawRect(FLinearColor(0.f, 0.f, 0.f, Page == EMenuPage::Main ? 0.35f : 0.78f), 0.f, 0.f, W, H);

	float Y = H * 0.4f;
	if (Page == EMenuPage::Main)
	{
		DrawCentred(TEXT("BLAME!"), H * 0.18f, 3.f, 1.f);
		DrawCentred(TEXT("an adaptation"), H * 0.18f + 90.f, 1.f, 0.6f);
	}
	else if (Page == EMenuPage::Controls)
	{
		DrawCentred(TEXT("CONTROLS"), H * 0.1f, 1.8f, 0.9f);
		DrawCentred(TEXT("Choose one and press Enter, then press its new key. A gamepad also works."), H * 0.1f + 60.f, 0.9f, 0.6f);
		Y = H * 0.1f + 105.f;
	}
	else if (Page == EMenuPage::Credits)
	{
		DrawCredits(H * 0.05f);
		Y = H * 0.88f;
	}
	else if (Page == EMenuPage::Finds)
	{
		DrawRect(FLinearColor::Black, 0.f, 0.f, W, H);
		DrawCentred(TEXT("SOMETHING LEFT ON THE STAIRS"), H * 0.2f, 1.6f, 0.9f);
		DrawCentred(Mode->HasSecondFind() ? TEXT("The dare held. You can carry two things further down.") : TEXT("You can carry one thing further down."), H * 0.2f + 60.f, 0.9f, 0.6f);
		Y = H * 0.4f;
	}
	else if (Page == EMenuPage::Records)
	{
		// The chosen act's records stand above the list of acts.
		DrawCentred(TEXT("RECORDS"), H * 0.06f, 1.8f, 0.9f);
		Y = H * 0.06f + 70.f;
		const TArray<FMenuEntry> Acts = Mode->GetMenu();
		if (Acts.IsValidIndex(Mode->GetMenuIndex()) && Acts[Mode->GetMenuIndex()].Item == EMenuItem::Records)
		{
			for (const FString& Text : Mode->ReadRecords(Acts[Mode->GetMenuIndex()].Value))
			{
				DrawCentred(Text, Y, 0.95f, 0.85f);
				Y += 32.f;
			}
		}
		Y = H * 0.48f;
	}
	else
	{
		static const TCHAR* const Titles[] = { TEXT(""), TEXT(""), TEXT("PAUSED"), TEXT("SETTINGS"), TEXT("ACTS"), TEXT("") };
		DrawCentred(Titles[static_cast<int32>(Page)], H * 0.2f, 1.8f, 0.9f);
		if (Page == EMenuPage::Pause)
		{
			DrawCentred(Mode->ListFinds(), H * 0.2f + 62.f, 0.8f, 0.55f);
			DrawCentred(Mode->DescribeDare(), H * 0.2f + 88.f, 0.8f, 0.55f);
		}
		Y = H * 0.34f;
	}

	const TArray<FMenuEntry> Menu = Mode->GetMenu();
	// Long lists close up to fit the screen.
	const float Gap = Page == EMenuPage::Controls ? 36.f : FMath::Min(44.f, (H * 0.91f - Y) / FMath::Max(1, Menu.Num()));
	for (int32 i = 0; i < Menu.Num(); ++i)
	{
		const bool bHere = i == Mode->GetMenuIndex();
		DrawCentred(bHere ? FString::Printf(TEXT("-  %s  -"), *Menu[i].Text) : Menu[i].Text, Y, FMath::Min(1.2f, Gap / 30.f), bHere ? 1.f : 0.45f);
		Y += Gap;
	}
	DrawCentred(TEXT("Arrows or W S choose      A D change      Enter select"), H * 0.93f, 0.8f, 0.4f);
}
