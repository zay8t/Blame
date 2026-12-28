#include "SafeguardUnit.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "CityAudio.h"
#include "CityGameMode.h"
#include "CityGenerator.h"
#include "Components/LineBatchComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Partner.h"
#include "Wanderer.h"

namespace
{
	constexpr float EyeHeight = 262.f;
	constexpr float ActiveDistance = 13000.f;
	constexpr float AlarmRadius = 5000.f;
	constexpr float AlarmSeconds = 7.f;
}

ASafeguardUnit::ASafeguardUnit()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Glow = CreateDefaultSubobject<ULineBatchComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
}

void ASafeguardUnit::BuildBody()
{
	using namespace CityLook;
	if (Kind == EUnitKind::Hunter)
	{
		FFigureStyle Style;
		Style.Body = TEXT("hunter");
		Style.Cloth = FLinearColor(0.5f, 0.52f, 0.55f);
		Style.Scale = 1.28f;
		Style.bHood = false;
		Style.bCoat = false;
		Style.bArmour = true;
		Figure.Build(this, RootComponent, Style);
		return;
	}

	if (Kind == EUnitKind::Sentry)
	{
		// A mast with one lens. Plain shapes stand in until the Blender parts are imported.
		UMaterialInstanceDynamic* Shell = Paint(this, ESurface::Flake, FLinearColor(0.2f, 0.21f, 0.22f));
		Trunk = AddJoint(this, RootComponent, FVector(0.f, 0.f, EyeHeight));
		if (AddModel(this, RootComponent, TEXT("sentry_base"), Shell))
		{
			AddModel(this, Trunk, TEXT("sentry_head"), Shell);
		}
		else
		{
			AddShape(this, RootComponent, EShape::Cylinder, FVector(0.f, 0.f, 8.f), FVector(90.f, 90.f, 16.f), Shell);
			AddShape(this, RootComponent, EShape::Cylinder, FVector(0.f, 0.f, 120.f), FVector(16.f, 16.f, 240.f), Shell);
			for (int32 i = 0; i < 3; ++i)
			{
				const float Turn = i * 2.0944f;
				AddShape(this, RootComponent, EShape::Cone, FVector(34.f * FMath::Cos(Turn), 34.f * FMath::Sin(Turn), 45.f), FVector(12.f, 12.f, 90.f), Shell);
			}
			AddShape(this, Trunk, EShape::Cylinder, FVector::ZeroVector, FVector(58.f, 58.f, 34.f), Shell);
			AddShape(this, Trunk, EShape::Cube, FVector(-34.f, 0.f, 8.f), FVector(46.f, 12.f, 60.f), Shell);
		}
		Gaze = NewObject<USpotLightComponent>(this);
		Gaze->SetMobility(EComponentMobility::Movable);
		Gaze->SetupAttachment(Trunk);
		Gaze->SetRelativeLocation(FVector(34.f, 0.f, 0.f));
		Gaze->SetRelativeRotation(FRotator(-7.f, 0.f, 0.f));
		Gaze->SetIntensityUnits(ELightUnits::Unitless);
		Gaze->SetIntensity(60000.f);
		Gaze->SetLightColor(FLinearColor(0.86f, 0.94f, 1.f));
		Gaze->SetAttenuationRadius(2400.f);
		Gaze->SetInnerConeAngle(18.f);
		Gaze->SetOuterConeAngle(32.f);
		Gaze->SetCastShadows(false);
		Gaze->VolumetricScatteringIntensity = 4.f;
		Gaze->RegisterComponent();
		return;
	}

	if (Kind == EUnitKind::Listener)
	{
		// A great horn on four long legs, and nothing that could be called a face.
		UMaterialInstanceDynamic* Shell = Paint(this, ESurface::Flake, FLinearColor(0.1f, 0.103f, 0.108f));
		UMaterialInstanceDynamic* Core = Paint(this, ESurface::Cloth, FLinearColor(0.03f, 0.031f, 0.033f));
		Trunk = AddJoint(this, RootComponent, FVector::ZeroVector);
		const bool bHorn = AddModel(this, Trunk, TEXT("listener_horn"), Shell) != nullptr;
		AddModel(this, Trunk, TEXT("listener_core"), Core);
		if (!bHorn)
		{
			AddShape(this, Trunk, EShape::Cone, FVector(20.f, 0.f, 236.f), FVector(110.f, 110.f, 130.f), Shell, FRotator(90.f, 0.f, 0.f));
			AddShape(this, Trunk, EShape::Cube, FVector(-10.f, 0.f, 190.f), FVector(40.f, 44.f, 60.f), Core);
		}
		for (int32 i = 0; i < 4; ++i)
		{
			USceneComponent* Hip = AddJoint(this, Trunk, FVector(i < 2 ? 18.f : -26.f, i % 2 == 0 ? 34.f : -34.f, 180.f));
			USceneComponent* Bend = AddJoint(this, Hip, FVector(0.f, 0.f, -92.f));
			if (!AddModel(this, Hip, TEXT("guard_upper"), Shell))
			{
				AddShape(this, Hip, EShape::Cylinder, FVector(0.f, 0.f, -46.f), FVector(7.f, 7.f, 92.f), Shell);
			}
			if (!AddModel(this, Bend, TEXT("guard_lower"), Shell))
			{
				AddShape(this, Bend, EShape::Cone, FVector(0.f, 0.f, -46.f), FVector(8.f, 8.f, 92.f), Shell, FRotator(180.f, 0.f, 0.f));
			}
			Limbs.Add(Hip);
			Knees.Add(Bend);
		}
		return;
	}

	const bool bSilicon = Kind == EUnitKind::Silicon;
	UMaterialInstanceDynamic* Skin = Paint(this, ESurface::Flake, bSilicon ? FLinearColor(0.045f, 0.047f, 0.05f) : FLinearColor(0.42f, 0.44f, 0.46f));
	Trunk = AddJoint(this, RootComponent, FVector::ZeroVector);

	// With the Blender parts imported, Block does nothing and Wear dresses each joint instead.
	const bool bModels = Model(TEXT("guard_core")) != nullptr;
	const auto Block = [this, bModels](USceneComponent* Joint, EShape Shape, const FVector& At, const FVector& Size, UMaterialInstanceDynamic* Paintwork, const FRotator& Turn = FRotator::ZeroRotator)
	{
		if (!bModels)
		{
			AddShape(this, Joint, Shape, At, Size, Paintwork, Turn);
		}
	};
	const auto Wear = [this, bModels](USceneComponent* Joint, const TCHAR* Part, UMaterialInstanceDynamic* Paintwork)
	{
		if (bModels)
		{
			AddModel(this, Joint, Part, Paintwork);
		}
	};
	UMaterialInstanceDynamic* Dark = Paint(this, ESurface::Cloth, FLinearColor(0.035f, 0.036f, 0.038f));
	Wear(Trunk, bSilicon ? TEXT("silicon_core") : TEXT("guard_core"), Dark);
	Wear(Trunk, bSilicon ? TEXT("silicon_shards") : TEXT("guard_shell"), Skin);

	if (bSilicon)
	{
		// A low, spined thing that folds flat when it sleeps.
		Block(Trunk, EShape::Sphere, FVector(0.f, 0.f, 74.f), FVector(120.f, 74.f, 58.f), Skin);
		Block(Trunk, EShape::Sphere, FVector(58.f, 0.f, 82.f), FVector(48.f, 36.f, 30.f), Skin);
		for (int32 i = 0; i < 7; ++i)
		{
			Block(Trunk, EShape::Cone, FVector(-46.f + 14.f * i, 12.f * FMath::Sin(i * 2.1f), 106.f), FVector(12.f, 12.f, 40.f + 22.f * FMath::Abs(FMath::Sin(i * 1.7f))), Skin, FRotator(26.f, 0.f, 14.f * FMath::Sin(i * 2.6f)));
		}
		for (int32 i = 0; i < 6; ++i)
		{
			const float Side = i % 2 == 0 ? -1.f : 1.f;
			USceneComponent* Hip = AddJoint(this, Trunk, FVector(40.f - 38.f * (i / 2), Side * 30.f, 78.f));
			Block(Hip, EShape::Cylinder, FVector(0.f, 0.f, 32.f), FVector(9.f, 9.f, 64.f), Skin);
			USceneComponent* Bend = AddJoint(this, Hip, FVector(0.f, 0.f, 64.f));
			Block(Bend, EShape::Cone, FVector(0.f, 0.f, 62.f), FVector(9.f, 9.f, 124.f), Skin);
			Wear(Hip, TEXT("silicon_upper"), Skin);
			Wear(Bend, TEXT("silicon_lower"), Skin);
			Limbs.Add(Hip);
			Knees.Add(Bend);
		}
		return;
	}

	// Safeguard: a narrow slab on four long jointed stilts.
	Block(Trunk, EShape::Cube, FVector(0.f, 0.f, 212.f), FVector(24.f, 50.f, 84.f), Skin);
	Block(Trunk, EShape::Cube, FVector(13.f, 0.f, 222.f), FVector(8.f, 34.f, 48.f), Skin, FRotator(-8.f, 0.f, 0.f));
	Block(Trunk, EShape::Cylinder, FVector(8.f, 0.f, EyeHeight), FVector(32.f, 32.f, 15.f), Skin);
	Block(Trunk, EShape::Cone, FVector(-18.f, 0.f, 246.f), FVector(16.f, 16.f, 120.f), Skin, FRotator(12.f, 0.f, 0.f));
	const FVector Hips[] = { FVector(12.f, 30.f, 180.f), FVector(12.f, -30.f, 180.f), FVector(-12.f, 26.f, 180.f), FVector(-12.f, -26.f, 180.f) };
	for (const FVector& At : Hips)
	{
		USceneComponent* Hip = AddJoint(this, Trunk, At);
		Block(Hip, EShape::Sphere, FVector::ZeroVector, FVector(17.f), Skin);
		Block(Hip, EShape::Cylinder, FVector(0.f, 0.f, -46.f), FVector(9.f, 9.f, 92.f), Skin);
		USceneComponent* Bend = AddJoint(this, Hip, FVector(0.f, 0.f, -92.f));
		Block(Bend, EShape::Sphere, FVector::ZeroVector, FVector(12.f), Skin);
		Block(Bend, EShape::Cone, FVector(0.f, 0.f, -46.f), FVector(10.f, 10.f, 92.f), Skin, FRotator(180.f, 0.f, 0.f));
		Wear(Hip, TEXT("guard_upper"), Skin);
		Wear(Bend, TEXT("guard_lower"), Skin);
		Limbs.Add(Hip);
		Knees.Add(Bend);
	}
}

