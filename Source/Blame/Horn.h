// A listening horn on a lamp post. Put an ear to it, and for a while everything near that moves is marked, even behind walls.
// The numbers match class Horn in Web/game.js.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Horn.generated.h"

UCLASS()
class BLAME_API ACityHorn : public AActor
{
	GENERATED_BODY()

public:
	ACityHorn();
	virtual void Tick(float DeltaSeconds) override;

	/** Fixes it to the lamp post at Post, facing Street. */
	void Setup(const FVector& Post, const FVector& Street);
	bool CanListen(const FVector& From) const;
	void Listen() { Timer = ReadySeconds; }
	void MakeReady() { Timer = 0.f; }

	UPROPERTY(EditAnywhere, Category = "Horn") float ReachDistance = 280.f;
	UPROPERTY(EditAnywhere, Category = "Horn") float ReadySeconds = 40.f;     // before it can be used again
	UPROPERTY(EditAnywhere, Category = "Horn") float ListenSeconds = 9.f;     // how long the marks stay
	UPROPERTY(EditAnywhere, Category = "Horn") float ListenDistance = 5000.f; // from the horn

private:
	float Timer = 0.f;
};
