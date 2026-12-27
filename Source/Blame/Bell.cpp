#include "Bell.h"
#include "CityAudio.h"
#include "CityGameMode.h"
#include "CityLook.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	constexpr float HangHeight = 262.f;      // of the bell's pivot above the street
	constexpr float HangOut = 34.f;          // from the middle of the post
}

ACityBell::ACityBell()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ACityBell::Setup(const FVector& Post, const FVector& Street)
{
	Spot = Street;
	SetActorLocation(Post);
	SetActorRotation(FRotator(0.f, (Street - Post).Rotation().Yaw, 0.f));
	UMaterialInstanceDynamic* Metal = CityLook::Paint(this, CityLook::ESurface::Metal, FLinearColor(0.3f, 0.3f, 0.31f));
	Body = CityLook::AddJoint(this, RootComponent, FVector(HangOut, 0.f, HangHeight));
	Crank = CityLook::AddJoint(this, RootComponent, FVector(18.f, 0.f, 118.f));
	if (!CityLook::AddModel(this, RootComponent, TEXT("bell_mount"), Metal))
	{
		CityLook::AddShape(this, RootComponent, CityLook::EShape::Cube, FVector(HangOut * 0.5f, 0.f, HangHeight + 6.f), FVector(HangOut + 12.f, 6.f, 6.f), Metal);
	}
	if (!CityLook::AddModel(this, Body, TEXT("bell_body"), Metal))
	{
		CityLook::AddShape(this, Body, CityLook::EShape::Cylinder, FVector(0.f, 0.f, -26.f), FVector(40.f, 40.f, 40.f), Metal);
	}
	if (!CityLook::AddModel(this, Crank, TEXT("bell_crank"), Metal))
	{
		CityLook::AddShape(this, Crank, CityLook::EShape::Cube, FVector(3.f, 0.f, 11.f), FVector(3.f, 4.f, 24.f), Metal);
	}
}

bool ACityBell::CanWind(const FVector& From) const
{
	return !bWound && Timer <= 0.f && FVector::Dist2D(From, GetActorLocation()) < ReachDistance && FMath::Abs(From.Z - Spot.Z) < 300.f;
}

void ACityBell::Wind()
{
	bWound = true;
	Tolls = 0;
	Timer = WindSeconds;
	CityAudio::PlayAt(GetWorld(), ECitySound::Switch, GetActorLocation(), 0.5f, 2000.f);
}

void ACityBell::MakeReady()
{
	bWound = false;
	Tolls = 0;
	Timer = 0.f;
	Swing = 0.f;
}

void ACityBell::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ACityGameMode* Mode = GetWorld()->GetAuthGameMode<ACityGameMode>();
	if (!Mode || !Mode->IsPlaying())
	{
		return;
	}
	if (Timer > 0.f && (Timer -= DeltaSeconds) <= 0.f && bWound)
	{
		CityAudio::PlayAt(GetWorld(), ECitySound::Bell, GetActorLocation() + FVector(0.f, 0.f, HangHeight), 1.f, 9000.f);
		Swing = 26.f;
		SwingTime = 0.f;
		bWound = ++Tolls < Strokes;
		Timer = bWound ? StrokeSeconds : RewindSeconds;
		Mode->ReportNoise(Spot, NoiseRadius);
	}
	if (Swing > 0.1f)
	{
		SwingTime += DeltaSeconds;
		Swing *= FMath::Exp(-0.9f * DeltaSeconds);
		Body->SetRelativeRotation(FRotator(0.f, 0.f, Swing * FMath::Sin(SwingTime * 5.2f)));
	}
	if (GetTimeLeft() > 0.f)
	{
		Crank->SetRelativeRotation(FRotator(0.f, 0.f, -90.f * Timer));
	}
}