void ASafeguardUnit::Setup(EUnitKind InKind, ACityGenerator* InCity, const FVector& InPatrolA, const FVector& InPatrolB)
{
	Kind = InKind;
	City = InCity;
	PatrolA = InPatrolA;
	PatrolB = InPatrolB;
	SetActorLocation(PatrolA);
	ClickTime = FMath::FRandRange(0.5f, 3.f);
	BuildBody();
	if (Kind == EUnitKind::Hunter)
	{
		SetState(EUnitState::Chase);
	}
	else if (Kind == EUnitKind::Sentry)
	{
		// The light shows what it can see.
		SightRange = 2300.f;
		SightRangeCrouched = 1500.f;
		SightConeCosine = 0.85f;
		// It watches the way with the longest view.
		float Best = -1.f;
		for (int32 i = 0; i < 4; ++i)
		{
			const FIntPoint Step(i == 0 ? 1 : (i == 1 ? -1 : 0), i == 2 ? 1 : (i == 3 ? -1 : 0));
			FIntPoint Cell = City->WorldToCell(PatrolA);
			int32 Length = 0;
			while (Length < 7 && City->Find(FIntPoint(Cell.X + Step.X, Cell.Y + Step.Y)) && !City->Find(FIntPoint(Cell.X + Step.X, Cell.Y + Step.Y))->bWall)
			{
				Cell = FIntPoint(Cell.X + Step.X, Cell.Y + Step.Y);
				++Length;
			}
			if (Length > Best)
			{
				Best = static_cast<float>(Length);
				Facing0 = i == 0 ? 0.f : (i == 1 ? 180.f : (i == 2 ? 90.f : -90.f));
			}
		}
		StateTime = FMath::FRandRange(0.f, 12.f);
	}
	else if (Kind == EUnitKind::Silicon || Kind == EUnitKind::Listener)
	{
		SetActorRotation(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f));
	}
}

