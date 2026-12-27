#include "CityAudio.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundWaveProcedural.h"
#include "UObject/UObjectGlobals.h"

namespace CityAudio
{
	static constexpr int32 SampleRate = 22050;
	static constexpr float Tau = 6.2831853f;
	static constexpr float DroneVolume = 0.35f;
	static float Master = 0.8f;
	static TWeakObjectPtr<UAudioComponent> DroneAudio;
	static TWeakObjectPtr<UAudioComponent> Talking;
	static bool bVoices = true;

	void SetVolume(float NewVolume)
	{
		Master = FMath::Clamp(NewVolume, 0.f, 1.f);
		if (DroneAudio.IsValid())
		{
			// Never fully zero: a silent sound may be stopped by the engine.
			DroneAudio->SetVolumeMultiplier(FMath::Max(0.001f, DroneVolume * Master));
		}
	}

	static void AddEchoes(TArray<float>& S, float DelaySeconds, float Feedback)
	{
		const int32 D = FMath::Max(1, FMath::RoundToInt(DelaySeconds * SampleRate));
		for (int32 i = D; i < S.Num(); ++i)
		{
			S[i] += S[i - D] * Feedback;
		}
	}

	static void LowPass(TArray<float>& S, float Amount)
	{
		float Y = 0.f;
		for (float& X : S)
		{
			Y += (X - Y) * Amount;
			X = Y;
		}
	}

	/** Scales to a peak level and fades the ends, so nothing clips or pops. */
	static TArray<int16> Finish(TArray<float>& S, float Peak, bool bFade)
	{
		float Loudest = 0.0001f;
		for (float X : S)
		{
			Loudest = FMath::Max(Loudest, FMath::Abs(X));
		}
		TArray<int16> Out;
		Out.SetNumUninitialized(S.Num());
		const int32 FadeLength = FMath::Max(1, S.Num() / 10);
		for (int32 i = 0; i < S.Num(); ++i)
		{
			float Gain = Peak / Loudest;
			if (bFade)
			{
				Gain *= FMath::Min(1.f, static_cast<float>(S.Num() - 1 - i) / FadeLength) * FMath::Min(1.f, i / 60.f);
			}
			Out[i] = static_cast<int16>(FMath::Clamp(S[i] * Gain, -1.f, 1.f) * 32000.f);
		}
		return Out;
	}

