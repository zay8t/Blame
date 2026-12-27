// The pale shape of whoever left a record. It walks the way they once took, from the record to the next place to rest,
// and waits for the player on the way. Nothing else can see it. The numbers match class Echo in Web/game.js.
#pragma once
#include "CoreMinimal.h"
#include "CityLook.h"
#include "GameFramework/Actor.h"
#include "Echo.generated.h"

UCLASS()
class BLAME_API AEcho : public AActor
{
	GENERATED_BODY()

public:
	AEcho();
	virtual void Tick(float DeltaSeconds) override;

	/** Returns false if there is no open way. */
	bool Setup(const FVector& From, const FVector& To);
	bool IsOver() const { return bFading && Glow <= 0.f; }

	UPROPERTY(EditAnywhere, Category = "Echo") float WalkSpeed = 290.f;
	UPROPERTY(EditAnywhere, Category = "Echo") float WaitDistance = 1100.f;     // it stops when the player falls this far behind
	UPROPERTY(EditAnywhere, Category = "Echo") float MostSeconds = 200.f;

private:
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Paint;
	FCityFigure Figure;
	TArray<FVector> Way;
	float Age = 0.f;
	float Glow = 0.f;
	bool bFading = false;
};
