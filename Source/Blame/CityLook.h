// Shapes, materials and the jointed figures used by every character.
#pragma once
#include "CoreMinimal.h"
#include "CityMoves.h"

class UMaterialInstanceDynamic;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

namespace CityLook
{
	enum class EShape : uint8 { Cube, Cylinder, Cone, Sphere };
	/** Which generated texture set to use. Falls back to a plain colour if it was not generated. */
	enum class ESurface : uint8 { Concrete, Metal, Cloth, Panel, Plate, Growth, Flake, Leaf, Smoke, Haze, Light };
	/** True if this material was made. Smoke, Haze and Light have no plain version, so check before adding them. */
	bool Has(ESurface Surface);

	UStaticMesh* Shape(EShape Kind);
	UMaterialInstanceDynamic* Paint(UObject* Outer, ESurface Surface, const FLinearColor& Tint);
	USceneComponent* AddJoint(AActor* Body, USceneComponent* Parent, const FVector& At);
	/** Adds a Blender part made by Tools/Blender/make_models.py. Returns null if it has not been imported. */
	UStaticMeshComponent* AddModel(AActor* Body, USceneComponent* Parent, const FString& Name, UMaterialInstanceDynamic* Skin);
	UStaticMesh* Model(const FString& Name);
	UStaticMeshComponent* AddShape(AActor* Body, USceneComponent* Parent, EShape Kind, const FVector& At, const FVector& Size, UMaterialInstanceDynamic* Skin, const FRotator& Turn = FRotator::ZeroRotator);
}

struct FFigureStyle
{
	/** A body from CityModels.h. The flags below only matter for the plain shapes used without models. */
	const TCHAR* Body = TEXT("survivor");
	FLinearColor Cloth = FLinearColor(0.02f, 0.021f, 0.023f);
	FLinearColor Skin = FLinearColor(0.2f, 0.2f, 0.2f);
	float Scale = 1.f;
	bool bCoat = true;
	bool bHood = true;
	bool bPack = false;
	bool bArmour = false;
	/** If set, the whole body wears only this. */
	UMaterialInstanceDynamic* Ghost = nullptr;
};

/** A jointed body animated in code: idle, walk, run, sneak, aim, sit and fall. */
struct FCityFigure
{
	/** One turn for every joint in CityMoves::EJoint, and the height of the hips. */
	struct FPose
	{
		FQuat Turns[CityMoves::JointCount];
		float Height = 93.f;
	};

	void Build(AActor* Body, USceneComponent* Parent, const FFigureStyle& Style);
	/** Speed in cm/s. Sneak and Aim run from 0 to 1. */
	void Animate(float Speed, float Sneak, float Aim, float AimPitch, bool bInAir, float DeltaSeconds);
	void Sit(float DeltaSeconds);
	/** Falls down and stays there. Call Lie every frame after it. */
	void Fall();
	void Lie(float DeltaSeconds);
	/** Plays a move once over whatever the body is doing. From and To run from 0 to 1 over the move. Moving cuts it short if bCancel is set. */
	void Play(CityMoves::EMove Move, float From = 0.f, float To = 1.f, float Speed = 1.f, bool bUpper = false, bool bCancel = false, float Quick = 0.16f);
	void Stop() { bActing = false; }
	bool IsBuilt() const { return Root != nullptr; }

	// Joints. The actor that owns the body keeps them alive.
	USceneComponent* Root = nullptr;
	USceneComponent* Pelvis = nullptr;
	USceneComponent* Spine = nullptr;
	USceneComponent* Head = nullptr;
	USceneComponent* Shoulder[2] = { nullptr, nullptr };
	USceneComponent* Elbow[2] = { nullptr, nullptr };
	USceneComponent* Wrist[2] = { nullptr, nullptr };
	USceneComponent* Hip[2] = { nullptr, nullptr };
	USceneComponent* Knee[2] = { nullptr, nullptr };
	USceneComponent* Ankle[2] = { nullptr, nullptr };
	USceneComponent* CoatBack = nullptr;
	/** 1 when something is hunting close by. Only shows while standing still. */
	float Scared = 0.f;
	float Clock = 0.f;

private:
	void Mix(CityMoves::EMove Move, float At, float Weight, bool bUpper = false);
	void TickAct(float DeltaSeconds);
	void Point(float Weight, float Pitch);
	void Settle(float DeltaSeconds, float Go, float Run);

	FPose Pose;
	float Scale = 1.f;
	float Phase = 0.f;
	float Pace = 0.f;
	float SneakBlend = 0.f;
	float AimBlend = 0.f;
	float AirBlend = 0.f;
	float FearBlend = 0.f;
	float Tail = 0.f;
	float Sway = 0.f;
	bool bStalks = false;

	// The move being played over the rest.
	bool bActing = false;
	bool bActUpper = false;
	bool bActStay = false;
	bool bActCancel = false;
	CityMoves::EMove Act = CityMoves::EMove::Idle;
	float ActAt = 0.f;
	float ActTo = 1.f;
	float ActSpeed = 1.f;
	float ActQuick = 0.16f;
	float ActWeight = 0.f;
};
