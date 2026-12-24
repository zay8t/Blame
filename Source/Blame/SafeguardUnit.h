// A Safeguard unit: patrols, hears, sees, chases, searches, then gives up.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SafeguardUnit.generated.h"

class ACityGenerator;
class AWanderer;
class ULineBatchComponent;
class UStaticMesh;
class UStaticMeshComponent;

enum class EUnitState : uint8 { Patrol, Suspicious, Chase, Search };

UCLASS()
class BLAME_API ASafeguardUnit : public AActor
{
	GENERATED_BODY()

public:
	ASafeguardUnit();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void Setup(ACityGenerator* InCity, const FVector& InPatrolA, const FVector& InPatrolB);
	void HearNoise(const FVector& At, float Radius);
	void Investigate(const FVector& At);
	void Destruct();
	EUnitState GetState() const { return State; }

	// Tuning. Speeds are cm/s and distances are cm. The player sprints at 600.
	UPROPERTY(EditAnywhere, Category = "Safeguard") float PatrolSpeed = 170.f;
	UPROPERTY(EditAnywhere, Category = "Safeguard") float SuspiciousSpeed = 300.f;
	UPROPERTY(EditAnywhere, Category = "Safeguard") float ChaseSpeed = 640.f;
	UPROPERTY(EditAnywhere, Category = "Safeguard") float SightRange = 2600.f;
	UPROPERTY(EditAnywhere, Category = "Safeguard") float SightRangeCrouched = 1500.f;
	UPROPERTY(EditAnywhere, Category = "Safeguard") float SightConeCosine = 0.35f;
	UPROPERTY(EditAnywhere, Category = "Safeguard") float CatchDistance = 130.f;
	UPROPERTY(EditAnywhere, Category = "Safeguard") float SearchSeconds = 10.f;

private:
	void SetState(EUnitState NewState);
	bool CanSee(const AWanderer* Target) const;
	void GoTo(const FVector& Goal);
	/** Walks along the path. Returns true on arrival. */
	bool Walk(float Speed, float DeltaSeconds);
	void Animate(float Speed, float DeltaSeconds);
	UStaticMeshComponent* AddPart(const TCHAR* PartName, UStaticMesh* Shape, USceneComponent* Parent, const FVector& At, const FVector& Size);

	UPROPERTY() TObjectPtr<ACityGenerator> City;
	UPROPERTY() TObjectPtr<ULineBatchComponent> Glow;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Limbs;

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
	bool bTowardB = true;
};
