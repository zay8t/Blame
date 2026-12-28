#include "Wanderer.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Camera/CameraComponent.h"
#include "CityAudio.h"
#include "CityGameMode.h"
#include "CityGenerator.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SafeguardUnit.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float StandHalfHeight = 90.f;
	constexpr float SneakHalfHeight = 50.f;
	constexpr float BeamSeconds = 0.9f;
	constexpr float FallDeathZ = -1200.f;
}

AWanderer::AWanderer()
{
	PrimaryActorTick.bCanEverTick = true;
	SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	bUseControllerRotationYaw = false;
	GetCapsuleComponent()->InitCapsuleSize(34.f, StandHalfHeight);

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->GetNavAgentPropertiesRef().bCanCrouch = true;
	Move->SetCrouchedHalfHeight(SneakHalfHeight);
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 520.f, 0.f);
	Move->JumpZVelocity = 520.f;
	Move->AirControl = 0.3f;
	Move->MaxAcceleration = 1500.f;
	Move->BrakingDecelerationWalking = 1700.f;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	// The jointed body is built in BeginPlay, with its feet at zero.
	BodyRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	BodyRoot->SetupAttachment(RootComponent);
	BodyRoot->SetRelativeLocation(FVector(0.f, 0.f, -StandHalfHeight));
	Weapon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Emitter"));
	Weapon->SetupAttachment(BodyRoot);
	Weapon->SetStaticMesh(Cube.Object);
	Weapon->SetRelativeScale3D(FVector(0.44f, 0.06f, 0.11f));
	Weapon->SetCollisionProfileName(TEXT("NoCollision"));

	Boom = CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
	Boom->SetupAttachment(RootComponent);
	Boom->SetRelativeLocation(FVector(0.f, 0.f, 60.f));
	Boom->TargetArmLength = 430.f;
	Boom->SocketOffset = FVector(0.f, 55.f, 25.f);
	Boom->bUsePawnControlRotation = true;
	Boom->bEnableCameraLag = true;
	Boom->CameraLagSpeed = 9.f;

	Eye = CreateDefaultSubobject<UCameraComponent>(TEXT("Eye"));
	Eye->SetupAttachment(Boom, USpringArmComponent::SocketName);
	Eye->SetFieldOfView(84.f);

	Glow = CreateDefaultSubobject<ULineBatchComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);

	MuzzleLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleLight"));
	MuzzleLight->SetupAttachment(BodyRoot);
	MuzzleLight->SetRelativeLocation(FVector(70.f, 30.f, 130.f));
	MuzzleLight->SetIntensityUnits(ELightUnits::Unitless);
	MuzzleLight->SetIntensity(0.f);
	MuzzleLight->SetAttenuationRadius(5000.f);
	MuzzleLight->SetCastShadows(false);
}

void AWanderer::BeginPlay()
{
	Super::BeginPlay();
	Mode = GetWorld()->GetAuthGameMode<ACityGameMode>();
	FFigureStyle Style;
	Style.Cloth = FLinearColor(0.014f, 0.015f, 0.017f);
	Style.Body = TEXT("wanderer");
	Style.bPack = true;
	Figure.Build(this, BodyRoot, Style);
	if (UStaticMesh* Emitter = CityLook::Model(TEXT("emitter")))
	{
		Weapon->SetStaticMesh(Emitter);
		Weapon->SetRelativeScale3D(FVector::OneVector);
	}
	Bolt = CityLook::AddShape(this, BodyRoot, CityLook::EShape::Cylinder, FVector::ZeroVector, FVector(5.f, 5.f, 13.f), CityLook::Paint(this, CityLook::ESurface::Flake, FLinearColor(0.3f, 0.31f, 0.32f)));
	Bolt->SetVisibility(false);
	Weapon->SetMaterial(0, CityLook::Paint(this, CityLook::ESurface::Flake, FLinearColor(0.03f, 0.031f, 0.034f)));
	if (CityLook::Has(CityLook::ESurface::Haze))
	{
		// Air that shimmers around the emitter while it is hot.
		HotAirSkin = CityLook::Paint(this, CityLook::ESurface::Haze, FLinearColor::White);
		HotAir = CityLook::AddShape(this, BodyRoot, CityLook::EShape::Sphere, FVector::ZeroVector, FVector(110.f, 110.f, 130.f), HotAirSkin);
		HotAir->SetCastShadow(false);
		HotAir->SetVisibility(false);
	}
	Refill();
}

