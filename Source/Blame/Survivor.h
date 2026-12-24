// A human who can be greeted and scanned.
#pragma once
#include "CoreMinimal.h"
#include "CityLook.h"
#include "GameFramework/Actor.h"
#include "Survivor.generated.h"

UCLASS()
class BLAME_API ASurvivor : public AActor
{
	GENERATED_BODY()

public:
	ASurvivor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	FString Greeting;
	FString ScanResult;
	bool bGreeted = false;

private:
	FCityFigure Figure;
};
