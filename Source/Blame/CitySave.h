// What is kept on disk: progress and settings.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "CitySave.generated.h"

UCLASS()
class BLAME_API UCitySave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() bool bHasProgress = false;
	UPROPERTY() int32 Act = 0;
	UPROPERTY() bool bAtRest = false;
	UPROPERTY() int32 HighestAct = 0;

	// Settings run from 0 to 10, except Quality (0 low to 3 epic).
	UPROPERTY() int32 Volume = 8;
	UPROPERTY() int32 Sensitivity = 5;
	UPROPERTY() int32 Brightness = 5;
	UPROPERTY() int32 Quality = 1;
	UPROPERTY() bool bInvertY = false;
	UPROPERTY() bool bFullscreen = false;
};