bool ASafeguardUnit::TakeBeam()
{
	if (Kind == EUnitKind::Hunter)
	{
		StunTime = StunSeconds;
		CityAudio::PlayAt(GetWorld(), ECitySound::UnitDown, GetActorLocation(), 1.f, 4000.f);
		return false;
	}
	Destruct();
	return true;
}

void ASafeguardUnit::SetState(EUnitState NewState)
{
	if (State == NewState)
	{
		return;
	}
	if ((NewState == EUnitState::Suspicious && Kind == EUnitKind::Silicon) || (NewState == EUnitState::Chase && Kind == EUnitKind::Listener))
	{
		CityAudio::PlayAt(GetWorld(), ECitySound::Scrape, GetActorLocation(), 1.f, 3500.f);
	}
	if (NewState == EUnitState::Chase && Kind != EUnitKind::Silicon && Kind != EUnitKind::Listener && Kind != EUnitKind::Sentry)
	{
		CityAudio::PlayAt(GetWorld(), ECitySound::UnitShriek, GetActorLocation() + FVector(0.f, 0.f, EyeHeight), 1.f, 5000.f);
	}
	if (NewState == EUnitState::Chase && Kind != EUnitKind::Hunter)
	{
		if (ACityGameMode* Mode = GetWorld()->GetAuthGameMode<ACityGameMode>())
		{
			Mode->CountChase();
		}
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
	if (Kind == EUnitKind::Hunter || Kind == EUnitKind::Sentry)
	{
		return;
	}
	Radius *= City ? City->GetHearScale() : 1.f;
	const float Distance = FVector::Dist(At, GetActorLocation());
	if (Kind == EUnitKind::Listener)
	{
		const float Reach = FMath::Min(Radius * ListenerHearing, 7000.f);
		if (Distance < Reach)
		{
			LastKnown = At;
			if (State == EUnitState::Chase)
			{
				StateTime = 0.f;
				RepathTime = FMath::Min(RepathTime, 0.05f);
			}
			else
			{
				// One far sound makes it turn. A second, or a close one, makes it run.
				SetState(State != EUnitState::Patrol || Distance < Reach * 0.45f ? EUnitState::Chase : EUnitState::Suspicious);
			}
		}
		return;
	}
	if (Kind == EUnitKind::Silicon)
	{
		// It only feels nearby floor vibration, but it feels it well.
		if (State == EUnitState::Patrol && Distance < FMath::Min(Radius * 1.4f, 2600.f))
		{
			LastKnown = At;
			SetState(EUnitState::Suspicious);
		}
		return;
	}
	if (State != EUnitState::Chase && Distance < Radius)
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

void ASafeguardUnit::Distract(const FVector& At)
{
	Alert = 0.f;
	State = EUnitState::Patrol;
	SetState(EUnitState::Suspicious);
	LastKnown = At;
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
	return Target && SeesPoint(Target->GetActorLocation(), Target->IsSneaking(), Target->IsSneaking() ? 35.f : 70.f, Target);
}

bool ASafeguardUnit::SeesPoint(const FVector& Body, bool bLow, float TopHeight, const AActor* Target) const
{
	if (!City || City->IsPocket(Body))
	{
		return false;
	}
	const FVector Eye = GetActorLocation() + FVector(0.f, 0.f, EyeHeight);
	const float Distance = FVector::Dist(Eye, Body);
	if (Distance > (bLow ? SightRangeCrouched : SightRange) * City->GetSightScale(bLow) * (City->IsDarkAt(Body) ? City->DarkSight : 1.f))
	{
		return false;
	}
	const FVector Flat = (Body - Eye).GetSafeNormal2D();
	// Within 3 m it senses the player from any side.
	if (State != EUnitState::Chase && FVector::DotProduct(Flat, GetActorForwardVector()) < SightConeCosine && Distance > 300.f)
	{
		return false;
	}
	if (Distance > 300.f && City->IsAshBetween(Eye, Body))
	{
		return false;
	}
	FCollisionQueryParams Query(FName(TEXT("SafeguardSight")), false, this);
	Query.AddIgnoredActor(Target);
	for (const float Height : { 0.f, TopHeight })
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

void ASafeguardUnit::RushAt(const FVector& Prey, float Speed, float DeltaSeconds)
{
	const FVector Here = GetActorLocation();
	const FVector Goal(Prey.X, Prey.Y, 0.f);
	SetActorLocation(FMath::VInterpConstantTo(Here, Goal, DeltaSeconds, Speed));
	const FVector Facing = (Goal - Here).GetSafeNormal2D();
	if (!Facing.IsNearlyZero())
	{
		SetActorRotation(Facing.Rotation());
	}
	Path.Reset();
	RepathTime = 0.f;
}

void ASafeguardUnit::TryCatch(const AWanderer* Target, const APartner* Child)
{
	ACityGameMode* Mode = GetWorld()->GetAuthGameMode<ACityGameMode>();
	const FVector Here = GetActorLocation();
	const auto Touches = [this, &Here](const FVector& At)
	{
		return FVector::Dist2D(At, Here) < CatchDistance && FMath::Abs(At.Z - Here.Z) < 260.f && !City->IsPocket(At);
	};
	if (Mode && Target && Touches(Target->GetActorLocation()))
	{
		Mode->PlayerCaught(ELoss::Caught);
	}
	else if (Mode && Child && Touches(Child->GetActorLocation()))
	{
		Mode->PlayerCaught(ELoss::ChildTaken);
	}
}

void ASafeguardUnit::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const ACityGameMode* Mode = GetWorld()->GetAuthGameMode<ACityGameMode>();
	const AWanderer* Target = Cast<AWanderer>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Mode || !City)
	{
		return;
	}
	if (IsFar(Target))
	{
		return;
	}
	if (!Mode->IsPlaying())
	{
		Animate(0.f, DeltaSeconds);
		return;
	}
	const APartner* Partner = Mode->GetPartner();
	const APartner* Child = Partner && Partner->IsVulnerable() ? Partner : nullptr;
	Notice = Mode->GetLevel().Notice * Mode->GetMercy();
	Pace = Mode->GetLevel().Chase;
	const FVector Start = GetActorLocation();
	StateTime += DeltaSeconds;
	RepathTime -= DeltaSeconds;
	PauseTime -= DeltaSeconds;

	switch (Kind)
	{
	case EUnitKind::Silicon: TickSilicon(Target, DeltaSeconds); break;
	case EUnitKind::Listener: TickListener(DeltaSeconds); break;
	case EUnitKind::Hunter:  TickHunter(Target, DeltaSeconds); break;
	case EUnitKind::Sentry:  TickSentry(Target, DeltaSeconds); break;
	default:                 TickSafeguard(Target, Child, DeltaSeconds); break;
	}
	const bool bGrabs = State == EUnitState::Chase || (Kind == EUnitKind::Listener && State == EUnitState::Search);
	if (bGrabs && StunTime <= 0.f && Kind != EUnitKind::Sentry)
	{
		TryCatch(Target, Child);
	}

	// Clicking gets faster with danger: the player can hear the state.
	ClickTime -= DeltaSeconds;
	if (ClickTime <= 0.f && !IsAsleep() && Kind != EUnitKind::Sentry)
	{
		static const float Gaps[] = { 2.6f, 1.1f, 0.28f, 0.8f };
		ClickTime = Gaps[static_cast<int32>(State)] * FMath::FRandRange(0.85f, 1.15f) * (Kind == EUnitKind::Hunter ? 2.f : 1.f);
		CityAudio::PlayAt(GetWorld(), ECitySound::UnitClick, Start + FVector(0.f, 0.f, EyeHeight), State == EUnitState::Chase ? 0.9f : 0.6f, 3400.f);
	}
	Animate(DeltaSeconds > 0.f ? FVector::Dist2D(GetActorLocation(), Start) / DeltaSeconds : 0.f, DeltaSeconds);
}

bool ASafeguardUnit::IsFar(const AWanderer* Target)
{
	const bool bFar = Kind != EUnitKind::Hunter && Target && FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) > ActiveDistance;
	if (bFar != IsHidden())
	{
		SetActorHiddenInGame(bFar);
		if (bFar)
		{
			Glow->Flush();
			Alert = 0.f;
			SetState(EUnitState::Patrol);
		}
	}
	return bFar;
}