// ---------------------------------------------------------------- input

void AWanderer::SetupPlayerInputComponent(UInputComponent* Input)
{
	Super::SetupPlayerInputComponent(Input);
	Input->BindAxis(TEXT("MoveForward"), this, &AWanderer::MoveForward);
	Input->BindAxis(TEXT("MoveRight"), this, &AWanderer::MoveRight);
	Input->BindAxis(TEXT("Turn"), this, &AWanderer::Turn);
	Input->BindAxis(TEXT("LookUp"), this, &AWanderer::LookUp);
	Input->BindAxis(TEXT("TurnRate"), this, &AWanderer::TurnRate);
	Input->BindAxis(TEXT("LookUpRate"), this, &AWanderer::LookUpRate);
	Input->BindAction(TEXT("Jump"), IE_Pressed, this, &AWanderer::StartHop);
	Input->BindAction(TEXT("Sprint"), IE_Pressed, this, &AWanderer::StartSprint);
	Input->BindAction(TEXT("Sprint"), IE_Released, this, &AWanderer::StopSprint);
	Input->BindAction(TEXT("Sneak"), IE_Pressed, this, &AWanderer::ToggleSneak);
	Input->BindAction(TEXT("Fire"), IE_Pressed, this, &AWanderer::StartFire);
	Input->BindAction(TEXT("Fire"), IE_Released, this, &AWanderer::StopFire);
	Input->BindAction(TEXT("Scan"), IE_Pressed, this, &AWanderer::Scan);
	Input->BindAction(TEXT("Throw"), IE_Pressed, this, &AWanderer::Throw);
	Input->BindAction(TEXT("Ash"), IE_Pressed, this, &AWanderer::ThrowAsh);
	Input->BindAction(TEXT("Rest"), IE_Pressed, this, &AWanderer::Rest);
	Input->BindAction(TEXT("ShowMap"), IE_Pressed, this, &AWanderer::ShowMap);
	Input->BindAction(TEXT("ShowMap"), IE_Released, this, &AWanderer::HideMap);

	// Menus must keep working while the game is paused.
	Input->BindAction(TEXT("PauseGame"), IE_Pressed, this, &AWanderer::PauseGame).bExecuteWhenPaused = true;
	Input->BindAction(TEXT("MenuUp"), IE_Pressed, this, &AWanderer::MenuUp).bExecuteWhenPaused = true;
	Input->BindAction(TEXT("MenuDown"), IE_Pressed, this, &AWanderer::MenuDown).bExecuteWhenPaused = true;
	Input->BindAction(TEXT("MenuLeft"), IE_Pressed, this, &AWanderer::MenuLeft).bExecuteWhenPaused = true;
	Input->BindAction(TEXT("MenuRight"), IE_Pressed, this, &AWanderer::MenuRight).bExecuteWhenPaused = true;
	Input->BindAction(TEXT("MenuAccept"), IE_Pressed, this, &AWanderer::MenuAccept).bExecuteWhenPaused = true;
}

bool AWanderer::CanAct() const
{
	return Mode && Mode->IsPlaying() && BlackoutTime <= 0.f;
}

void AWanderer::MoveForward(float Value)
{
	if (Value != 0.f && CanAct())
	{
		AddMovementInput(FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector(), Value);
	}
}

void AWanderer::MoveRight(float Value)
{
	if (Value != 0.f && CanAct())
	{
		AddMovementInput(FRotationMatrix(FRotator(0.f, GetControlRotation().Yaw, 0.f)).GetUnitAxis(EAxis::Y), Value);
	}
}

