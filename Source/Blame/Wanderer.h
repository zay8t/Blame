// The player: moves, hides, scans, and carries the Gravitational Beam Emitter.
#pragma once
#include "CoreMinimal.h"
#include "CityLook.h"
#include "CityGameMode.h"
#include "GameFramework/Character.h"
#include "Wanderer.generated.h"

class ACityGameMode;
class UCameraComponent;
class ULineBatchComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USpringArmComponent;
class UStaticMeshComponent;

UCLASS()
class BLAME_API AWanderer : public ACharacter
{
	GENERATED_BODY()

public:
	AWanderer();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;

	/** Moves the player to a checkpoint with a full weapon. */
	void Revive(const FVector& At, float Yaw);
	bool IsHunted() const;
	/** A move of the whole body that ends as soon as the player does something else. */
	void Gesture(CityMoves::EMove Move, float From, float To, float Speed, float Quick);
	/** The throwing arm. The legs carry on. */
	void PlayThrow(float From, float To, float Speed);
	void Refill();
	/** One more shot, from a charge cell. */
	bool NeedsCharge() const;
	void AddCharge();
	bool IsSneaking() const { return bSneaking; }
	bool IsOnGround() const;
	FVector GetCameraSpot() const;
	/** Where the feet are, for whoever follows the player. */
	FVector GetFeet() const;
	void SetLook(int32 Sensitivity, bool bInvert);
	bool IsMapHeld() const { return bMapHeld; }
	bool IsBlackedOut() const { return BlackoutTime > 0.f; }

	UPROPERTY(EditAnywhere, Category = "Movement") float WalkSpeed = 300.f;
	UPROPERTY(EditAnywhere, Category = "Movement") float SprintSpeed = 600.f;
	UPROPERTY(EditAnywhere, Category = "Movement") float SneakSpeed = 160.f;
	UPROPERTY(EditAnywhere, Category = "Bolt") float ThrowSpeed = 1050.f;
	UPROPERTY(EditAnywhere, Category = "Bolt") float ThrowNoise = 1500.f;
	UPROPERTY(EditAnywhere, Category = "Bolt") float ThrowSeconds = 4.f;      // between throws
	UPROPERTY(EditAnywhere, Category = "Bolt") int32 FlaskCount = 2;          // ash flasks after each rest
	UPROPERTY(EditAnywhere, Category = "GBE") float ChargeSeconds = 1.4f;
	UPROPERTY(EditAnywhere, Category = "GBE") float BeamLength = 9000.f;
	UPROPERTY(EditAnywhere, Category = "GBE") float StrainPerShot = 0.6f;
	UPROPERTY(EditAnywhere, Category = "GBE") float StrainRecovery = 0.01f;
	UPROPERTY(EditAnywhere, Category = "GBE") float BlackoutSeconds = 5.f;

private:
	void MoveForward(float Value);
	void MoveRight(float Value);
	void Turn(float Value);
	void LookUp(float Value);
	void TurnRate(float Value);
	void LookUpRate(float Value);
	void StartHop();
	void StartSprint();
	void StopSprint();
	void ToggleSneak();
	void StartFire();
	void StopFire();
	void Scan();
	void Throw();
	void ThrowAsh();
	void Launch(bool bWithAsh);
	void TickBolt(float DeltaSeconds);
	void Rest();
	void ShowMap();
	void HideMap();
	void PauseGame();
	void MenuUp();
	void MenuDown();
	void MenuLeft();
	void MenuRight();
	void MenuAccept();

	bool CanAct() const;
	/** Seconds to charge a shot, with what the player carries. */
	float GetChargeSeconds() const;
	/** How far the feet are heard, compared with bare boots. */
	float GetStepNoise() const;
	void Shoot();
	void TickSteps(float DeltaSeconds);
	void TickWeapon(float DeltaSeconds);
	float Warmth = 0.f;        // how hot the emitter still is, 0 to 1
	void DrawGlow(float DeltaSeconds);

	UPROPERTY() TObjectPtr<USceneComponent> BodyRoot;
	UPROPERTY() TObjectPtr<USpringArmComponent> Boom;
	UPROPERTY() TObjectPtr<UCameraComponent> Eye;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Weapon;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> HotAir;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HotAirSkin;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Bolt;
	UPROPERTY() TObjectPtr<ULineBatchComponent> Glow;
	UPROPERTY() TObjectPtr<UPointLightComponent> MuzzleLight;
	UPROPERTY() TObjectPtr<ACityGameMode> Mode;

	FCityFigure Figure;
	ECityPhase LastPhase = ECityPhase::Title;
	int32 Charges = 3;
	float ChargeTime = 0.f;
	float Strain = 0.f;
	float BlackoutTime = 0.f;
	float TrickleTime = 0.f;
	float StepDistance = 0.f;
	float ScanCooldown = 0.f;
	float ThrowCooldown = 0.f;
	FVector BoltAt = FVector::ZeroVector;
	FVector BoltSpeed = FVector::ZeroVector;
	bool bBoltFlying = false;
	bool bAshFlying = false;   // the thing in the air is a flask, not a bolt
	int32 Flasks = 2;
	float BeamLife = 0.f;
	float LookSpeed = 1.f;
	float LookPitch = 1.f;
	float CameraLift = 0.f;
	bool IsOverCover() const;
	FVector BeamStart = FVector::ZeroVector;
	FVector BeamEnd = FVector::ZeroVector;
	bool bSneaking = false;
	bool bSprinting = false;
	bool bFireHeld = false;
	bool bMapHeld = false;
};