void ASafeguardUnit::TickListener(float DeltaSeconds)
{
	const FVector Here = GetActorLocation();
	switch (State)
	{
	case EUnitState::Patrol:
		// It drifts around its own corner of the floor, and stops often.
		if (Path.Num() == 0 && RepathTime <= 0.f)
		{
			RepathTime = FMath::FRandRange(5.f, 10.f);
			GoTo(PatrolA + FVector(FMath::FRandRange(-1000.f, 1000.f), FMath::FRandRange(-1000.f, 1000.f), 0.f));
		}
		Walk(120.f, DeltaSeconds);
		break;

	case EUnitState::Suspicious:
		if (PauseTime > 0.f)
		{
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), (LastKnown - Here).GetSafeNormal2D().Rotation(), DeltaSeconds, 5.f));
			break;
		}
		if (RepathTime <= 0.f)
		{
			RepathTime = 1.f;
			GoTo(LastKnown);
		}
		if ((Walk(280.f, DeltaSeconds) && StateTime > 1.5f) || StateTime > 20.f)
		{
			SetState(EUnitState::Search);
		}
		break;

	case EUnitState::Chase:
		if (RepathTime <= 0.f)
		{
			RepathTime = 0.25f;
			GoTo(LastKnown);
		}
		if ((Walk(ListenerSpeed * Pace, DeltaSeconds) && StateTime > 0.4f) || StateTime > 12.f)
		{
			SetState(EUnitState::Search);
		}
		break;

	default:
		// It feels around where the sound was. Anyone who stands still further off is safe.
		if (StateTime > 6.f)
		{
			SetState(EUnitState::Patrol);
		}
		else if (Walk(200.f, DeltaSeconds) && RepathTime <= 0.f)
		{
			RepathTime = 1.2f;
			GoTo(LastKnown + FVector(FMath::FRandRange(-500.f, 500.f), FMath::FRandRange(-500.f, 500.f), 0.f));
		}
		break;
	}
}

