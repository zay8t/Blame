// Sounds are made in code unless a recording was imported. See SourceArt/Sounds/README.md.
// Spoken lines come from SourceArt/Voices.
#pragma once
#include "CoreMinimal.h"

class USoundWaveProcedural;

enum class ECitySound : uint8 { Step, UnitClick, UnitShriek, UnitDown, Scrape, BeamCharge, BeamBlast, Rumble, Impact, Scan, Rest, Gust, Steam, Tide, Switch, Bolt, Bell, Count };

namespace CityAudio
{
	/** Master volume, 0 to 1. Applies to sounds started afterwards, and to the drone at once. */
	void SetVolume(float NewVolume);
	void PlayAt(UWorld* InWorld, ECitySound Sound, const FVector& At, float Volume, float Radius);
	/** Speaks a line if it has a recording. A new line cuts off the last one. Empty text just stops. */
	void Speak(UWorld* InWorld, const FString& Text);
	void SetVoices(bool bOn);
	/** Fades to title, chase or ending music, or to silence with empty text. */
	void PlayMusic(UWorld* InWorld, const FString& Name);
	void SetMusic(bool bOn);
	void Play2D(UWorld* InWorld, ECitySound Sound, float Volume);
	/** Endless ambient drone. Call FeedDrone every frame to keep it going. */
	USoundWaveProcedural* StartDrone(UWorld* InWorld);
	void FeedDrone(USoundWaveProcedural* Wave);
}