void AWanderer::Turn(float Value)
{
	if (CanAct())
	{
		AddControllerYawInput(Value * LookSpeed);
	}
}

// A thumbstick is held, not moved, so its turn must follow the clock and not the frame rate.
void AWanderer::TurnRate(float Value)
{
	Turn(Value * FMath::Abs(Value) * 60.f * GetWorld()->GetDeltaSeconds());
}

void AWanderer::LookUpRate(float Value)
{
	LookUp(Value * FMath::Abs(Value) * 40.f * GetWorld()->GetDeltaSeconds());
}

void AWanderer::LookUp(float Value)
{
	if (CanAct())
	{
		AddControllerPitchInput(Value * LookSpeed * LookPitch);
	}
}

void AWanderer::SetLook(int32 Sensitivity, bool bInvert)
{
	LookSpeed = 0.2f + 0.16f * Sensitivity;   // 5 gives 1.0
	LookPitch = bInvert ? -1.f : 1.f;
}

FVector AWanderer::GetCameraSpot() const
{
	return Eye->GetComponentLocation();
}

bool AWanderer::IsOnGround() const
{
	return GetCharacterMovement()->IsMovingOnGround();
}

FVector AWanderer::GetFeet() const
{
	return GetActorLocation() - FVector(0.f, 0.f, bSneaking ? SneakHalfHeight : StandHalfHeight);
}

void AWanderer::StartHop()
{
	if (CanAct())
	{
		UnCrouch();
		Jump();
	}
}

void AWanderer::StartSprint()
{
	bSprinting = true;
	UnCrouch();
}

void AWanderer::StopSprint() { bSprinting = false; }

void AWanderer::ToggleSneak()
{
	if (bSneaking)
	{
		UnCrouch();
	}
	else if (CanAct())
	{
		Crouch();
	}
}

void AWanderer::StartFire()
{
	if (Mode && (Mode->GetPhase() == ECityPhase::Scene || Mode->GetPhase() == ECityPhase::Film))
	{
		Mode->SkipScene();
	}
	else if (CanAct() && Charges > 0 && BeamLife <= 0.f)
	{
		bFireHeld = true;
		ChargeTime = 0.f;
		CityAudio::PlayAt(GetWorld(), ECitySound::BeamCharge, GetActorLocation(), 0.7f, 2500.f);
	}
}

void AWanderer::StopFire()
{
	bFireHeld = false;
	ChargeTime = 0.f;
}

void AWanderer::Scan()
{
	if (CanAct() && ScanCooldown <= 0.f)
	{
		ScanCooldown = 2.f;
		CityAudio::Play2D(GetWorld(), ECitySound::Scan, 0.4f);
		Mode->ScanFrom(GetActorLocation());
	}
}

void AWanderer::Throw()
{
	if (CanAct() && ThrowCooldown <= 0.f && !bFireHeld)
	{
		Launch(false);
		Mode->CountThrow();
	}
}

/** Ash hides whatever is behind it from eyes. Things that listen or feel the floor do not care. */
void AWanderer::ThrowAsh()
{
	if (CanAct() && Flasks > 0 && !bBoltFlying && ThrowCooldown <= ThrowSeconds - 0.6f && !bFireHeld)
	{
		const float Wait = FMath::Max(ThrowCooldown, 0.6f);
		Launch(true);
		ThrowCooldown = Wait;      // a flask does not use up the bolt
		--Flasks;
		Mode->CountAsh();
		Mode->Say(Flasks > 0 ? TEXT("One flask left.") : TEXT("That was the last flask."), 2.f);
	}
}

void AWanderer::Launch(bool bWithAsh)
{
	ThrowCooldown = ThrowSeconds;
	const FRotator Look(FMath::Clamp(static_cast<float>(FRotator::NormalizeAxis(GetControlRotation().Pitch)), -30.f, 50.f), GetControlRotation().Yaw, 0.f);
	BoltAt = GetFeet() + FVector(0.f, 0.f, bSneaking ? 95.f : 150.f);
	BoltSpeed = Look.Vector() * ThrowSpeed + FVector(0.f, 0.f, 300.f);
	bBoltFlying = true;
	bAshFlying = bWithAsh;
	Bolt->SetVisibility(true);
	PlayThrow(0.42f, 0.95f, 1.5f);
}