void ASafeguardUnit::TickSentry(const AWanderer* Target, float DeltaSeconds)
{
	if (State == EUnitState::Chase)
	{
		// The alarm. It stares, then forgets.
		if (Target && CanSee(Target))
		{
			LastKnown = Target->GetActorLocation();
		}
		const FRotator Look = (LastKnown - GetActorLocation()).GetSafeNormal2D().Rotation();
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Look, DeltaSeconds, 3.f));
		if (StateTime > AlarmSeconds)
		{
			Alert = 0.f;
			SetState(EUnitState::Patrol);
		}
		return;
	}
	const FRotator Sweep(0.f, Facing0 + 65.f * FMath::Sin(StateTime * 0.45f), 0.f);
	const bool bSees = CanSee(Target);
	if (!bSees)
	{
		Alert = FMath::Max(0.f, Alert - 0.35f * DeltaSeconds);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Sweep, DeltaSeconds, 3.f));
		return;
	}
	// It stops on what it sees. That pause is the time to get out of the light.
	StateTime -= DeltaSeconds;
	LastKnown = Target->GetActorLocation();
	Alert = FMath::Min(1.f, Alert + 0.8f * Notice * DeltaSeconds);
	if (Alert >= 1.f)
	{
		SetState(EUnitState::Chase);
		CityAudio::PlayAt(GetWorld(), ECitySound::UnitShriek, GetActorLocation() + FVector(0.f, 0.f, EyeHeight), 1.f, 6000.f);
		if (ACityGameMode* Mode = GetWorld()->GetAuthGameMode<ACityGameMode>())
		{
			Mode->ReportNoise(LastKnown, AlarmRadius);
		}
	}
}