	static TArray<int16> Synthesise(ECitySound Sound)
	{
		static const float Lengths[] = { 0.5f, 0.7f, 1.8f, 1.6f, 1.5f, 1.4f, 8.f, 8.f, 5.f, 1.6f, 14.f, 8.f, 2.2f, 7.f, 2.4f, 1.6f, 6.f };
		FRandomStream Rng(17 + static_cast<int32>(Sound));
		const int32 Num = FMath::RoundToInt(Lengths[static_cast<int32>(Sound)] * SampleRate);
		TArray<float> S;
		S.SetNumZeroed(Num);
		float Phase = 0.f;

		for (int32 i = 0; i < Num; ++i)
		{
			const float T = static_cast<float>(i) / SampleRate;
			const float Noise = Rng.FRandRange(-1.f, 1.f);
			switch (Sound)
			{
			case ECitySound::Step:
				S[i] = Noise * FMath::Exp(-T * 45.f) + FMath::Sin(Tau * 70.f * T) * FMath::Exp(-T * 30.f);
				break;
			case ECitySound::UnitClick:
			{
				const float T2 = T - 0.11f;
				S[i] = FMath::Sin(Tau * 1870.f * T) * FMath::Exp(-T * 60.f);
				if (T2 > 0.f)
				{
					S[i] += FMath::Sin(Tau * 2630.f * T2) * FMath::Exp(-T2 * 45.f);
				}
				break;
			}
			case ECitySound::UnitShriek:
				Phase += Tau * (1250.f - 480.f * T + 160.f * FMath::Sin(Tau * 31.f * T)) / SampleRate;
				S[i] = (FMath::Sin(Phase) + 0.35f * Noise) * FMath::Exp(-T * 2.2f);
				break;
			case ECitySound::UnitDown:
				Phase += Tau * (420.f * FMath::Exp(-T * 3.f) + 30.f) / SampleRate;
				S[i] = (FMath::Sin(Phase) + 0.6f * Noise) * FMath::Exp(-T * 3.f);
				break;
			case ECitySound::Scrape:
				Phase += Tau * (140.f + 90.f * FMath::Sin(Tau * 3.1f * T) + 60.f * Noise) / SampleRate;
				S[i] = (FMath::Sin(Phase) * FMath::Abs(FMath::Sin(Tau * 7.f * T)) + 0.5f * Noise) * FMath::Sin(PI * T / 1.5f);
				break;
			case ECitySound::BeamCharge:
				Phase += Tau * (55.f + 620.f * T * T) / SampleRate;
				S[i] = (FMath::Sin(Phase) + 0.4f * FMath::Sin(Phase * 2.01f)) * (0.15f + T);
				break;
			case ECitySound::BeamBlast:
				S[i] = 2.4f * Noise * FMath::Exp(-T * 2.4f) + 0.9f * FMath::Sin(Tau * 37.f * T) * FMath::Exp(-T * 0.8f);
				break;
			case ECitySound::Rumble:
				S[i] = 5.f * Noise * FMath::Sin(PI * T / 8.f) + 0.2f * FMath::Sin(Tau * 31.f * T) * FMath::Sin(PI * T / 8.f);
				break;
			case ECitySound::Impact:
				S[i] = 1.2f * Noise * FMath::Exp(-T * 9.f) + 0.6f * FMath::Sin(Tau * 46.f * T) * FMath::Exp(-T * 3.f);
				break;
			case ECitySound::Scan:
				S[i] = FMath::Sin(Tau * 940.f * T) * FMath::Exp(-FMath::Fmod(T, 0.4f) * 14.f) * FMath::Exp(-T * 1.2f);
				break;
			case ECitySound::Rest:
				for (const float Hz : { 110.f, 164.8f, 220.f, 261.6f })
				{
					S[i] += FMath::Sin(Tau * Hz * T + 0.4f * FMath::Sin(Tau * 0.21f * T)) * FMath::Sin(PI * T / 14.f) * 0.25f;
				}
				break;
			case ECitySound::Gust:
				// Noise whose edge wanders, so the metal seems to sing.
				Phase += (Noise - Phase) * (0.02f + 0.05f * FMath::Square(FMath::Sin(PI * T / 8.f)));
				S[i] = (6.f * Phase + 0.12f * FMath::Sin(Tau * (310.f + 14.f * FMath::Sin(T * 2.3f)) * T)) * FMath::Sin(PI * T / 8.f);
				break;
			case ECitySound::Steam:
				S[i] = Noise * (T < 0.25f ? T * 4.f : FMath::Exp(-(T - 0.25f) * 1.6f)) + 0.5f * FMath::Sin(Tau * 52.f * T) * FMath::Exp(-T * 2.f);
				break;
			case ECitySound::Tide:
				S[i] = (4.f * Noise + 0.5f * FMath::Sin(Tau * 44.f * T)) * FMath::Sin(PI * T / 7.f) * (0.7f + 0.3f * FMath::Sin(Tau * 0.9f * T));
				break;
			case ECitySound::Switch:
				S[i] = 2.f * Noise * FMath::Exp(-T * 60.f) + FMath::Sin(Tau * 92.f * T) * FMath::Exp(-T * 6.f) + (T > 0.35f ? 1.4f * FMath::Sin(Tau * 47.f * T) * FMath::Exp(-(T - 0.35f) * 3.f) : 0.f);
				break;
			case ECitySound::Bolt:
				// It lands, then bounces twice.
				for (const float At : { 0.f, 0.21f, 0.33f })
				{
					S[i] += T > At ? (FMath::Sin(Tau * (1140.f + 900.f * At) * (T - At)) + 0.6f * FMath::Sin(Tau * 2870.f * (T - At)) + 0.4f * Noise) * FMath::Exp(-(T - At) * 22.f) * (1.f - 2.f * At) : 0.f;
				}
				break;
			case ECitySound::Bell:
				// A cracked bell: tones that do not fit together, and the high ones die first.
				for (int32 Tone = 0; Tone < 5; ++Tone)
				{
					static const float Pitch[] = { 1.f, 2.02f, 2.41f, 3.13f, 5.21f };
					static const float Loud[] = { 1.f, 0.7f, 0.6f, 0.4f, 0.3f };
					S[i] += Loud[Tone] * FMath::Sin(Tau * 196.f * Pitch[Tone] * T) * FMath::Exp(-T * (0.55f + 0.5f * Pitch[Tone]));
				}
				S[i] += 0.5f * Noise * FMath::Exp(-T * 70.f);
				break;
			default:
				break;
			}
		}

		switch (Sound)
		{
		case ECitySound::Step:       LowPass(S, 0.18f); AddEchoes(S, 0.13f, 0.25f); break;
		case ECitySound::UnitClick:  AddEchoes(S, 0.17f, 0.35f); break;
		case ECitySound::UnitShriek: AddEchoes(S, 0.23f, 0.45f); break;
		case ECitySound::UnitDown:   LowPass(S, 0.3f); AddEchoes(S, 0.2f, 0.4f); break;
		case ECitySound::Scrape:     LowPass(S, 0.2f); AddEchoes(S, 0.19f, 0.4f); break;
		case ECitySound::BeamBlast:  LowPass(S, 0.12f); AddEchoes(S, 0.61f, 0.55f); AddEchoes(S, 0.23f, 0.3f); break;
		case ECitySound::Rumble:     LowPass(S, 0.02f); LowPass(S, 0.05f); break;
		case ECitySound::Impact:     LowPass(S, 0.05f); AddEchoes(S, 0.47f, 0.6f); break;
		case ECitySound::Steam:      LowPass(S, 0.45f); AddEchoes(S, 0.31f, 0.3f); break;
		case ECitySound::Tide:       LowPass(S, 0.06f); LowPass(S, 0.12f); break;
		case ECitySound::Switch:     LowPass(S, 0.35f); AddEchoes(S, 0.41f, 0.45f); break;
		case ECitySound::Bolt:       AddEchoes(S, 0.27f, 0.4f); break;
		case ECitySound::Bell:       AddEchoes(S, 0.53f, 0.3f); break;
		default: break;
		}
		return Finish(S, 0.85f, true);
	}

