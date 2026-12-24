#include "Wanderer.h"
#include "CityAudio.h"
#include "CityGameMode.h"
#include "CityGenerator.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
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
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	// Placeholder silhouette with its feet at zero. Replace with a Blender model.
	BodyRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	BodyRoot->SetupAttachment(RootComponent);
	BodyRoot->SetRelativeLocation(FVector(0.f, 0.f, -StandHalfHeight));
	AddPart(TEXT("LegL"), Cylinder.Object, FVector(0.f, -10.f, 40.f), FVector(13.f, 13.f, 80.f));
	AddPart(TEXT("LegR"), Cylinder.Object, FVector(0.f, 10.f, 40.f), FVector(13.f, 13.f, 80.f));
	AddPart(TEXT("Coat"), Cone.Object, FVector(0.f, 0.f, 95.f), FVector(52.f, 58.f, 130.f));
	AddPart(TEXT("Chest"), Cube.Object, FVector(0.f, 0.f, 125.f), FVector(22.f, 40.f, 44.f));
	AddPart(TEXT("Head"), Sphere.Object, FVector(2.f, 0.f, 165.f), FVector(21.f, 19.f, 25.f));
	AddPart(TEXT("Arm"), Cylinder.Object, FVector(4.f, -24.f, 112.f), FVector(9.f, 9.f, 62.f));
	Weapon = AddPart(TEXT("Emitter"), Cube.Object, FVector(26.f, 25.f, 122.f), FVector(44.f, 6.f, 11.f));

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

UStaticMeshComponent* AWanderer::AddPart(const TCHAR* PartName, UStaticMesh* Shape, const FVector& At, const FVector& Size)
{
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(PartName);
	Part->SetupAttachment(BodyRoot);
	Part->SetStaticMesh(Shape);
	Part->SetRelativeLocation(At);
	Part->SetRelativeScale3D(Size / 100.f);
	Part->SetCollisionProfileName(TEXT("NoCollision"));
	Parts.Add(Part);
	return Part;
}

void AWanderer::BeginPlay()
{
	Super::BeginPlay();
	Mode = GetWorld()->GetAuthGameMode<ACityGameMode>();
	for (UStaticMeshComponent* Part : Parts)
	{
		if (UMaterialInstanceDynamic* Skin = Part->CreateDynamicMaterialInstance(0))
		{
			Skin->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.012f, 0.013f, 0.015f));
		}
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
	Input->BindAction(TEXT("Jump"), IE_Pressed, this, &AWanderer::StartHop);
	Input->BindAction(TEXT("Sprint"), IE_Pressed, this, &AWanderer::StartSprint);
	Input->BindAction(TEXT("Sprint"), IE_Released, this, &AWanderer::StopSprint);
	Input->BindAction(TEXT("Sneak"), IE_Pressed, this, &AWanderer::ToggleSneak);
	Input->BindAction(TEXT("Fire"), IE_Pressed, this, &AWanderer::StartFire);
	Input->BindAction(TEXT("Fire"), IE_Released, this, &AWanderer::StopFire);
	Input->BindAction(TEXT("Scan"), IE_Pressed, this, &AWanderer::Scan);
	Input->BindAction(TEXT("Rest"), IE_Pressed, this, &AWanderer::Rest);
	Input->BindAction(TEXT("ShowMap"), IE_Pressed, this, &AWanderer::ShowMap);
	Input->BindAction(TEXT("ShowMap"), IE_Released, this, &AWanderer::HideMap);
	Input->BindAction(TEXT("Restart"), IE_Pressed, this, &AWanderer::RestartSlice);
}

bool AWanderer::CanAct() const
{
	return Mode && Mode->IsPlaying() && BlackoutTime <= 0.f;
}

void AWanderer::MoveForward(float Value)
{
	if (Value != 0.f && Mode)
	{
		Mode->DismissTitle();
		if (CanAct())
		{
			AddMovementInput(FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector(), Value);
		}
	}
}

