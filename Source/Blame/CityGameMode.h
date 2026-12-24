// Runs the slice: spawns everything, tracks checkpoints, noise, humans and the ending.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CityGameMode.generated.h"

class ACityGenerator;
class ASafeguardUnit;
class ASurvivor;
class AWanderer;
class USoundWaveProcedural;

enum class ECityPhase : uint8 { Title, Playing, Lost, Ended };

UCLASS()
class BLAME_API ACityGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACityGameMode();
	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

	bool IsPlaying() const { return Phase == ECityPhase::Playing; }
	ECityPhase GetPhase() const { return Phase; }
	ACityGenerator* GetCity() const { return City; }
	float GetTremor() const;
	float GetFade() const { return Fade; }
	const FString& GetLine() const { return Line; }
	const FString& GetPrompt() const { return Prompt; }

	void DismissTitle();
	void RestartSlice();
	void Say(const FString& Text, float Seconds);
	void ReportNoise(const FVector& At, float Radius);
	FVector FireBeam(const FVector& Start, const FVector& Direction, float Length);
	void PlayerCaught(bool bFell);
	void ScanFrom(const FVector& At);
	void TryRest();

private:
	void EnsureCity();
	void SpawnUnits();
	void SendReinforcement();
	void ReturnToCheckpoint();
	void TickPlaying(float DeltaSeconds);
	AWanderer* GetWanderer() const;

	UPROPERTY() TObjectPtr<ACityGenerator> City;
	UPROPERTY() TObjectPtr<AActor> StartPoint;
	UPROPERTY() TArray<TObjectPtr<ASafeguardUnit>> Units;
	UPROPERTY() TArray<TObjectPtr<ASurvivor>> Survivors;
	UPROPERTY() TObjectPtr<USoundWaveProcedural> Drone;

	ECityPhase Phase = ECityPhase::Title;
	FVector Checkpoint = FVector::ZeroVector;
	FVector RestPoint = FVector::ZeroVector;
	FVector EdgePoint = FVector::ZeroVector;
	FVector LastBlast = FVector::ZeroVector;
	FString Line;
	FString Prompt;
	float LineTime = 0.f;
	float PhaseTime = 0.f;
	float Fade = 1.f;
	float RestBlink = 0.f;
	float ImpactTime = 12.f;
	float ReinforceTime = 0.f;
};
