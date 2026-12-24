#include "SafeguardUnit.h"
#include "CityAudio.h"
#include "CityGameMode.h"
#include "CityGenerator.h"
#include "Wanderer.h"
#include "Components/LineBatchComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float EyeHeight = 262.f;
}

ASafeguardUnit::ASafeguardUnit()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));

	// Placeholder body: a narrow slab on four long stilts. Replace with a Blender model.
	AddPart(TEXT("Torso"), Cube.Object, RootComponent, FVector(0.f, 0.f, 205.f), FVector(26.f, 52.f, 92.f));
	AddPart(TEXT("Head"), Cylinder.Object, RootComponent, FVector(8.f, 0.f, EyeHeight), FVector(30.f, 30.f, 16.f));
	AddPart(TEXT("Spine"), Cone.Object, RootComponent, FVector(-16.f, 0.f, 236.f), FVector(16.f, 16.f, 120.f));
	const FVector Hips[] = { FVector(12.f, 30.f, 180.f), FVector(12.f, -30.f, 180.f), FVector(-12.f, 26.f, 180.f), FVector(-12.f, -26.f, 180.f) };
	for (int32 i = 0; i < 4; ++i)
	{
		USceneComponent* Hip = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("Hip%d"), i));
		Hip->SetupAttachment(RootComponent);
		Hip->SetRelativeLocation(Hips[i]);
		Limbs.Add(Hip);
		AddPart(*FString::Printf(TEXT("Limb%d"), i), Cylinder.Object, Hip, FVector(0.f, 0.f, -90.f), FVector(8.f, 8.f, 180.f));
	}

	Glow = CreateDefaultSubobject<ULineBatchComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
}

UStaticMeshComponent* ASafeguardUnit::AddPart(const TCHAR* PartName, UStaticMesh* Shape, USceneComponent* Parent, const FVector& At, const FVector& Size)
{
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(PartName);
	Part->SetupAttachment(Parent);
	Part->SetStaticMesh(Shape);
	Part->SetRelativeLocation(At);
	Part->SetRelativeScale3D(Size / 100.f);
	Part->SetCollisionProfileName(TEXT("NoCollision"));
	Parts.Add(Part);
	return Part;
}

void ASafeguardUnit::BeginPlay()
{
	Super::BeginPlay();
	for (UStaticMeshComponent* Part : Parts)
	{
		if (UMaterialInstanceDynamic* Skin = Part->CreateDynamicMaterialInstance(0))
		{
			Skin->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.34f, 0.36f, 0.38f));
		}
	}
	ClickTime = FMath::FRandRange(0.5f, 3.f);
}

void ASafeguardUnit::Setup(ACityGenerator* InCity, const FVector& InPatrolA, const FVector& InPatrolB)
{
	City = InCity;
	PatrolA = InPatrolA;
	PatrolB = InPatrolB;
	SetActorLocation(PatrolA);
}

void ASafeguardUnit::SetState(EUnitState NewState)
{
	if (State == NewState)
	{
		return;
	}
	if (NewState == EUnitState::Chase)
	{
		CityAudio::PlayAt(GetWorld(), ECitySound::UnitShriek, GetActorLocation() + FVector(0.f, 0.f, EyeHeight), 1.f, 5000.f);
	}
	State = NewState;
	StateTime = 0.f;
	UnseenTime = 0.f;
	RepathTime = 0.f;
	PauseTime = NewState == EUnitState::Suspicious ? 0.7f : 0.f;
	Path.Reset();
}

void ASafeguardUnit::HearNoise(const FVector& At, float Radius)
{
	if (State != EUnitState::Chase && FVector::Dist(At, GetActorLocation()) < Radius)
	{
		Investigate(At);
	}
}

void ASafeguardUnit::Investigate(const FVector& At)
{
	LastKnown = At;
	Alert = FMath::Max(Alert, 0.4f);
	if (State == EUnitState::Suspicious)
	{
		StateTime = 0.f;
		GoTo(At);
	}
	else
	{
		SetState(EUnitState::Suspicious);
	}
}

void ASafeguardUnit::Destruct()
{
	CityAudio::PlayAt(GetWorld(), ECitySound::UnitDown, GetActorLocation(), 1.f, 4000.f);
	if (City)
	{
		City->BurstDebris(GetActorLocation() + FVector(0.f, 0.f, 150.f), 30, 700.f);
	}
	Destroy();
}

