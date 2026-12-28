#include "Mason.h"
#include "CityAudio.h"
#include "CityGameMode.h"
#include "CityGenerator.h"
#include "CityLook.h"
#include "Components/LineBatchComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Wanderer.h"

namespace
{
	constexpr float TorchDrop = 560.f;     // from the body down to the torch
	constexpr float CableLength = 9000.f;
}

AMason::AMason()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Sparks = CreateDefaultSubobject<ULineBatchComponent>(TEXT("Sparks"));
	Sparks->SetupAttachment(RootComponent);
	Torch = CreateDefaultSubobject<UPointLightComponent>(TEXT("Torch"));
	Torch->SetupAttachment(RootComponent);
	Torch->SetRelativeLocation(FVector(0.f, 0.f, -TorchDrop + 40.f));
	Torch->SetIntensityUnits(ELightUnits::Unitless);
	Torch->SetAttenuationRadius(3200.f);
	Torch->SetIntensity(0.f);
	Torch->SetCastShadows(false);
}

void AMason::Setup(const FVector& Start)
{
	SetActorLocation(FVector(Start.X, Start.Y, HangHeight));
	UMaterialInstanceDynamic* Shell = CityLook::Paint(this, CityLook::ESurface::Metal, FLinearColor(0.12f, 0.123f, 0.128f));
	const bool bModel = CityLook::AddModel(this, RootComponent, TEXT("mason_body"), Shell) != nullptr;
	if (!bModel)
	{
		CityLook::AddShape(this, RootComponent, CityLook::EShape::Cube, FVector::ZeroVector, FVector(420.f, 300.f, 180.f), Shell);
	}
	CityLook::AddShape(this, RootComponent, CityLook::EShape::Cylinder, FVector(0.f, 0.f, CableLength * 0.5f), FVector(16.f, 16.f, CableLength), Shell);
	for (int32 i = 0; i < 3; ++i)
	{
		USceneComponent* Arm = NewObject<USceneComponent>(this);
		Arm->SetupAttachment(RootComponent);
		Arm->RegisterComponent();
		Arm->SetRelativeLocation(FVector(0.f, 0.f, -70.f));
		Arms.Add(Arm);
		if (!bModel || !CityLook::AddModel(this, Arm, TEXT("mason_arm"), Shell))
		{
			CityLook::AddShape(this, Arm, CityLook::EShape::Cylinder, FVector(90.f, 0.f, -240.f), FVector(26.f, 26.f, 480.f), Shell);
		}
	}
}

/** An open street some way ahead of the player, with room for the arms. */
bool AMason::ChooseStreet(const FVector& Near)
{
	const ACityGenerator* City = GetWorld()->GetAuthGameMode<ACityGameMode>()->GetCity();
	const FIntPoint From = City->WorldToCell(Near);
	const auto IsOpen = [City](int32 Row, int32 Col)
	{
		const FCityCell* Data = City->Find(FIntPoint(Row, Col));
		return Data && !Data->bWall;
	};
	for (int32 Try = 0; Try < 60; ++Try)
	{
		const FIntPoint Cell(From.X + FMath::RandRange(3, 9), From.Y + FMath::RandRange(-6, 6));
		const FVector At = City->CellToWorld(Cell);
		if (IsOpen(Cell.X, Cell.Y) && IsOpen(Cell.X + 1, Cell.Y) && IsOpen(Cell.X - 1, Cell.Y) && IsOpen(Cell.X, Cell.Y + 1) && IsOpen(Cell.X, Cell.Y - 1)
			&& City->IsWalkable(Cell, true) && !City->IsPocket(At))
		{
			Street = At;
			return true;
		}
	}
	return false;
}

void AMason::SetStep(EStep New)
{
	Step = New;
	StepTime = 0.f;
	Hiss = 0.f;
}

