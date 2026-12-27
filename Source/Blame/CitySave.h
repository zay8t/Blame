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
	/** Which rest point in the act, or -1 for its start. */
	UPROPERTY() int32 RestIndex = -1;
	UPROPERTY() int32 HighestAct = 0;
	/** Records read in each act, one bit each. */
	UPROPERTY() TArray<int32> Records;
	/** Fastest whole run of each act in seconds. 0 means none yet. */
	UPROPERTY() TArray<float> BestSeconds;
	/** What was managed in a whole run of each act, one bit per EMark. */
	UPROPERTY() TArray<int32> Marks;
	/** The furthest floor finished in the endless descent. */
	UPROPERTY() int32 DeepestFloor = 0;
	/** The descent of the day: the last day played, in days since 1970, and the furthest floor finished on it. */
	UPROPERTY() int32 Day = 0;
	UPROPERTY() int32 DayFloor = 0;

	// Settings run from 0 to 10, except Quality (0 low to 3 epic).
	UPROPERTY() int32 Volume = 8;
	UPROPERTY() int32 Sensitivity = 5;
	UPROPERTY() int32 Brightness = 5;
	UPROPERTY() int32 Quality = 1;
	UPROPERTY() bool bInvertY = false;
	UPROPERTY() bool bFullscreen = false;
	UPROPERTY() bool bVoices = true;
	UPROPERTY() bool bMusic = true;
	/** 0 easy, 1 normal, 2 hard. */
	UPROPERTY() int32 Difficulty = 1;
	/** Changed keys, in the order of CityKeys::All. Empty means the default. */
	UPROPERTY() TArray<FString> Keys;
};