bool ASafeguardUnit::CanSee(const AWanderer* Target) const
{
	if (!Target || !City || City->IsPocket(Target->GetActorLocation()))
	{
		return false;
	}
	const FVector Eye = GetActorLocation() + FVector(0.f, 0.f, EyeHeight);
	const FVector Body = Target->GetActorLocation();
	const float Distance = FVector::Dist(Eye, Body);
	if (Distance > (Target->IsSneaking() ? SightRangeCrouched : SightRange))
	{
		return false;
	}
	const FVector Flat = (Body - Eye).GetSafeNormal2D();
	// Within 3 m it senses the player from any side.
	if (State != EUnitState::Chase && FVector::DotProduct(Flat, GetActorForwardVector()) < SightConeCosine && Distance > 300.f)
	{
		return false;
	}
	FCollisionQueryParams Query(FName(TEXT("SafeguardSight")), false, this);
	Query.AddIgnoredActor(Target);
	for (const float Height : { 0.f, Target->IsSneaking() ? 35.f : 70.f })
	{
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Body + FVector(0.f, 0.f, Height), ECC_Visibility, Query))
		{
			return true;
		}
	}
	return false;
}

void ASafeguardUnit::GoTo(const FVector& Goal)
{
	PathGoal = Goal;
	if (City)
	{
		City->FindPath(GetActorLocation(), Goal, Path);
	}
}

bool ASafeguardUnit::Walk(float Speed, float DeltaSeconds)
{
	if (Path.Num() == 0)
	{
		return true;
	}
	const FVector Here = GetActorLocation();
	const FVector Next(Path[0].X, Path[0].Y, 0.f);
	const FVector Step = FMath::VInterpConstantTo(Here, Next, DeltaSeconds, Speed);
	const FVector Facing = (Next - Here).GetSafeNormal2D();
	if (!Facing.IsNearlyZero())
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Facing.Rotation(), DeltaSeconds, 6.f));
	}
	// The City may have changed since this path was made.
	const FIntPoint Ahead = City->WorldToCell(Here + Facing * 160.f);
	const FIntPoint Mine = City->WorldToCell(Here);
	if (!City->IsWalkable(Ahead, true) && Ahead != Mine)
	{
		const FVector Center = City->CellToWorld(Mine);
		if (FVector::Dist2D(Here, Center) > 10.f && FVector::Dist2D(Next, Center) > 1.f)
		{
			Path.Insert(Center, 0);   // clipping a corner: step back to the middle first
		}
		else
		{
			Path.Reset();
		}
		return false;
	}
	SetActorLocation(Step);
	if (FVector::Dist2D(Step, Next) < 5.f)
	{
		Path.RemoveAt(0);
	}
	return Path.Num() == 0;
}