void AMason::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ACityGameMode* Mode = GetWorld()->GetAuthGameMode<ACityGameMode>();
	const AWanderer* Player = Cast<AWanderer>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Mode || !Mode->GetCity() || !Player || !Mode->IsPlaying())
	{
		DrawTorch(false);
		return;
	}
	Clock += DeltaSeconds;
	StepTime += DeltaSeconds;
	FVector At = GetActorLocation();
	const FVector Them = Player->GetActorLocation();
	const float Way = FMath::Clamp(StepTime / DropSeconds, 0.f, 1.f);
	const float Part = Way * Way * (3.f - 2.f * Way);
	float Open = 0.25f;      // how far the arms are spread
	switch (Step)
	{
	case EStep::Travel:
		if (!bHasStreet)
		{
			if ((Wait -= DeltaSeconds) <= 0.f)
			{
				Wait = 2.f;
				bHasStreet = ChooseStreet(Them);
			}
			break;
		}
		At = FMath::VInterpConstantTo(At, FVector(Street.X, Street.Y, HangHeight), DeltaSeconds, TravelSpeed);
		if (FVector::Dist2D(At, Street) < 1.f)
		{
			SetStep(EStep::Drop);
			CityAudio::PlayAt(GetWorld(), ECitySound::Rumble, Street, 0.8f, 5000.f);
		}
		break;

	case EStep::Drop:
		At.Z = FMath::Lerp(HangHeight, WorkHeight, Part);
		Open = 0.25f + 0.75f * Part;
		if (StepTime >= DropSeconds)
		{
			SetStep(EStep::Weld);
		}
		break;

	case EStep::Weld:
		Open = 1.f;
		if ((Hiss -= DeltaSeconds) <= 0.f)
		{
			Hiss = 1.3f;
			CityAudio::PlayAt(GetWorld(), ECitySound::Steam, Street, 0.5f, 3200.f);
		}
		if (!bMet && FVector::Dist2D(Street, Them) < RoarDistance)
		{
			bMet = true;
			Mode->Say(TEXT("It is still building. Beside it, they hardly hear you."), 4.f);
		}
		if (StepTime >= WeldSeconds)
		{
			SetStep(EStep::Lift);
		}
		break;

	case EStep::Lift:
		At.Z = FMath::Lerp(WorkHeight, HangHeight, Part);
		Open = 1.f - 0.75f * Part;
		if (StepTime >= DropSeconds)
		{
			SetStep(EStep::Travel);
			bHasStreet = false;
			Wait = 5.f;
		}
		break;
	}
	SetActorLocation(At);
	SetActorRotation(FRotator(0.f, Clock * 4.f, 0.f));
	for (int32 i = 0; i < Arms.Num(); ++i)
	{
		const float Work = Step == EStep::Weld ? 5.f * FMath::Sin(Clock * (1.7f + 0.4f * i) + i * 2.f) : 0.f;
		Arms[i]->SetRelativeRotation(FRotator(-34.f * (1.f - Open) + Work, 120.f * i, 0.f));
	}
	const bool bLit = Step == EStep::Weld;
	Mode->GetCity()->SetLoud(Street, bLit ? RoarDistance : 0.f);
	DrawTorch(bLit);
}

void AMason::DrawTorch(bool bLit)
{
	Sparks->Flush();
	if (!bLit)
	{
		Torch->SetIntensity(0.f);
		return;
	}
	Torch->SetIntensity(FMath::FRandRange(60000.f, 170000.f));
	const FVector Tip = GetActorLocation() - FVector(0.f, 0.f, TorchDrop);
	for (int32 i = 0; i < 14; ++i)
	{
		const FVector Way(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.3f, 0.7f));
		const float Reach = FMath::FRandRange(20.f, 190.f);
		Sparks->DrawLine(Tip + Way * (Reach * 0.6f), Tip + Way * Reach, FLinearColor(3.f, 3.1f, 3.3f), SDPG_World, 1.6f, 0.f);
	}
}
