#include "Moth.h"
#include "CityAudio.h"
#include "CityGameMode.h"
#include "CityGenerator.h"
#include "CityLook.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Wanderer.h"

AMoth::AMoth()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AMoth::Setup(const FVector& InLamp)
{
	Lamp = InLamp;
	Clock = static_cast<float>(FMath::Fmod(FMath::Abs(InLamp.X + InLamp.Y * 3.0), 100.0));
	SetActorLocation(Lamp);

	UMaterialInstanceDynamic* Shell = CityLook::Paint(this, CityLook::ESurface::Flake, FLinearColor(0.16f, 0.165f, 0.17f));
	const bool bModel = CityLook::AddModel(this, RootComponent, TEXT("moth_core"), Shell) != nullptr;
	if (!bModel)
	{
		CityLook::AddShape(this, RootComponent, CityLook::EShape::Sphere, FVector::ZeroVector, FVector(24.f, 10.f, 10.f), Shell);
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		USceneComponent* Wing = NewObject<USceneComponent>(this);
		Wing->SetupAttachment(RootComponent);
		Wing->RegisterComponent();
		Wings.Add(Wing);
		if (bModel)
		{
			CityLook::AddModel(this, Wing, Side == 0 ? TEXT("moth_wing_l") : TEXT("moth_wing_r"), Shell);
		}
		else
		{
			CityLook::AddShape(this, Wing, CityLook::EShape::Cube, FVector(0.f, Side == 0 ? -17.f : 17.f, 0.f), FVector(18.f, 30.f, 0.8f), Shell);
		}
	}
}

void AMoth::Scatter()
{
	bFollows = false;
	Shy = ShySeconds;
	Quiet = 0.f;
}

void AMoth::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ACityGameMode* Mode = GetWorld()->GetAuthGameMode<ACityGameMode>();
	const AWanderer* Player = Cast<AWanderer>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Mode || !Mode->GetCity() || !Player)
	{
		return;
	}
	const FVector Here = GetActorLocation();
	const FVector Them = Player->GetActorLocation();
	const bool bFar = FVector::Dist2D(Here, Them) > 7000.f;
	SetActorHiddenInGame(bFar);
	if (bFar && !bFollows)
	{
		return;
	}

	Clock += DeltaSeconds;
	Shy -= DeltaSeconds;
	const float Away = static_cast<float>(FVector::Dist2D(Lamp, Them));
	if (Mode->IsPlaying())
	{
		if (!bFollows)
		{
			if (Shy <= 0.f && Away < NoticeDistance && !Player->IsSneaking() && !Mode->GetCity()->IsPocket(Them))
			{
				bFollows = true;
				Quiet = 0.f;
				Chirp = 1.2f;      // time to see it coming
				Mode->MeetMoth();
			}
		}
		else
		{
			Quiet = Player->IsSneaking() ? Quiet + DeltaSeconds : 0.f;
			if (Quiet > BoredSeconds || FVector::Dist2D(Here, Them) > LoseDistance || Mode->GetCity()->IsPocket(Them) || Mode->GetCity()->IsInAsh(Here))
			{
				Scatter();
			}
			else if ((Chirp -= DeltaSeconds) <= 0.f)
			{
				Chirp = ChirpSeconds;
				CityAudio::PlayAt(GetWorld(), ECitySound::Scan, Here, 0.55f, 2600.f);
				Mode->ReportNoise(Here, ChirpNoise);
			}
		}
	}

	// It circles its lamp, or the player's head.
	const float Ring = bFollows ? 90.f : 70.f;
	const float Turn = Clock * (bFollows ? 2.6f : 1.5f);
	const FVector Middle = bFollows ? Player->GetFeet() + FVector(0.f, 0.f, Player->IsSneaking() ? 160.f : 215.f) : Lamp;
	const FVector Goal = Middle + FVector(Ring * FMath::Cos(Turn), Ring * FMath::Sin(Turn), 14.f * FMath::Sin(Clock * 3.7f));
	const FVector Next = FMath::VInterpConstantTo(Here, Goal, DeltaSeconds, Speed);
	SetActorLocation(Next);
	const FVector Way = (Next - Here).GetSafeNormal2D();
	if (!Way.IsNearlyZero())
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Way.Rotation(), DeltaSeconds, 8.f));
	}
	for (int32 Side = 0; Side < Wings.Num(); ++Side)
	{
		const float Flap = 12.f + 38.f * FMath::Sin(Clock * 34.f);
		Wings[Side]->SetRelativeRotation(FRotator(0.f, 0.f, Side == 0 ? Flap : -Flap));
	}
}
