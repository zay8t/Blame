// Shapes, materials and the jointed figures used by every character.
#pragma once
#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

namespace CityLook
{
	enum class EShape : uint8 { Cube, Cylinder, Cone, Sphere };
	/** Which generated texture set to use. Falls back to a plain colour if it was not generated. */
	enum class ESurface : uint8 { Concrete, Metal, Cloth, Panel, Plate, Growth, Flake, Leaf, Smoke, Haze };
	/** True if this material was made. Smoke and Haze have no plain version, so check before adding them. */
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
};

/** A jointed body animated in code: idle, walk, run, sneak, aim, sit and fall. */
struct FCityFigure
{
	void Build(AActor* Body, USceneComponent* Parent, const FFigureStyle& Style);
	/** Speed in cm/s. Sneak and Aim run from 0 to 1. */
	void Animate(float Speed, float Sneak, float Aim, float AimPitch, bool bInAir, float DeltaSeconds);
	void Sit(float DeltaSeconds);
	void Fall();
	bool IsBuilt() const { return Root != nullptr; }

	// Joints. The actor that owns the body keeps them alive.
	USceneComponent* Root = nullptr;
	USceneComponent* Pelvis = nullptr;
	USceneComponent* Spine = nullptr;
	USceneComponent* Head = nullptr;
	USceneComponent* Shoulder[2] = { nullptr, nullptr };
	USceneComponent* Elbow[2] = { nullptr, nullptr };
	USceneComponent* Hip[2] = { nullptr, nullptr };
	USceneComponent* Knee[2] = { nullptr, nullptr };
	USceneComponent* CoatBack = nullptr;
	float Phase = 0.f;
	float Clock = 0.f;
	float Pace = 0.f;
	float SneakBlend = 0.f;
	float AimBlend = 0.f;
};