	static const TArray<int16>& Samples(ECitySound Sound)
	{
		static TArray<int16> Cache[static_cast<int32>(ECitySound::Count)];
		TArray<int16>& Entry = Cache[static_cast<int32>(Sound)];
		if (Entry.Num() == 0)
		{
			Entry = Synthesise(Sound);
		}
		return Entry;
	}

	/** A recording from /Game/City that replaces the made-up sound, if one was imported. */
	static USoundBase* Recording(ECitySound Sound)
	{
		static const TCHAR* const Names[] = { TEXT("step"), TEXT("click"), TEXT("shriek"), TEXT("down"), TEXT("scrape"), TEXT("charge"), TEXT("blast"), TEXT("rumble"), TEXT("impact"), TEXT("scan"), TEXT("rest"), TEXT("gust"), TEXT("steam"), TEXT("tide"), TEXT("switch"), TEXT("bolt"), TEXT("bell") };
		static bool bLooked[static_cast<int32>(ECitySound::Count)] = {};
		static TWeakObjectPtr<USoundBase> Found[static_cast<int32>(ECitySound::Count)];
		const int32 Index = static_cast<int32>(Sound);
		if (!bLooked[Index] || (Found[Index].IsStale()))
		{
			bLooked[Index] = true;
			const FString Path = FString::Printf(TEXT("/Game/City/S_%s.S_%s"), Names[Index], Names[Index]);
			Found[Index] = LoadObject<USoundWave>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		return Found[Index].Get();
	}

	static USoundWaveProcedural* MakeWave(const TArray<int16>& Pcm)
	{
		USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>();
		Wave->SetSampleRate(SampleRate);
		Wave->NumChannels = 1;
		Wave->Duration = INDEFINITELY_LOOPING_DURATION;
		Wave->SoundGroup = SOUNDGROUP_Default;
		Wave->bLooping = false;
		Wave->QueueAudio(reinterpret_cast<const uint8*>(Pcm.GetData()), Pcm.Num() * sizeof(int16));
		return Wave;
	}

	void PlayAt(UWorld* InWorld, ECitySound Sound, const FVector& At, float Volume, float Radius)
	{
		if (!InWorld)
		{
			return;
		}
		const TArray<int16>& Pcm = Samples(Sound);
		USoundAttenuation* Falloff = NewObject<USoundAttenuation>();
		Falloff->Attenuation.bAttenuate = true;
		Falloff->Attenuation.bSpatialize = true;
		Falloff->Attenuation.AttenuationShapeExtents = FVector(150.f);
		Falloff->Attenuation.FalloffDistance = Radius;
		if (USoundBase* Recorded = Recording(Sound))
		{
			UGameplayStatics::SpawnSoundAtLocation(InWorld, Recorded, At, FRotator::ZeroRotator, Volume * Master, 1.f, 0.f, Falloff);
			return;
		}
		UAudioComponent* Audio = UGameplayStatics::SpawnSoundAtLocation(InWorld, MakeWave(Pcm), At, FRotator::ZeroRotator, Volume * Master, 1.f, 0.f, Falloff);
		if (Audio)
		{
			// Procedural waves never end on their own.
			Audio->StopDelayed(static_cast<float>(Pcm.Num()) / SampleRate + 0.2f);
		}
	}

	static TWeakObjectPtr<UAudioComponent> Tune;
	static FString TuneName;
	static bool bMusic = true;

	void SetMusic(bool bOn)
	{
		if (bMusic != bOn)
		{
			bMusic = bOn;
			TuneName = TEXT("-");   // makes the next PlayMusic call start or stop it
		}
	}

	void PlayMusic(UWorld* InWorld, const FString& Name)
	{
		// Asking for the same piece again changes nothing, so the ending plays only once.
		if (Name == TuneName)
		{
			return;
		}
		TuneName = Name;
		if (Tune.IsValid())
		{
			Tune->FadeOut(3.f, 0.f);
		}
		Tune = nullptr;
		if (!InWorld || !bMusic || Name.IsEmpty())
		{
			return;
		}
		const FString Path = FString::Printf(TEXT("/Game/City/T_%s.T_%s"), *Name, *Name);
		if (USoundWave* Piece = LoadObject<USoundWave>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			const bool bChase = Name == TEXT("chase");
			Piece->bLooping = Name != TEXT("ending");
			UAudioComponent* Player = UGameplayStatics::CreateSound2D(InWorld, Piece);
			if (Player)
			{
				Player->FadeIn(bChase ? 0.8f : 3.f, (bChase ? 0.42f : 0.55f) * Master);
			}
			Tune = Player;
		}
	}

	void SetVoices(bool bOn)
	{
		bVoices = bOn;
	}

	void Speak(UWorld* InWorld, const FString& Text)
	{
		if (Talking.IsValid())
		{
			Talking->Stop();
		}
		Talking = nullptr;
		if (!InWorld || !bVoices || Text.IsEmpty())
		{
			return;
		}
		// Same naming rule as Tools/make_voices.mjs: small letters and digits, joined by single underscores, 40 at most.
		FString Name;
		bool bGap = false;
		for (int32 i = 0; i < Text.Len(); ++i)
		{
			const TCHAR Letter = FChar::ToLower(Text[i]);
			if ((Letter >= TEXT('a') && Letter <= TEXT('z')) || (Letter >= TEXT('0') && Letter <= TEXT('9')))
			{
				if (bGap && !Name.IsEmpty())
				{
					Name.AppendChar(TEXT('_'));
				}
				Name.AppendChar(Letter);
				bGap = false;
			}
			else
			{
				bGap = true;
			}
		}
		Name = Name.Left(40);
		const FString Path = FString::Printf(TEXT("/Game/City/V_%s.V_%s"), *Name, *Name);
		if (USoundWave* Voice = LoadObject<USoundWave>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Talking = UGameplayStatics::SpawnSound2D(InWorld, Voice, Master);
		}
	}

	void Play2D(UWorld* InWorld, ECitySound Sound, float Volume)
	{
		if (!InWorld)
		{
			return;
		}
		if (USoundBase* Recorded = Recording(Sound))
		{
			UGameplayStatics::SpawnSound2D(InWorld, Recorded, Volume * Master);
			return;
		}
		const TArray<int16>& Pcm = Samples(Sound);
		UAudioComponent* Audio = UGameplayStatics::SpawnSound2D(InWorld, MakeWave(Pcm), Volume * Master);
		if (Audio)
		{
			Audio->StopDelayed(static_cast<float>(Pcm.Num()) / SampleRate + 0.2f);
		}
	}

	/** Eight seconds of low tones. Each tone fits a whole number of cycles, so the loop has no seam. */
	static const TArray<int16>& DroneSamples()
	{
		static TArray<int16> Pcm;
		if (Pcm.Num() == 0)
		{
			TArray<float> S;
			S.SetNumZeroed(8 * SampleRate);
			for (int32 i = 0; i < S.Num(); ++i)
			{
				const float T = static_cast<float>(i) / SampleRate;
				const float Swell = 0.75f + 0.25f * FMath::Sin(Tau * T / 8.f);
				S[i] = FMath::Sin(Tau * 41.f * T) * Swell
					+ 0.6f * FMath::Sin(Tau * 41.5f * T)
					+ 0.35f * FMath::Sin(Tau * 61.625f * T)
					+ 0.12f * FMath::Sin(Tau * 123.25f * T) * (1.f - Swell);
			}
			Pcm = Finish(S, 0.6f, false);
		}
		return Pcm;
	}

	USoundWaveProcedural* StartDrone(UWorld* InWorld)
	{
		USoundWaveProcedural* Wave = MakeWave(DroneSamples());
		DroneAudio = UGameplayStatics::SpawnSound2D(InWorld, Wave, FMath::Max(0.001f, DroneVolume * Master));
		return DroneAudio.IsValid() ? Wave : nullptr;
	}

	void FeedDrone(USoundWaveProcedural* Wave)
	{
		const TArray<int16>& Pcm = DroneSamples();
		const int32 Bytes = Pcm.Num() * sizeof(int16);
		if (Wave && Wave->GetAvailableAudioByteCount() < Bytes / 2)
		{
			Wave->QueueAudio(reinterpret_cast<const uint8*>(Pcm.GetData()), Bytes);
		}
	}
}
