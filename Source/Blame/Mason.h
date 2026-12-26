// One of the machines that never stopped building. It comes down on a cable into a street ahead of the player,
// welds for a while and goes up again. It harms nobody, and enemies hardly hear footsteps beside its torch.
// The numbers match class Mason in Web/game.js.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Mason.generated.h"

class ULineBatchComponent;
class UPointLightComponent;

UCLASS()
class BLAME_API AMason : public AActor
{
	GENERATED_BODY()

public:
	AMason();
	virtual void Tick(float DeltaSeconds) override;

	void Setup(const FVector& Start);

	UPROPERTY(EditAnywhere, Category = "Mason") float TravelSpeed = 900.f;
	UPROPERTY(EditAnywhere, Category = "Mason") float HangHeight = 5200.f;   // while it travels, above most walls
	UPROPERTY(EditAnywhere, Category = "Mason") float WorkHeight = 820.f;
	UPROPERTY(EditAnywhere, Category = "Mason") float DropSeconds = 5.f;
	UPROPERTY(EditAnywhere, Category = "Mason") float WeldSeconds = 16.f;
	UPROPERTY(EditAnywhere, Category = "Mason") float RoarDistance = 1400.f;

private:
	enum class EStep : uint8 { Travel, Drop, Weld, Lift };

	bool ChooseStreet(const FVector& Near);
	void SetStep(EStep New);
	void DrawTorch(bool bLit);

	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Arms;
	UPROPERTY() TObjectPtr<ULineBatchComponent> Sparks;
	UPROPERTY() TObjectPtr<UPointLightComponent> Torch;

	EStep Step = EStep::Travel;
	FVector Street = FVector::ZeroVector;
	bool bHasStreet = false;
	bool bMet = false;
	float StepTime = 0.f;
	float Wait = 6.f;      // before it looks for a street
	float Hiss = 0.f;
	float Clock = 0.f;
};
