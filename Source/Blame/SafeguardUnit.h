// Everything that hunts the player.
//   Safeguard  patrols, hears, sees, chases, searches, then gives up.
//   Silicon    sleeps until it hears or feels someone, rushes, tires, then crawls back to sleep.
//   Sentry     stands still and sweeps its gaze. If it sees the player it calls everything nearby.
//   Listener   has no eyes. It walks slowly until it hears something, then runs at the sound.
//   Hunter     always knows roughly where the player is. The GBE only stuns it.
#pragma once
#include "CoreMinimal.h"
#include "CityLook.h"
#include "GameFramework/Actor.h"
#include "SafeguardUnit.generated.h"

class ACityGenerator;
class APartner;
class AWanderer;
class ULineBatchComponent;
class USpotLightComponent;

enum class EUnitKind : uint8 { Safeguard, Silicon, Hunter, Sentry, Listener };
enum class EUnitState : uint8 { Patrol, Suspicious, Chase, Search };

UCLASS()
class BLAME_API ASafeguardUnit : public AActor
{
	GENERATED_BODY()

public:
	ASafeguardUnit();
	virtual void Tick(float DeltaSeconds) override;

	void Setup(EUnitKind InKind, ACityGenerator* InCity, const FVector& InPatrolA, const FVector& InPatrolB);
	void HearNoise(const FVector& At, float Radius);
	void Investigate(const FVector& At);
	/** Something clattered over there. It forgets the player and goes to look. */
	void Distract(const FVector& At);
	void Destruct();
	/** The GBE hit it. Returns true if that destroyed it. */
	bool TakeBeam();
	EUnitKind GetKind() const { return Kind; }
	EUnitState GetState() const { return State; }
	bool IsAsleep() const { return Kind == EUnitKind::Silicon && State == EUnitState::Patrol; }

	// Tuning. Speeds are cm/s and distances are cm. The player sprints at 600.
	UPROPERTY(EditAnywhere, Category = "Safeguard") float PatrolSpeed = 170.f;
	UPROPERTY(EditAnywhere, Category = "Safeguard") float SuspiciousSpeed = 300.f;
	UPROPERTY(EditAnywhere, Category = "Safeguard") float ChaseSpeed = 640.f;
	UPROPERTY(EditAnywhere, Category = "Safeguard") float SightRange = 2600.f;
	UPROPERTY(EditAnywhere, Category = "Safeguard") float SightRangeCrouched = 1500.f;
	UPROPERTY(EditAnywhere, Category = "Safeguard") float SightConeCosine = 0.35f;
	UPROPERTY(EditAnywhere, Category = "Safeguard") float CatchDistance = 130.f;
	UPROPERTY(EditAnywhere, Category = "Silicon") float RushSpeed = 720.f;
	UPROPERTY(EditAnywhere, Category = "Silicon") float RushSeconds = 4.5f;
	UPROPERTY(EditAnywhere, Category = "Silicon") float FeelDistance = 330.f;
	UPROPERTY(EditAnywhere, Category = "Silicon") float FeelDistanceCrouched = 170.f;
	UPROPERTY(EditAnywhere, Category = "Listener") float ListenerSpeed = 680.f;
	UPROPERTY(EditAnywhere, Category = "Listener") float ListenerHearing = 1.7f;   // how much further than a Safeguard
	UPROPERTY(EditAnywhere, Category = "Hunter") float HunterSpeed = 520.f;
	UPROPERTY(EditAnywhere, Category = "Hunter") float StunSeconds = 8.f;
	UPROPERTY(EditAnywhere, Category = "Safeguard") float SearchSeconds = 10.f;

private:
	void SetState(EUnitState NewState);
	bool CanSee(const AWanderer* Target) const;
	bool SeesPoint(const FVector& Body, bool bLow, float TopHeight, const AActor* Target) const;
	void TickSafeguard(const AWanderer* Target, const APartner* Child, float DeltaSeconds);
	void TickSilicon(const AWanderer* Target, float DeltaSeconds);
	void TickListener(float DeltaSeconds);
	void TickSentry(const AWanderer* Target, float DeltaSeconds);
	/** Far units stop and are not drawn. They carry on when the player comes near. */
	bool IsFar(const AWanderer* Target);
	void TickHunter(const AWanderer* Target, float DeltaSeconds);
	void TryCatch(const AWanderer* Target, const APartner* Child);
	void RushAt(const FVector& Prey, float Speed, float DeltaSeconds);
	void BuildBody();
	void GoTo(const FVector& Goal);
	/** Walks along the path. Returns true on arrival. */
	bool Walk(float Speed, float DeltaSeconds);
	void Animate(float Speed, float DeltaSeconds);

	UPROPERTY() TObjectPtr<ACityGenerator> City;
	UPROPERTY() TObjectPtr<ULineBatchComponent> Glow;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Limbs;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Knees;
	UPROPERTY() TObjectPtr<USceneComponent> Trunk;
	UPROPERTY() TObjectPtr<USpotLightComponent> Gaze;
	FCityFigure Figure;

	EUnitKind Kind = EUnitKind::Safeguard;
	EUnitState State = EUnitState::Patrol;
	FVector PatrolA = FVector::ZeroVector;
	FVector PatrolB = FVector::ZeroVector;
	FVector LastKnown = FVector::ZeroVector;
	FVector PathGoal = FVector::ZeroVector;
	TArray<FVector> Path;
	float Alert = 0.f;
	float StateTime = 0.f;
	float UnseenTime = 0.f;
	float RepathTime = 0.f;
	float PauseTime = 0.f;
	float ClickTime = 0.f;
	float Stride = 0.f;
	float StunTime = 0.f;
	float Rise = 0.f;
	float Facing0 = 0.f;  // the middle of a sentry's sweep
	float Notice = 1.f;   // from the difficulty level
	float Pace = 1.f;
	bool bTowardB = true;
};
