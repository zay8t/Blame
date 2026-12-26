// Someone who walks with the player: the scientist, the guardian, the child or the keeper of the lamps.
#pragma once
#include "CoreMinimal.h"
#include "CityActs.h"
#include "CityLook.h"
#include "GameFramework/Actor.h"
#include "Partner.generated.h"

class UPointLightComponent;

UCLASS()
class BLAME_API APartner : public AActor
{
	GENERATED_BODY()

public:
	APartner();
	virtual void Tick(float DeltaSeconds) override;

	void Setup(EPartner InKind, const FVector& At, bool bInJoined);
	void PlaceAt(const FVector& At, bool bInJoined);
	void Join();
	void Die();
	EPartner GetKind() const { return Kind; }
	bool HasJoined() const { return bJoined && !bDead; }
	bool IsDead() const { return bDead; }
	/** Only the child can be caught. The others can look after themselves. */
	bool IsVulnerable() const { return HasJoined() && Kind == EPartner::Child; }

private:
	void FollowTrail(float DeltaSeconds);

	UPROPERTY() TObjectPtr<UPointLightComponent> Lantern;
	FCityFigure Figure;
	TArray<FVector> Trail;
	EPartner Kind = EPartner::None;
	float SkillTime = 0.f;
	float LastSpeed = 0.f;
	bool bJoined = false;
	bool bDead = false;
};