/** The bolt flies until it hits something. Everything near that place hears it. */
void AWanderer::Gesture(CityMoves::EMove Move, float From, float To, float Speed, float Quick)
{
	Figure.Play(Move, From, To, Speed, false, true, Quick);
}

void AWanderer::PlayThrow(float From, float To, float Speed)
{
	Figure.Play(CityMoves::EMove::Throw, From, To, Speed, true, false, 0.06f);
}

/** True while something is chasing the player close by. */
bool AWanderer::IsHunted() const
{
	for (TActorIterator<ASafeguardUnit> It(GetWorld()); It; ++It)
	{
		if (It->GetState() == EUnitState::Chase && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < 2600.f)
		{
			return true;
		}
	}
	return false;
}

void AWanderer::TickBolt(float DeltaSeconds)
{
	ThrowCooldown -= DeltaSeconds;
	if (!bBoltFlying)
	{
		return;
	}
	BoltSpeed.Z -= 980.f * DeltaSeconds;
	const FVector Next = BoltAt + BoltSpeed * DeltaSeconds;
	FHitResult Hit;
	FCollisionQueryParams Query(FName(TEXT("Bolt")), false, this);
	FVector Head = FVector::ZeroVector;
	if (!bAshFlying && Mode->GetCity()->BreakLamp(BoltAt, Next, Head))
	{
		bBoltFlying = false;
		Bolt->SetVisibility(false);
		CityAudio::PlayAt(GetWorld(), ECitySound::Bolt, Head, 1.f, 4000.f);
		Mode->ReportNoise(Head, ThrowNoise);
		Mode->LampOut();
	}
	else if (GetWorld()->LineTraceSingleByChannel(Hit, BoltAt, Next, ECC_Visibility, Query))
	{
		bBoltFlying = false;
		Bolt->SetVisibility(false);
		Mode->GetCity()->BurstDebris(BoltAt, 3, 140.f);
		if (bAshFlying)
		{
			CityAudio::PlayAt(GetWorld(), ECitySound::Steam, BoltAt, 0.6f, 3000.f);
			Mode->GetCity()->AddAsh(BoltAt);
			Mode->ReportNoise(BoltAt, 600.f);
		}
		else
		{
			CityAudio::PlayAt(GetWorld(), ECitySound::Bolt, BoltAt, 0.9f, 4000.f);
			Mode->ReportNoise(BoltAt, ThrowNoise);
		}
	}
	else if (Next.Z < -3000.f)
	{
		bBoltFlying = false;      // it fell where nothing can hear it
		Bolt->SetVisibility(false);
	}
	BoltAt = Next;
	Bolt->SetWorldLocationAndRotation(BoltAt, FRotator(Next.X * 2.f, 0.f, Next.Z * 3.f));
}

void AWanderer::Rest()
{
	if (CanAct())
	{
		Mode->TryRest();
	}
}

void AWanderer::ShowMap() { bMapHeld = true; }
void AWanderer::HideMap() { bMapHeld = false; }

void AWanderer::PauseGame() { if (Mode) { Mode->TogglePause(); } }
void AWanderer::MenuUp() { if (Mode) { Mode->MenuMove(-1); } }
void AWanderer::MenuDown() { if (Mode) { Mode->MenuMove(1); } }
void AWanderer::MenuLeft() { if (Mode) { Mode->MenuAdjust(-1); } }
void AWanderer::MenuRight() { if (Mode) { Mode->MenuAdjust(1); } }
void AWanderer::MenuAccept() { if (Mode) { Mode->MenuAccept(); } }

// ---------------------------------------------------------------- body

void AWanderer::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	bSneaking = true;
	BodyRoot->SetRelativeLocation(FVector(0.f, 0.f, -SneakHalfHeight));
}

