#include "Horn.h"
#include "CityGameMode.h"
#include "CityLook.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

ACityHorn::ACityHorn()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ACityHorn::Setup(const FVector& Post, const FVector& Street)
{
	SetActorLocation(Post);
	SetActorRotation(FRotator(0.f, (Street - Post).Rotation().Yaw, 0.f));
	UMaterialInstanceDynamic* Metal = CityLook::Paint(this, CityLook::ESurface::Metal, FLinearColor(0.3f, 0.3f, 0.31f));
	if (!CityLook::AddModel(this, RootComponent, TEXT("horn_body"), Metal))
	{
		CityLook::AddShape(this, RootComponent, CityLook::EShape::Cube, FVector(26.f, 0.f, 158.f), FVector(44.f, 40.f, 40.f), Metal);
	}
	CityLook::AddModel(this, RootComponent, TEXT("horn_throat"), CityLook::Paint(this, CityLook::ESurface::Metal, FLinearColor(0.02f, 0.02f, 0.022f)));
}

bool ACityHorn::CanListen(const FVector& From) const
{
	const FVector Here = GetActorLocation();
	return Timer <= 0.f && FVector::Dist2D(From, Here) < ReachDistance && FMath::Abs(From.Z - Here.Z) < 300.f;
}

void ACityHorn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const ACityGameMode* Mode = GetWorld()->GetAuthGameMode<ACityGameMode>();
	if (Mode && Mode->IsPlaying())
	{
		Timer = FMath::Max(0.f, Timer - DeltaSeconds);
	}
}
