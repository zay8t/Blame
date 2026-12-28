#include "Partner.h"
#include "CityGameMode.h"
#include "CityGenerator.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Wanderer.h"

namespace
{
	constexpr float FollowDistance = 210.f;
	constexpr float TrailSpacing = 60.f;
	constexpr float DoorSeconds = 3.f;
	constexpr float DoorRange = 800.f;   // must exceed FollowDistance plus half a tile, or doors never open
	constexpr float GuardSeconds = 25.f;
	constexpr float LureSeconds = 20.f;
}

APartner::APartner()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void APartner::Setup(EPartner InKind, const FVector& At, bool bInJoined)
{
	Kind = InKind;
	FFigureStyle Style;
	switch (Kind)
	{
	case EPartner::Scientist:
		Style.Body = TEXT("scientist");
		Style.Cloth = FLinearColor(0.3f, 0.31f, 0.32f);
		Style.bHood = false;
		break;
	case EPartner::Guardian:
		Style.Body = TEXT("guardian");
		Style.Cloth = FLinearColor(0.55f, 0.57f, 0.6f);
		Style.Scale = 1.1f;
		Style.bHood = false;
		Style.bArmour = true;
		break;
	case EPartner::Keeper:
		Style.Body = TEXT("keeper");
		Style.Cloth = FLinearColor(0.12f, 0.122f, 0.125f);
		// The one lamp that never goes out.
		Lantern = NewObject<UPointLightComponent>(this);
		Lantern->SetMobility(EComponentMobility::Movable);
		Lantern->SetupAttachment(RootComponent);
		Lantern->SetRelativeLocation(FVector(-30.f, 28.f, 165.f));
		Lantern->SetIntensityUnits(ELightUnits::Unitless);
		Lantern->SetIntensity(16000.f);
		Lantern->SetLightColor(FLinearColor(1.f, 0.97f, 0.92f));
		Lantern->SetAttenuationRadius(1500.f);
		Lantern->SetCastShadows(false);
		Lantern->RegisterComponent();
		break;
	default:
		Style.Body = TEXT("child");
		Style.Cloth = FLinearColor(0.2f, 0.21f, 0.22f);
		Style.Scale = 0.66f;
		Style.bCoat = false;
		break;
	}
	Figure.Build(this, RootComponent, Style);
	PlaceAt(At, bInJoined);
}

void APartner::PlaceAt(const FVector& At, bool bInJoined)
{
	bJoined = bInJoined;
	bDead = false;
	Figure.Stop();
	SkillTime = 0.f;
	Trail.Reset();
	SetActorLocation(At);
}

void APartner::Join()
{
	bJoined = true;
}

void APartner::Die()
{
	bDead = true;
	Trail.Reset();
	Figure.Fall();
}

void APartner::FollowTrail(float DeltaSeconds)
{
	const AWanderer* Player = Cast<AWanderer>(UGameplayStatics::GetPlayerPawn(this, 0));
	LastSpeed = 0.f;
	if (!Player)
	{
		return;
	}
	// Walk exactly where the player walked. That is always safe ground.
	const FVector Feet = Player->GetFeet();
	if (Player->IsOnGround() && (Trail.Num() == 0 || FVector::Dist(Trail[Trail.Num() - 1], Feet) > TrailSpacing))
	{
		Trail.Add(Feet);
	}
	const FVector Here = GetActorLocation();
	const float Gap = FVector::Dist2D(Here, Feet);
	if (Gap < FollowDistance || Trail.Num() == 0)
	{
		return;
	}
	const float TopSpeed = Kind == EPartner::Child ? 430.f : 620.f;
	const float Speed = FMath::Clamp(Gap * 1.1f, 150.f, TopSpeed);
	const FVector Next = Trail[0];
	SetActorLocation(FMath::VInterpConstantTo(Here, Next, DeltaSeconds, Speed));
	const FVector Facing = (Next - Here).GetSafeNormal2D();
	if (!Facing.IsNearlyZero())
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Facing.Rotation(), DeltaSeconds, 8.f));
	}
	if (FVector::Dist(GetActorLocation(), Next) < 10.f)
	{
		Trail.RemoveAt(0);
	}
	LastSpeed = Speed;
}

void APartner::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ACityGameMode* Mode = GetWorld()->GetAuthGameMode<ACityGameMode>();
	if (!Mode || !Figure.IsBuilt())
	{
		return;
	}
	if (bDead)
	{
		Figure.Lie(DeltaSeconds);
		return;
	}
	if (!bJoined)
	{
		Figure.Sit(DeltaSeconds);
		return;
	}
	// Never stands in front of the camera.
	const AWanderer* Seen = Cast<AWanderer>(UGameplayStatics::GetPlayerPawn(this, 0));
	bool bInView = false;
	if (Seen && Mode->IsPlaying())
	{
		const auto Flat = [](const FVector& At) { return FVector(At.X, At.Y, 0.0); };
		const FVector Here = Flat(GetActorLocation());
		const FVector Camera = Flat(Seen->GetCameraSpot());
		const double Away = FVector::Dist(Here, Camera);
		bInView = Away < 130.0 || (Away < 290.0 && FMath::PointDistToSegment(Here, Camera, Flat(Seen->GetActorLocation())) < 65.f);
	}
	SetActorHiddenInGame(bInView);
	if (!Mode->IsPlaying())
	{
		LastSpeed = 0.f;
	}
	else
	{
		FollowTrail(DeltaSeconds);
		SkillTime += DeltaSeconds;
		if (Kind == EPartner::Scientist)
		{
			// Stands near a locked door for a few seconds and it opens.
			if (!Mode->GetCity()->IsNearLockedDoor(GetActorLocation(), DoorRange))
			{
				SkillTime = 0.f;
			}
			else if (SkillTime > DoorSeconds)
			{
				SkillTime = 0.f;
				Mode->GetCity()->OpenDoors(GetActorLocation(), DoorRange);
				Mode->Say(TEXT("Open. Quickly."), 3.f);
			}
		}
		else if (Kind == EPartner::Guardian && SkillTime > GuardSeconds && Mode->GuardianStrike(GetActorLocation()))
		{
			SkillTime = 0.f;
		}
		else if (Kind == EPartner::Keeper && SkillTime > LureSeconds && Mode->KeeperLure(GetActorLocation()))
		{
			SkillTime = 0.f;
			Mode->Say(TEXT("Over there. Go."), 2.5f);
		}
	}
	const AWanderer* Player = Cast<AWanderer>(UGameplayStatics::GetPlayerPawn(this, 0));
	Figure.Scared = Player && Player->IsHunted() ? 1.f : 0.f;
	Figure.Animate(LastSpeed, Player && Player->IsSneaking() ? 1.f : 0.f, 0.f, 0.f, false, DeltaSeconds);
}