void ASafeguardUnit::TickSilicon(const AWanderer* Target, float DeltaSeconds)
{
	const FVector Here = GetActorLocation();
	const FVector Prey = Target ? Target->GetActorLocation() : Here + FVector(1e6f, 0.f, 0.f);
	const float Distance = FVector::Dist2D(Prey, Here);
	const bool bReachable = !City->IsPocket(Prey);
	Rise = FMath::FInterpTo(Rise, State == EUnitState::Patrol && Path.Num() == 0 ? 0.f : 1.f, DeltaSeconds, 4.f);

	switch (State)
	{
	case EUnitState::Patrol:
		if (bReachable && Distance < (Target && Target->IsSneaking() ? FeelDistanceCrouched : FeelDistance))
		{
			LastKnown = Prey;
			SetState(EUnitState::Suspicious);
		}
		else if (FVector::Dist2D(Here, PatrolA) > 60.f)
		{
			if (Path.Num() == 0 && RepathTime <= 0.f)
			{
				RepathTime = 1.f;
				GoTo(PatrolA);
			}
			Walk(140.f, DeltaSeconds);
		}
		break;

	case EUnitState::Suspicious:
		// It unfolds first. That scrape is the player's warning.
		if (StateTime > 0.9f)
		{
			SetState(EUnitState::Chase);
		}
		break;

	case EUnitState::Chase:
	{
		const bool bSees = SeesPoint(Prey, false, 40.f, Target) && Distance < 1100.f;
		if (bSees)
		{
			LastKnown = Prey;
		}
		if (bSees && Distance < 420.f)
		{
			RushAt(Prey, RushSpeed * Pace, DeltaSeconds);
		}
		else
		{
			if (RepathTime <= 0.f)
			{
				RepathTime = 0.3f;
				GoTo(LastKnown);
			}
			Walk(RushSpeed * Pace, DeltaSeconds);
		}
		if (StateTime > RushSeconds)
		{
			SetState(EUnitState::Search);
		}
		break;
	}

	default:
		// Exhausted. This is the moment to get away.
		if (StateTime > 4.f)
		{
			SetState(EUnitState::Patrol);
		}
		break;
	}
}

