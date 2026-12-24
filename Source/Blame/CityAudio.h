// Every sound is synthesised in code, so the project needs no audio files.
// Replace any of these with real recordings by editing CityAudio.cpp.
#pragma once
#include "CoreMinimal.h"

class USoundWaveProcedural;

enum class ECitySound : uint8 { Step, UnitClick, UnitShriek, UnitDown, BeamCharge, BeamBlast, Rumble, Impact, Scan, Rest, Count };

namespace CityAudio
{
	void PlayAt(UWorld* InWorld, ECitySound Sound, const FVector& At, float Volume, float Radius);
	void Play2D(UWorld* InWorld, ECitySound Sound, float Volume);
	/** Endless ambient drone. Call FeedDrone every frame to keep it going. */
	USoundWaveProcedural* StartDrone(UWorld* InWorld, float Volume);
	void FeedDrone(USoundWaveProcedural* Wave);
}
