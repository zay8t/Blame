#include "Echo.h"
#include "CityGameMode.h"
#include "CityGenerator.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Wanderer.h"

AEcho::AEcho()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

bool AEcho::Setup(const FVector& From, const FVector& To)
{
	const ACityGameMode* Mode = GetWorld()->GetAuthGameMode<ACityGameMode>();
	SetActorLocation(FVector(From.X, From.Y, 0.f));
	if (!Mode->GetCity()->FindPath(From, To, Way) || Way.Num() == 0)
	{
		return false;
	}
	const bool bLight = CityLook::Has(CityLook::ESurface::Light);
	Paint = CityLook::Paint(this, bLight ? CityLook::ESurface::Light : CityLook::ESurface::Cloth, FLinearColor::Black);
	FFigureStyle Style;
	Style.Body = TEXT("survivor2");
	Style.Ghost = Paint;
	Figure.Build(this, RootComponent, Style);
	return true;
}

void AEcho::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const ACityGameMode* Mode = GetWorld()->GetAuthGameMode<ACityGameMode>();
	const AWanderer* Player = Cast<AWanderer>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Mode || !Player || !Mode->IsPlaying() || !Figure.IsBuilt())
	{
		return;
	}
	Age += DeltaSeconds;
	const FVector Here = GetActorLocation();
	const FVector Them = Player->GetActorLocation();
	const bool bWaits = FVector::Dist2D(Here, Them) > WaitDistance;
	FVector Facing = (Them - Here).GetSafeNormal2D();      // it looks back while it waits
	if (Way.Num() == 0 || Age > MostSeconds)
	{
		bFading = true;
	}
	else if (!bWaits)
	{
		const FVector Next(Way[0].X, Way[0].Y, 0.f);
		Facing = (Next - Here).GetSafeNormal2D();
		SetActorLocation(FMath::VInterpConstantTo(Here, Next, DeltaSeconds, WalkSpeed));
		if (FVector::Dist2D(GetActorLocation(), Next) < 10.f)
		{
			Way.RemoveAt(0);
		}
	}
	if (!Facing.IsNearlyZero())
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Facing.Rotation(), DeltaSeconds, 6.f));
	}
	Figure.Animate(bWaits || bFading ? 0.f : WalkSpeed, 0.f, 0.f, 0.f, false, DeltaSeconds);
	Glow = FMath::Clamp(Glow + (bFading ? -DeltaSeconds : DeltaSeconds) / 1.2f, 0.f, 1.f);
	const float Bright = 0.1f * Glow * (0.85f + 0.15f * FMath::Sin(Age * 9.f));
	Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(Bright * 0.8f, Bright * 0.92f, Bright));
}
