#include "Survivor.h"
#include "Components/SceneComponent.h"

ASurvivor::ASurvivor()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ASurvivor::BeginPlay()
{
	Super::BeginPlay();
	FFigureStyle Style;
	static const TCHAR* const Bodies[] = { TEXT("survivor"), TEXT("survivor2"), TEXT("survivor3") };
	Style.Body = Bodies[FMath::RandRange(0, 2)];
	Style.Cloth = FLinearColor(0.08f, 0.082f, 0.086f);
	Style.Scale = FMath::FRandRange(0.9f, 1.02f);
	Style.bPack = FMath::FRand() < 0.4f;
	Figure.Build(this, RootComponent, Style);
	Figure.Clock = FMath::FRandRange(0.f, 20.f);
}

void ASurvivor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Figure.Sit(DeltaSeconds);
}
