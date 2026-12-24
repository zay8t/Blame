// A human who can be greeted and scanned.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Survivor.generated.h"

class UStaticMeshComponent;

UCLASS()
class BLAME_API ASurvivor : public AActor
{
	GENERATED_BODY()

public:
	ASurvivor();
	virtual void BeginPlay() override;

	FString Greeting;
	FString ScanResult;
	bool bAtEdge = false;
	bool bGreeted = false;

private:
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
};