void ASafeguardUnit::TickHunter(const AWanderer* Target, float DeltaSeconds)
{
	State = EUnitState::Chase;
	if (StunTime > 0.f)
	{
		StunTime -= DeltaSeconds;
		return;
	}
	if (!Target)
	{
		return;
	}
	const FVector Prey = Target->GetActorLocation();
	if (CanSee(Target) && FVector::Dist2D(Prey, GetActorLocation()) < 420.f)
	{
		RushAt(Prey, HunterSpeed * Pace, DeltaSeconds);
		return;
	}
	if (RepathTime <= 0.f)
	{
		RepathTime = 0.5f;
		GoTo(Prey);
	}
	Walk(HunterSpeed * Pace, DeltaSeconds);
}

void ASafeguardUnit::TickSafeguard(const AWanderer* Target, const APartner* Child, float DeltaSeconds)
{
	const FVector Before = GetActorLocation();
	// It looks for the player first, then for the child.
	const bool bSeesPlayer = CanSee(Target);
	const bool bSeesChild = !bSeesPlayer && Child && SeesPoint(Child->GetActorLocation() + FVector(0.f, 0.f, 60.f), true, 30.f, Child);
	const bool bSees = bSeesPlayer || bSeesChild;
	const FVector Prey = bSeesChild ? Child->GetActorLocation() : (Target ? Target->GetActorLocation() : Before + FVector(1e6f, 0.f, 0.f));
	const float Distance = FVector::Dist2D(Prey, Before);
	const bool bLow = bSeesChild || (Target && Target->IsSneaking());

	if (bSees)
	{
		const float Range = bLow ? SightRangeCrouched : SightRange;
		const float Rate = FMath::Lerp(2.4f, 0.4f, FMath::Clamp(Distance / Range, 0.f, 1.f)) * (bLow ? 0.6f : 1.f);
		Alert = FMath::Min(1.f, Alert + Rate * Notice * DeltaSeconds);
		LastKnown = Prey;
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
			// Close and in plain sight: go straight for them.
			RushAt(LastKnown, ChaseSpeed * Pace, DeltaSeconds);
			break;
		}
		if (Walk(ChaseSpeed * Pace, DeltaSeconds) && UnseenTime > 1.f)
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
}