void AWanderer::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	bSneaking = false;
	BodyRoot->SetRelativeLocation(FVector(0.f, 0.f, -StandHalfHeight));
}

void AWanderer::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (Mode && Mode->IsPlaying())
	{
		CityAudio::PlayAt(GetWorld(), ECitySound::Step, GetActorLocation(), 0.8f, 1800.f);
		Mode->ReportNoise(GetActorLocation(), 1000.f * GetStepNoise());
	}
}

float AWanderer::GetChargeSeconds() const
{
	return ChargeSeconds * (Mode && Mode->CountFind(EFind::Coil) > 0 ? 0.75f : 1.f);
}

float AWanderer::GetStepNoise() const
{
	return Mode ? FMath::Pow(0.75f, static_cast<float>(Mode->CountFind(EFind::Boots))) : 1.f;
}

bool AWanderer::NeedsCharge() const
{
	return Mode && Charges < Mode->GetLevel().Charges;
}

void AWanderer::AddCharge()
{
	++Charges;
	TrickleTime = 0.f;
}

void AWanderer::Refill()
{
	Charges = Mode ? Mode->GetLevel().Charges : 3;
	Flasks = FlaskCount + (Mode ? Mode->CountFind(EFind::Satchel) : 0);
	Strain = 0.f;
	TrickleTime = 0.f;
}

void AWanderer::Revive(const FVector& At, float Yaw)
{
	Refill();
	StopFire();
	bMapHeld = false;
	BlackoutTime = 0.f;
	BeamLife = 0.f;
	ThrowCooldown = 0.f;
	bBoltFlying = false;
	Bolt->SetVisibility(false);
	UnCrouch();
	GetCharacterMovement()->StopMovementImmediately();
	SetActorLocationAndRotation(At + FVector(0.f, 0.f, StandHalfHeight + 6.f), FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	if (Controller)
	{
		Controller->SetControlRotation(FRotator(-6.f, Yaw, 0.f));
	}
}

void AWanderer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Mode)
	{
		return;
	}
	ScanCooldown -= DeltaSeconds;
	const bool bCharging = bFireHeld && CanAct();
	UCharacterMovementComponent* Move = GetCharacterMovement();
	ACityGenerator* City = Mode->GetCity();
	const float Flood = City ? City->GetFlood(GetFeet()) : 0.f;
	const float Drag = FMath::Lerp(1.f, 0.6f, Flood);
	Move->MaxWalkSpeed = Drag * (bCharging ? 120.f : (bSprinting ? SprintSpeed * (Mode->CountFind(EFind::Braces) > 0 ? 1.12f : 1.f) : WalkSpeed));
	Move->MaxWalkSpeedCrouched = bCharging ? 80.f : SneakSpeed;
	if (City && Mode->IsPlaying())
	{
		const FVector Gust = City->GetGust(GetActorLocation(), bSneaking);
		if (!Gust.IsNearlyZero())
		{
			AddActorWorldOffset(Gust * DeltaSeconds, true);
		}
	}

	TickBolt(DeltaSeconds);
	TickWeapon(DeltaSeconds);
	TickSteps(DeltaSeconds);

	// Pose the body, then put the weapon in the right hand.
	const float Aim = bCharging || BeamLife > 0.f ? 1.f : 0.f;
	const float AimPitch = FRotator::NormalizeAxis(GetControlRotation().Pitch);
	const ECityPhase Now = Mode->GetPhase();
	if (Now != LastPhase)
	{
		if (Now == ECityPhase::Lost)
		{
			Figure.Stop();
		}
		else if (Mode->IsScene(CityActs::EScene::Intro))
		{
			Gesture(CityMoves::EMove::Look, 0.f, 1.f, 0.8f, 0.4f);      // wakes, and looks around
		}
		LastPhase = Now;
	}
	Figure.Scared = Mode->IsScene(CityActs::EScene::Reveal) || (Mode->IsPlaying() && IsHunted()) ? 1.f : 0.f;
	if (Now == ECityPhase::Lost && !Mode->IsLostToFall())
	{
		Figure.Lie(DeltaSeconds);
	}
	else
	{
		Figure.Animate(GetVelocity().Size2D(), bSneaking ? 1.f : 0.f, Aim, AimPitch, !IsOnGround(), DeltaSeconds);
	}
	if (Figure.Elbow[1])
	{
		const FTransform Hand = Figure.Elbow[1]->GetComponentTransform();
		const FVector Grip = Hand.TransformPosition(FVector(0.f, 0.f, -34.f));
		const FVector Forearm = Hand.TransformVectorNoScale(FVector(0.f, 0.f, -1.f));
		const FVector Forward = Aim > 0.f ? GetControlRotation().Vector() : FMath::Lerp(Forearm, GetActorForwardVector(), 0.35f).GetSafeNormal();
		Weapon->SetWorldLocationAndRotation(Grip + Forward * 14.f, Forward.Rotation());
	}
	DrawGlow(DeltaSeconds);

	Boom->TargetArmLength = FMath::FInterpTo(Boom->TargetArmLength, bCharging ? 230.f : 430.f, DeltaSeconds, 5.f);
	CameraLift = FMath::FInterpTo(CameraLift, IsOverCover() ? 130.f : 0.f, DeltaSeconds, 6.f);
	Boom->SocketOffset = FVector(0.f, 55.f, 25.f + CameraLift);
	const float Shake = 7.f * Mode->GetTremor() + 22.f * FMath::Max(0.f, BeamLife);
	Eye->SetRelativeLocation(FMath::VRand() * FMath::FRand() * Shake);

	if (GetActorLocation().Z < FallDeathZ)
	{
		Mode->PlayerCaught(ELoss::Fell);
	}
}

