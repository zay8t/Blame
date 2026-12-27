// A lit tram that crosses the sky on a rail above the streets. Nobody rides it and it changes nothing. It is there to show how large the City is.
// The numbers match class Tram in Web/game.js.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Tram.generated.h"

UCLASS()
class BLAME_API ATram : public AActor
{
	GENERATED_BODY()

public:
	ATram();
	virtual void Tick(float DeltaSeconds) override;

	/** FirstWait keeps two trams apart. */
	void Setup(float FirstWait);
	bool IsRunning() const { return bRunning; }

	UPROPERTY(EditAnywhere, Category = "Tram") float Speed = 2800.f;
	UPROPERTY(EditAnywhere, Category = "Tram") float Reach = 26000.f;        // how far to each side of the City it is drawn
	UPROPERTY(EditAnywhere, Category = "Tram") float LineDistance = 20000.f; // the farthest rail it uses, along the City

private:
	bool bRunning = false;
	float Heading = 1.f;
	float Wait = 8.f;
};