void AWanderer::MoveRight(float Value)
{
	if (Value != 0.f && CanAct())
	{
		AddMovementInput(FRotationMatrix(FRotator(0.f, GetControlRotation().Yaw, 0.f)).GetUnitAxis(EAxis::Y), Value);
	}
}

void AWanderer::Turn(float Value) { AddControllerYawInput(Value); }
void AWanderer::LookUp(float Value) { AddControllerPitchInput(Value); }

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
	if (CanAct() && Charges > 0 && BeamLife <= 0.f)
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

void AWanderer::Rest()
{
	if (CanAct())
	{
		Mode->TryRest();
	}
}

void AWanderer::ShowMap() { bMapHeld = true; }
void AWanderer::HideMap() { bMapHeld = false; }

void AWanderer::RestartSlice()
{
	if (Mode)
	{
		Mode->RestartSlice();
	}
}

// ---------------------------------------------------------------- body

void AWanderer::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	bSneaking = true;
	BodyRoot->SetRelativeLocation(FVector(0.f, 0.f, -SneakHalfHeight));
	BodyRoot->SetRelativeScale3D(FVector(1.12f, 1.12f, 0.58f));
}

void AWanderer::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	bSneaking = false;
	BodyRoot->SetRelativeLocation(FVector(0.f, 0.f, -StandHalfHeight));
	BodyRoot->SetRelativeScale3D(FVector::OneVector);
}

void AWanderer::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (Mode && Mode->IsPlaying())
	{
		CityAudio::PlayAt(GetWorld(), ECitySound::Step, GetActorLocation(), 0.8f, 1800.f);
		Mode->ReportNoise(GetActorLocation(), 1000.f);
	}
}

void AWanderer::Refill()
{
	Charges = MaxCharges;
	Strain = 0.f;
	TrickleTime = 0.f;
}

void AWanderer::Revive(const FVector& At, float Yaw)
{
	Refill();
	StopFire();
	BlackoutTime = 0.f;
	BeamLife = 0.f;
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
	Move->MaxWalkSpeed = bCharging ? 120.f : (bSprinting ? SprintSpeed : WalkSpeed);
	Move->MaxWalkSpeedCrouched = bCharging ? 80.f : SneakSpeed;

	TickWeapon(DeltaSeconds);
	TickSteps(DeltaSeconds);
	DrawGlow(DeltaSeconds);

	Boom->TargetArmLength = FMath::FInterpTo(Boom->TargetArmLength, bCharging ? 230.f : 430.f, DeltaSeconds, 5.f);
	const float Shake = 7.f * Mode->GetTremor() + 22.f * FMath::Max(0.f, BeamLife);
	Eye->SetRelativeLocation(FMath::VRand() * FMath::FRand() * Shake);

	if (GetActorLocation().Z < FallDeathZ)
	{
		Mode->PlayerCaught(true);
	}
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
		Mode->ReportNoise(GetActorLocation(), bSneaking ? 120.f : (bRunning ? 1500.f : 550.f));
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
		if (TrickleTime >= TrickleSeconds)
		{
			TrickleTime = 0.f;
			Charges = 1;
		}
	}
	if (bFireHeld && CanAct())
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, GetControlRotation().Yaw, 0.f), DeltaSeconds, 12.f));
		ChargeTime += DeltaSeconds;
		if (ChargeTime >= ChargeSeconds)
		{
			Shoot();
		}
	}
}

void AWanderer::Shoot()
{
	StopFire();
	--Charges;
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

	Strain += StrainPerShot;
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
	const float Heat = FMath::Clamp(ChargeTime / ChargeSeconds, 0.f, 1.f);

	// Remaining charges are bars of light on the weapon. There is no HUD counter.
	for (int32 i = 0; i < Charges; ++i)
	{
		const FVector At = Weapon->GetComponentLocation() + Ahead * (-13.f + 11.f * i) + Up * 7.f;
		const float Bright = 0.5f + 0.5f * Heat;
		Glow->DrawLine(At - Side, At + Side, FLinearColor(Bright, Bright, Bright), SDPG_World, 1.6f, 0.f);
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
