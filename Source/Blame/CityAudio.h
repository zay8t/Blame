// Every sound is synthesised in code, so the project needs no audio files.
// Replace any of these with real recordings by editing CityAudio.cpp.
#pragma once
#include "CoreMinimal.h"

class USoundWaveProcedural;

enum class ECitySound : uint8 { Step, UnitClick, UnitShriek, UnitDown, Scrape, BeamCharge, BeamBlast, Rumble, Impact, Scan, Rest, Count };

namespace CityAudio
{
	/** Master volume, 0 to 1. Applies to sounds started afterwards, and to the drone at once. */
	void SetVolume(float NewVolume);
	void PlayAt(UWorld* InWorld, ECitySound Sound, const FVector& At, float Volume, float Radius);
	void Play2D(UWorld* InWorld, ECitySound Sound, float Volume);
	/** Endless ambient drone. Call FeedDrone every frame to keep it going. */
	USoundWaveProcedural* StartDrone(UWorld* InWorld);
	void FeedDrone(USoundWaveProcedural* Wave);
}
