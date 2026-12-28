#include "Porter.h"
#include "CityActs.h"
#include "CityAudio.h"
#include "CityGameMode.h"
#include "CityGenerator.h"
#include "CityLook.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Wanderer.h"

namespace
{
	constexpr float HipHeight = 13500.f;       // above the arches
	constexpr float FootHeight = -2500.f;      // it stands far below the streets
	constexpr float HipAlong = 3400.f;         // from the middle of the body to the front and back legs
	constexpr float HipOut = CityActs::Width * 200.f + 600.f;      // just outside the map
	constexpr float Bone = 9000.f;             // the length of a thigh, and of a shin
	constexpr float LiftHeight = 1500.f;
}

APorter::APorter()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Sweep = CreateDefaultSubobject<UPointLightComponent>(TEXT("Sweep"));
	Sweep->SetupAttachment(RootComponent);
	Sweep->SetIntensityUnits(ELightUnits::Unitless);
	Sweep->SetAttenuationRadius(3200.f);
	Sweep->SetIntensity(0.f);
	Sweep->SetCastShadows(false);
}

void APorter::Setup()
{
	UMaterialInstanceDynamic* Shell = CityLook::Paint(this, CityLook::ESurface::Metal, FLinearColor(0.08f, 0.082f, 0.086f));
	const auto Quiet = [](UStaticMeshComponent* Piece)
	{
		if (Piece)
		{
			Piece->SetCastShadow(false);       // its shadow would cover the whole map
			Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		return Piece != nullptr;
	};
	const bool bModel = Quiet(CityLook::AddModel(this, RootComponent, TEXT("porter_body"), Shell));
	if (!bModel)
	{
		Quiet(CityLook::AddShape(this, RootComponent, CityLook::EShape::Cube, FVector(0.f, 0.f, 400.f), FVector(7600.f, HipOut * 2.f, 1400.f), Shell));
	}
	if (CityLook::Has(CityLook::ESurface::Light))
	{
		Quiet(CityLook::AddModel(this, RootComponent, TEXT("porter_glow"), CityLook::Paint(this, CityLook::ESurface::Light, FLinearColor(9.f, 9.6f, 10.4f))));
	}
	for (int32 i = 0; i < 4; ++i)
	{
		USceneComponent* Hip = CityLook::AddJoint(this, RootComponent, FVector(i < 2 ? HipAlong : -HipAlong, i % 2 ? HipOut : -HipOut, 0.f));
		USceneComponent* Knee = CityLook::AddJoint(this, Hip, FVector(0.f, 0.f, -Bone));
		Hips.Add(Hip);
		Knees.Add(Knee);
		for (USceneComponent* Joint : { Hip, Knee })
		{
			if (!bModel || !Quiet(CityLook::AddModel(this, Joint, Joint == Hip ? TEXT("porter_thigh") : TEXT("porter_shin"), Shell)))
			{
				Quiet(CityLook::AddShape(this, Joint, CityLook::EShape::Cylinder, FVector(0.f, 0.f, -Bone * 0.5f), FVector(800.f, 800.f, Bone), Shell));
			}
		}
	}
	SetActorHiddenInGame(true);
}

/** Puts the feet where they stand in the world, and bends the legs to reach them. */
void APorter::Pose()
{
	const float Stride = WalkSpeed * StepSeconds;      // how far the body goes while a foot stands still
	for (int32 i = 0; i < Hips.Num(); ++i)
	{
		// Opposite corners step together. The first half of a leg's cycle it stands, the second it swings.
		const float Cycle = FMath::Frac((Gait + (i == 0 || i == 3 ? 0.f : 1.f)) * 0.5f);
		const bool bStands = Cycle < 0.5f;
		const float Part = bStands ? Cycle * 2.f : Cycle * 2.f - 1.f;
		const float Smooth = Part * Part * (3.f - 2.f * Part);
		const float Along = bStands ? FMath::Lerp(0.5f, -0.5f, Part) * Stride : FMath::Lerp(-0.5f, 0.5f, Smooth) * Stride;
		const float Down = GetActorLocation().Z - FootHeight - (bStands ? 0.f : LiftHeight * FMath::Sin(PI * Part));
		// Two equal bones: the knee stands out from the line to the foot by the same angle on both sides.
		const float Reach = FMath::Min(FMath::Sqrt(Along * Along + Down * Down), Bone * 1.99f);
		const float Lean = FMath::RadiansToDegrees(FMath::Atan2(Along, Down));
		const float Bend = FMath::RadiansToDegrees(FMath::Acos(Reach / (2.f * Bone)));
		const float Side = i < 2 ? 1.f : -1.f;      // front knees point forward, back knees back
		Hips[i]->SetRelativeRotation(FRotator(Lean + Bend * Side, 0.f, 0.f));
		Knees[i]->SetRelativeRotation(FRotator(-2.f * Bend * Side, 0.f, 0.f));
	}
}

void APorter::Footfall(const FVector& Them)
{
	ACityGenerator* City = GetWorld()->GetAuthGameMode<ACityGameMode>()->GetCity();
	const FVector At = GetActorLocation();
	const float Far = FMath::Abs(At.X - Them.X);
	CityAudio::PlayAt(GetWorld(), ECitySound::Impact, FVector(At.X, Them.Y, Them.Z + 2500.f), 1.f, 24000.f);
	City->SetThud(At.X, ThudDistance, ThudSeconds, FMath::Clamp(1.2f - Far / 16000.f, 0.f, 1.f));
	if (Far < ThudDistance)
	{
		// Dust comes down off the walls.
		City->BurstDebris(Them + FVector(FMath::FRandRange(-700.f, 700.f), FMath::FRandRange(-700.f, 700.f), 800.f), 2, 20.f);
		if (!bMet)
		{
			bMet = true;
			GetWorld()->GetAuthGameMode<ACityGameMode>()->Say(TEXT("Walk when it walks. Its steps hide yours."), 4.5f);
		}
	}
}

void APorter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ACityGameMode* Mode = GetWorld()->GetAuthGameMode<ACityGameMode>();
	const AWanderer* Player = Cast<AWanderer>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Mode || !Mode->GetCity() || !Player || !Mode->IsPlaying() || Mode->GetCity()->IsStill())
	{
		return;
	}
	const FVector Them = Player->GetActorLocation();
	if (!bWalking)
	{
		if ((Wait -= DeltaSeconds) > 0.f)
		{
			return;
		}
		bWalking = true;
		Heading = FMath::RandBool() ? 1.f : -1.f;
		SetActorLocationAndRotation(FVector(Them.X - Heading * StartDistance, 0.f, HipHeight), FRotator(0.f, Heading > 0.f ? 0.f : 180.f, 0.f));
		SetActorHiddenInGame(false);
	}
	const int32 Before = FMath::FloorToInt(Gait);
	Gait += DeltaSeconds / StepSeconds;
	FVector At = GetActorLocation();
	At.X += Heading * WalkSpeed * DeltaSeconds;
	At.Z = HipHeight + 110.f * FMath::Sin(2.f * PI * Gait);
	SetActorLocation(At);
	Pose();
	if (FMath::FloorToInt(Gait) != Before)
	{
		Footfall(Them);
	}
	Sweep->SetWorldLocation(FVector(At.X, Them.Y + 500.f * FMath::Sin(Gait * 0.7f), 1500.f));
	Sweep->SetIntensity(150000.f * FMath::Clamp(1.6f - static_cast<float>(FMath::Abs(At.X - Them.X)) / 5000.f, 0.f, 1.f));
	if ((At.X - Them.X) * Heading > EndDistance)
	{
		bWalking = false;
		Wait = FMath::FRandRange(60.f, 100.f);
		Sweep->SetIntensity(0.f);
		SetActorHiddenInGame(true);
	}
}