/** Low cover between the camera and a standing player would hide them, so the camera rises to look over it. */
bool AWanderer::IsOverCover() const
{
	const ACityGenerator* City = Mode ? Mode->GetCity() : nullptr;
	if (!City || bSneaking)
	{
		return false;
	}
	const FVector Back = GetControlRotation().Vector() * -1.f;
	for (float Along = 80.f; Along <= Boom->TargetArmLength; Along += 70.f)
	{
		const FCityCell* Cell = City->Find(City->WorldToCell(GetActorLocation() + Back * Along));
		if (Cell && Cell->bCover)
		{
			return true;
		}
	}
	return false;
}

void AWanderer::TickSteps(float DeltaSeconds)
{
	const float Speed = GetVelocity().Size2D();
	if (!GetCharacterMovement()->IsMovingOnGround() || Speed < 20.f || !Mode->IsPlaying())
	{
		return;
	}
	StepDistance += Speed * DeltaSeconds;
	const bool bRunning = Speed > 400.f;
	if (StepDistance > (bSneaking ? 95.f : (bRunning ? 190.f : 135.f)))
	{
		StepDistance = 0.f;
		// What the player hears and what the Safeguard hear come from the same step.
		CityAudio::PlayAt(GetWorld(), ECitySound::Step, GetActorLocation(), bSneaking ? 0.07f : (bRunning ? 0.55f : 0.22f), 1500.f);
		Mode->GetCity()->Splash(GetActorLocation(), bSneaking ? 0.3f : (bRunning ? 1.f : 0.6f));
		const float Flood = Mode->GetCity()->GetFlood(GetFeet());
		Mode->ReportNoise(GetActorLocation(), GetStepNoise() * (bSneaking ? 120.f : (bRunning ? 1500.f : 550.f) * FMath::Lerp(1.f, 1.6f, Flood)));
	}
}

// ---------------------------------------------------------------- GBE

