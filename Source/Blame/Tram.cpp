#include "Tram.h"
#include "CityGameMode.h"
#include "CityGenerator.h"
#include "CityLook.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Wanderer.h"

ATram::ATram()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ATram::Setup(float FirstWait)
{
	Wait = FirstWait;
	UMaterialInstanceDynamic* Shell = CityLook::Paint(this, CityLook::ESurface::Metal, FLinearColor(0.08f, 0.082f, 0.086f));
	const auto Quiet = [](UStaticMeshComponent* Piece)
	{
		if (Piece)
		{
			Piece->SetCastShadow(false);
			Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		return Piece != nullptr;
	};
	if (!Quiet(CityLook::AddModel(this, RootComponent, TEXT("tram_body"), Shell)))
	{
		Quiet(CityLook::AddShape(this, RootComponent, CityLook::EShape::Cube, FVector::ZeroVector, FVector(420.f, 7600.f, 520.f), Shell));
	}
	if (CityLook::Has(CityLook::ESurface::Light))
	{
		Quiet(CityLook::AddModel(this, RootComponent, TEXT("tram_glow"), CityLook::Paint(this, CityLook::ESurface::Light, FLinearColor(9.f, 9.6f, 10.4f))));
	}
	SetActorHiddenInGame(true);
}

void ATram::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const ACityGameMode* Mode = GetWorld()->GetAuthGameMode<ACityGameMode>();
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Mode || !Mode->GetCity() || !Player)
	{
		return;
	}
	if (!bRunning)
	{
		if ((Wait -= DeltaSeconds) > 0.f)
		{
			return;
		}
		// One of the rails ahead, or just behind the player.
		const double From = Player->GetActorLocation().X;
		TArray<float> Near;
		for (const float Line : Mode->GetCity()->GetTramLines())
		{
			if (Line > From - 2000.f && Line < From + LineDistance)
			{
				Near.Add(Line);
			}
		}
		if (Near.Num() == 0)
		{
			Wait = 5.f;
			return;
		}
		bRunning = true;
		Heading = FMath::RandBool() ? 1.f : -1.f;
		SetActorLocation(FVector(Near[FMath::RandRange(0, Near.Num() - 1)], -Heading * Reach, ACityGenerator::TramHeight - 480.f));
		SetActorHiddenInGame(false);
	}
	FVector At = GetActorLocation();
	At.Y += Heading * Speed * DeltaSeconds;
	SetActorLocation(At);
	if (At.Y * Heading > Reach)
	{
		bRunning = false;
		Wait = FMath::FRandRange(10.f, 30.f);
		SetActorHiddenInGame(true);
	}
}
