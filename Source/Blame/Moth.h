// A small machine that lives around a lamp. It is harmless by itself. If the player walks past upright
// it follows them and chirps, and everything near hears the chirp.
// Sneaking bores it, running far enough loses it, and ash or a GBE blast scatters it.
// The numbers match class Moth in Web/game.js.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Moth.generated.h"

class ACityGameMode;
class AWanderer;

UCLASS()
class BLAME_API AMoth : public AActor
{
	GENERATED_BODY()

public:
	AMoth();
	virtual void Tick(float DeltaSeconds) override;

	void Setup(const FVector& InLamp);
	/** Frightens it back to its lamp. */
	void Scatter();
	bool IsFollowing() const { return bFollows; }

	UPROPERTY(EditAnywhere, Category = "Moth") float NoticeDistance = 480.f;
	UPROPERTY(EditAnywhere, Category = "Moth") float LoseDistance = 1500.f;
	UPROPERTY(EditAnywhere, Category = "Moth") float Speed = 480.f;
	UPROPERTY(EditAnywhere, Category = "Moth") float ChirpSeconds = 2.6f;
	UPROPERTY(EditAnywhere, Category = "Moth") float ChirpNoise = 1300.f;
	UPROPERTY(EditAnywhere, Category = "Moth") float BoredSeconds = 5.f;    // of sneaking
	UPROPERTY(EditAnywhere, Category = "Moth") float ShySeconds = 18.f;     // before it can notice again

private:
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Wings;

	FVector Lamp = FVector::ZeroVector;
	float Clock = 0.f;
	float Chirp = 0.f;
	float Quiet = 0.f;
	float Shy = 0.f;
	bool bFollows = false;
};