void AWanderer::TickWeapon(float DeltaSeconds)
{
	Strain = FMath::Max(0.f, Strain - StrainRecovery * DeltaSeconds);
	if (BlackoutTime > 0.f)
	{
		BlackoutTime -= DeltaSeconds;
	}
	if (Charges == 0 && Mode->IsPlaying())
	{
		TrickleTime += DeltaSeconds;
		if (TrickleTime >= Mode->GetLevel().TrickleSeconds)
		{
			TrickleTime = 0.f;
			Charges = 1;
		}
	}
	if (bFireHeld && CanAct())
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, GetControlRotation().Yaw, 0.f), DeltaSeconds, 12.f));
		ChargeTime += DeltaSeconds;
		if (ChargeTime >= GetChargeSeconds())
		{
			Shoot();
		}
	}
}

void AWanderer::Shoot()
{
	StopFire();
	--Charges;
	Mode->CountShot();
	TrickleTime = 0.f;

	// Aim at whatever the camera looks at.
	const FVector From = Eye->GetComponentLocation();
	FVector Aim = From + Eye->GetForwardVector() * BeamLength;
	FHitResult Hit;
	FCollisionQueryParams Query(FName(TEXT("BeamAim")), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, From, Aim, ECC_Visibility, Query))
	{
		Aim = Hit.ImpactPoint;
	}
	BeamStart = Weapon->GetComponentLocation();
	FVector Direction = (Aim - BeamStart).GetSafeNormal();
	if (FVector::DotProduct(Direction, Eye->GetForwardVector()) < 0.3f)
	{
		Direction = Eye->GetForwardVector();
	}
	BeamEnd = Mode->FireBeam(BeamStart, Direction, BeamLength);
	BeamLife = BeamSeconds;
	LaunchCharacter(FVector(-Direction.X, -Direction.Y, 0.f) * 280.f, true, false);

	Strain += StrainPerShot * (Mode->CountFind(EFind::Sink) > 0 ? 0.6f : 1.f);
	if (Strain >= 1.f)
	{
		Strain = 0.4f;
		BlackoutTime = BlackoutSeconds;
		Mode->Say(TEXT("..."), BlackoutSeconds);
	}
}

void AWanderer::DrawGlow(float DeltaSeconds)
{
	Glow->Flush();
	const FVector Ahead = Weapon->GetForwardVector();
	const FVector Up = Weapon->GetUpVector();
	const FVector Side = Weapon->GetRightVector() * 4.f;
	const float Heat = FMath::Clamp(ChargeTime / GetChargeSeconds(), 0.f, 1.f);

	// Remaining charges are bars of light on the weapon. There is no HUD counter.
	for (int32 i = 0; i < Charges; ++i)
	{
		const FVector At = Weapon->GetComponentLocation() + Ahead * (11.f - 5.4f * i) + Up * 14.9f;
		const float Bright = 0.5f + 0.5f * Heat;
		Glow->DrawLine(At - Side, At + Side, FLinearColor(Bright, Bright, Bright), SDPG_World, 1.6f, 0.f);
	}

	Warmth = BeamLife > 0.f ? 1.f : FMath::Max(Heat, Warmth - DeltaSeconds * 0.35f);
	if (HotAir)
	{
		HotAir->SetVisibility(Warmth > 0.02f);
		HotAir->SetWorldLocation(Weapon->GetComponentLocation() + FVector(0.f, 0.f, 24.f));
		HotAirSkin->SetScalarParameterValue(TEXT("Strength"), Warmth);
	}

	float Light = 60000.f * Heat * Heat;
	if (BeamLife > 0.f)
	{
		BeamLife -= DeltaSeconds;
		const float Fade = FMath::Clamp(BeamLife / BeamSeconds, 0.f, 1.f);
		Light = 6000000.f * Fade * Fade;
		Glow->DrawLine(BeamStart, BeamEnd, FLinearColor(Fade, Fade, Fade), SDPG_World, 26.f * Fade, 0.f);
		for (int32 i = 0; i < 5; ++i)
		{
			const FVector Off = FMath::VRand() * 24.f;
			Glow->DrawLine(BeamStart + Off * 0.3f, BeamEnd + Off, FLinearColor(Fade, Fade, Fade) * 0.7f, SDPG_World, 3.f * Fade, 0.f);
		}
	}
	MuzzleLight->SetIntensity(Light);
}
