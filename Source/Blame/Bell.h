// A bell on a lamp post. The player can wind it and leave. After a while it rings, and everything near comes to look.
// The numbers match class Bell in Web/game.js.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Bell.generated.h"

UCLASS()
class BLAME_API ACityBell : public AActor
{
	GENERATED_BODY()

public:
	ACityBell();
	virtual void Tick(float DeltaSeconds) override;

	/** Hangs it on the lamp post at Post, facing Street. */
	void Setup(const FVector& Post, const FVector& Street);
	bool CanWind(const FVector& From) const;
	void Wind();
	/** Stops it and makes it ready again. */
	void MakeReady();
	/** Seconds until it rings, or 0 if it is not wound. */
	float GetTimeLeft() const { return Tolls == 0 && bWound ? Timer : 0.f; }

	UPROPERTY(EditAnywhere, Category = "Bell") float ReachDistance = 280.f;
	UPROPERTY(EditAnywhere, Category = "Bell") float WindSeconds = 6.f;       // from winding it to the first stroke
	UPROPERTY(EditAnywhere, Category = "Bell") float StrokeSeconds = 2.4f;
	UPROPERTY(EditAnywhere, Category = "Bell") int32 Strokes = 3;
	UPROPERTY(EditAnywhere, Category = "Bell") float NoiseRadius = 4200.f;
	UPROPERTY(EditAnywhere, Category = "Bell") float RewindSeconds = 20.f;    // after the last stroke, before it can be wound again

private:
	UPROPERTY() TObjectPtr<USceneComponent> Body;      // swings
	UPROPERTY() TObjectPtr<USceneComponent> Crank;     // turns while it is wound

	FVector Spot = FVector::ZeroVector;      // where the noise is, on the street
	float Timer = 0.f;
	float Swing = 0.f;
	float SwingTime = 0.f;
	int32 Tolls = 0;
	bool bWound = false;
};