void ASafeguardUnit::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ACityGameMode* Mode = GetWorld()->GetAuthGameMode<ACityGameMode>();
	AWanderer* Target = Cast<AWanderer>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Mode || !City)
	{
		return;
	}
	if (!Mode->IsPlaying())
	{
		Animate(0.f, DeltaSeconds);
		return;
	}

	const FVector Before = GetActorLocation();
	const bool bSees = CanSee(Target);
	const float Distance = Target ? FVector::Dist2D(Target->GetActorLocation(), Before) : 1e6f;
	StateTime += DeltaSeconds;
	RepathTime -= DeltaSeconds;
	PauseTime -= DeltaSeconds;

	if (bSees)
	{
		const float Range = Target->IsSneaking() ? SightRangeCrouched : SightRange;
		const float Rate = FMath::Lerp(2.4f, 0.4f, FMath::Clamp(Distance / Range, 0.f, 1.f)) * (Target->IsSneaking() ? 0.6f : 1.f);
		Alert = FMath::Min(1.f, Alert + Rate * DeltaSeconds);
		LastKnown = Target->GetActorLocation();
		UnseenTime = 0.f;
	}
	else
	{
		Alert = FMath::Max(0.f, Alert - 0.2f * DeltaSeconds);
		UnseenTime += DeltaSeconds;
	}

	if (State != EUnitState::Chase && bSees && Alert >= 1.f)
	{
		SetState(EUnitState::Chase);
	}
	else if ((State == EUnitState::Patrol || State == EUnitState::Search) && bSees && Alert > 0.35f)
	{
		SetState(EUnitState::Suspicious);
	}

	switch (State)
	{
	case EUnitState::Patrol:
	{
		const FVector Goal = bTowardB ? PatrolB : PatrolA;
		if (PauseTime > 0.f)
		{
			// Looks around at each end of its route.
			AddActorWorldRotation(FRotator(0.f, 40.f * FMath::Sin(StateTime * 1.6f) * DeltaSeconds, 0.f));
		}
		else if (Path.Num() == 0 && FVector::Dist2D(Before, Goal) < 60.f)
		{
			bTowardB = !bTowardB;
			PauseTime = 2.5f;
		}
		else
		{
			if (Path.Num() == 0 && RepathTime <= 0.f)
			{
				RepathTime = 1.f;
				GoTo(Goal);
			}
			Walk(PatrolSpeed, DeltaSeconds);
		}
		break;
	}

	case EUnitState::Suspicious:
		if (PauseTime <= 0.f)
		{
			if (RepathTime <= 0.f)
			{
				RepathTime = 1.f;
				GoTo(LastKnown);
			}
			if ((Walk(SuspiciousSpeed, DeltaSeconds) && StateTime > 1.5f) || StateTime > 30.f)
			{
				SetState(EUnitState::Search);
			}
		}
		else
		{
			const FRotator Look = (LastKnown - Before).GetSafeNormal2D().Rotation();
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), Look, DeltaSeconds, 4.f));
		}
		break;

	case EUnitState::Chase:
		if (RepathTime <= 0.f)
		{
			RepathTime = 0.25f;
			GoTo(LastKnown);
		}
		if (bSees && Distance < 420.f)
		{
			// Close and in plain sight: go straight for the player.
			const FVector Prey(LastKnown.X, LastKnown.Y, 0.f);
			SetActorLocation(FMath::VInterpConstantTo(Before, Prey, DeltaSeconds, ChaseSpeed));
			SetActorRotation((Prey - Before).GetSafeNormal2D().Rotation());
			Path.Reset();
			RepathTime = 0.f;
			break;
		}
		if (Walk(ChaseSpeed, DeltaSeconds) && UnseenTime > 1.f)
		{
			SetState(EUnitState::Search);
		}
		if (UnseenTime > 8.f)
		{
			SetState(EUnitState::Search);
		}
		break;

	case EUnitState::Search:
		if (StateTime > SearchSeconds)
		{
			Alert = 0.f;
			SetState(EUnitState::Patrol);
		}
		else if (Walk(SuspiciousSpeed, DeltaSeconds) && RepathTime <= 0.f)
		{
			RepathTime = 1.6f;
			GoTo(LastKnown + FVector(FMath::FRandRange(-1100.f, 1100.f), FMath::FRandRange(-1100.f, 1100.f), 0.f));
		}
		break;
	}

	if (bSees && State == EUnitState::Chase && Distance < CatchDistance && FMath::Abs(Target->GetActorLocation().Z - Before.Z) < 260.f)
	{
		Mode->PlayerCaught(false);
	}

	// Clicking gets faster with danger: the player can hear the state.
	ClickTime -= DeltaSeconds;
	if (ClickTime <= 0.f)
	{
		static const float Gaps[] = { 2.6f, 1.1f, 0.28f, 0.8f };
		ClickTime = Gaps[static_cast<int32>(State)] * FMath::FRandRange(0.85f, 1.15f);
		CityAudio::PlayAt(GetWorld(), ECitySound::UnitClick, Before + FVector(0.f, 0.f, EyeHeight), State == EUnitState::Chase ? 0.9f : 0.6f, 3400.f);
	}
	Animate(DeltaSeconds > 0.f ? FVector::Dist2D(GetActorLocation(), Before) / DeltaSeconds : 0.f, DeltaSeconds);
}

void ASafeguardUnit::Animate(float Speed, float DeltaSeconds)
{
	Stride += Speed * DeltaSeconds * 0.022f;
	const float Swing = FMath::Min(26.f, Speed * 0.09f);
	for (int32 i = 0; i < Limbs.Num(); ++i)
	{
		const float Offset = (i == 0 || i == 3) ? 0.f : PI;
		Limbs[i]->SetRelativeRotation(FRotator(Swing * FMath::Sin(Stride + Offset), 0.f, i % 2 == 0 ? 5.f : -5.f));
	}

	// One horizontal eye line. Its brightness is the only alert indicator.
	Glow->Flush();
	const float Bright = State == EUnitState::Chase ? 1.f : 0.2f + 0.6f * Alert;
	const FVector Face = GetActorLocation() + GetActorForwardVector() * 26.f + FVector(0.f, 0.f, EyeHeight);
	const FVector Side = GetActorRightVector() * 9.f;
	Glow->DrawLine(Face - Side, Face + Side, FLinearColor(Bright, Bright, Bright), SDPG_World, 2.5f, 0.f);
}
