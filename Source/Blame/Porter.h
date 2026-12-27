// A machine taller than the walls. It walks along the whole City on four legs, one pair on each side of the map,
// with a block of streets on its back. It never looks down. Each footfall shakes the ground and drowns out footsteps for a moment.
// The numbers match class Porter in Web/game.js.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Porter.generated.h"

class UPointLightComponent;

UCLASS()
class BLAME_API APorter : public AActor
{
	GENERATED_BODY()

public:
	APorter();
	virtual void Tick(float DeltaSeconds) override;

	void Setup();
	bool IsWalking() const { return bWalking; }

	UPROPERTY(EditAnywhere, Category = "Porter") float WalkSpeed = 900.f;
	UPROPERTY(EditAnywhere, Category = "Porter") float StepSeconds = 2.2f;      // from one footfall to the next
	UPROPERTY(EditAnywhere, Category = "Porter") float ThudSeconds = 1.1f;      // how long a footfall covers other sounds
	UPROPERTY(EditAnywhere, Category = "Porter") float ThudDistance = 7000.f;   // along the City, from the middle of the body
	UPROPERTY(EditAnywhere, Category = "Porter") float StartDistance = 26000.f;
	UPROPERTY(EditAnywhere, Category = "Porter") float EndDistance = 30000.f;

private:
	void Pose();
	void Footfall(const FVector& Them);

	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Hips;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Knees;
	UPROPERTY() TObjectPtr<UPointLightComponent> Sweep;      // its lamps, on the street below

	bool bWalking = false;
	bool bMet = false;
	float Heading = 1.f;     // 1 walks away from the start of the map, -1 towards it
	float Wait = 30.f;       // before it comes by
	float Gait = 0.f;        // in steps. A pair of feet lands at every whole number
};