void ASafeguardUnit::Animate(float Speed, float DeltaSeconds)
{
	Glow->Flush();
	const FVector Ahead = GetActorForwardVector();
	const FVector Side = GetActorRightVector();

	if (Kind == EUnitKind::Hunter)
	{
		Figure.Animate(Speed, StunTime > 0.f ? 1.f : 0.f, 0.f, 0.f, false, DeltaSeconds);
		const float Bright = StunTime > 0.f ? 0.08f : 1.f;
		const FVector Face = GetActorLocation() + Ahead * 24.f + FVector(0.f, 0.f, StunTime > 0.f ? 150.f : 212.f);
		Glow->DrawLine(Face - Side * 6.f, Face + Side * 6.f, FLinearColor(Bright, Bright, Bright), SDPG_World, 2.f, 0.f);
		return;
	}

	if (!Trunk)
	{
		return;
	}
	if (Kind == EUnitKind::Sentry)
	{
		const float Lit = State == EUnitState::Chase ? (FMath::Sin(GetWorld()->GetTimeSeconds() * 22.f) > 0.f ? 1.f : 0.3f) : 0.5f + 0.5f * Alert;
		Gaze->SetIntensity(90000.f * Lit);
		const FVector Lens = GetActorLocation() + Ahead * 31.f + FVector(0.f, 0.f, EyeHeight);
		Glow->DrawLine(Lens - Side * 8.f, Lens + Side * 8.f, FLinearColor(Lit, Lit, Lit), SDPG_World, 5.f, 0.f);
		return;
	}
	Stride += Speed * DeltaSeconds * (Kind == EUnitKind::Silicon ? 0.035f : 0.022f);
	const float Time = GetWorld()->GetTimeSeconds();

	if (Kind == EUnitKind::Silicon)
	{
		// Rise 0: folded on the floor. Rise 1: up on six legs.
		Trunk->SetRelativeLocation(FVector(0.f, 0.f, FMath::Lerp(-44.f, 6.f, Rise) + 2.f * FMath::Sin(Time * 1.3f)));
		for (int32 i = 0; i < Limbs.Num(); ++i)
		{
			const float Out = i % 2 == 0 ? -1.f : 1.f;
			const float Step = FMath::Sin(Stride + (i % 3) * 2.1f + (i % 2) * PI) * FMath::Min(1.f, Speed / 200.f);
			Limbs[i]->SetRelativeRotation(FRotator(0.f, 26.f * Step, Out * FMath::Lerp(84.f, 46.f - 10.f * Step, Rise)));
			Knees[i]->SetRelativeRotation(FRotator(0.f, 0.f, Out * FMath::Lerp(25.f, 116.f, Rise)));
		}
		if (Rise > 0.2f)
		{
			const FVector Face = GetActorLocation() + Ahead * 84.f + FVector(0.f, 0.f, 90.f);
			for (const float Offset : { -8.f, 1.f, 9.f })
			{
				Glow->DrawLine(Face + Side * Offset, Face + Side * (Offset + 2.f), FLinearColor(Rise, Rise, Rise), SDPG_World, 2.f, 0.f);
			}
		}
		return;
	}

	const float Swing = FMath::Min(26.f, Speed * 0.09f);
	for (int32 i = 0; i < Limbs.Num(); ++i)
	{
		const float Offset = (i == 0 || i == 3) ? 0.f : PI;
		const float Lift = FMath::Max(0.f, FMath::Cos(Stride + Offset));
		Limbs[i]->SetRelativeRotation(FRotator(Swing * FMath::Sin(Stride + Offset) + Swing * 0.5f * Lift, 0.f, i % 2 == 0 ? 5.f : -5.f));
		Knees[i]->SetRelativeRotation(FRotator(-Swing * 1.5f * Lift, 0.f, 0.f));
	}
	Trunk->SetRelativeLocation(FVector(0.f, 0.f, 2.5f * FMath::Sin(Stride * 2.f) + 1.2f * FMath::Sin(Time * 0.9f)));
	Trunk->SetRelativeRotation(FRotator(-FMath::Min(9.f, Speed * 0.014f), State == EUnitState::Search ? 24.f * FMath::Sin(Time * 1.9f) : 0.f, 0.f));

	// One horizontal eye line. Its brightness is the only alert indicator.
	if (Kind == EUnitKind::Listener)
	{
		if (State == EUnitState::Chase)
		{
			const FVector Throat = GetActorLocation() + Ahead * 40.f + FVector(0.f, 0.f, 236.f);
			Glow->DrawLine(Throat - Side * 3.f, Throat + Side * 3.f, FLinearColor(0.7f, 0.7f, 0.7f), SDPG_World, 5.f, 0.f);
		}
		return;
	}
	const float Bright = State == EUnitState::Chase ? 1.f : 0.2f + 0.6f * Alert;
	const FVector Face = GetActorLocation() + Ahead * 27.f + FVector(0.f, 0.f, EyeHeight);
	Glow->DrawLine(Face - Side * 9.f, Face + Side * 9.f, FLinearColor(Bright, Bright, Bright), SDPG_World, 2.5f, 0.f);
}
