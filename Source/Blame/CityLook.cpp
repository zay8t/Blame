#include "CityLook.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	constexpr float ThighLength = 44.f;
	constexpr float ShinLength = 44.f;
	constexpr float FootHeight = 5.f;

	float Rad(float Degrees) { return Degrees * PI / 180.f; }
}

UStaticMesh* CityLook::Shape(EShape Kind)
{
	// These are also referenced by ACityGenerator, so they are always cooked.
	static const TCHAR* const Paths[] =
	{
		TEXT("/Engine/BasicShapes/Cube.Cube"),
		TEXT("/Engine/BasicShapes/Cylinder.Cylinder"),
		TEXT("/Engine/BasicShapes/Cone.Cone"),
		TEXT("/Engine/BasicShapes/Sphere.Sphere"),
	};
	return LoadObject<UStaticMesh>(nullptr, Paths[static_cast<int32>(Kind)]);
}

UMaterialInstanceDynamic* CityLook::Paint(UObject* Outer, ESurface Surface, const FLinearColor& Tint)
{
	static const TCHAR* const Paths[] =
	{
		TEXT("/Game/City/M_Concrete.M_Concrete"),
		TEXT("/Game/City/M_Metal.M_Metal"),
		TEXT("/Game/City/M_Cloth.M_Cloth"),
	};
	// Made by Tools/Unreal/make_materials.py. Without it the game still runs, in flat colours.
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, Paths[static_cast<int32>(Surface)], nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Base)
	{
		Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	UMaterialInstanceDynamic* Skin = UMaterialInstanceDynamic::Create(Base, Outer);
	Skin->SetVectorParameterValue(TEXT("Color"), Tint);
	return Skin;
}

USceneComponent* CityLook::AddJoint(AActor* Body, USceneComponent* Parent, const FVector& At)
{
	USceneComponent* Joint = NewObject<USceneComponent>(Body);
	Joint->SetMobility(EComponentMobility::Movable);
	Joint->SetupAttachment(Parent);
	Joint->SetRelativeLocation(At);
	Joint->RegisterComponent();
	return Joint;
}

UStaticMeshComponent* CityLook::AddShape(AActor* Body, USceneComponent* Parent, EShape Kind, const FVector& At, const FVector& Size, UMaterialInstanceDynamic* Skin, const FRotator& Turn)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Body);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetupAttachment(Parent);
	Part->SetStaticMesh(Shape(Kind));
	Part->SetMaterial(0, Skin);
	Part->SetCollisionProfileName(TEXT("NoCollision"));
	Part->SetRelativeLocation(At);
	Part->SetRelativeRotation(Turn);
	Part->SetRelativeScale3D(Size / 100.f);
	Part->RegisterComponent();
	return Part;
}

void FCityFigure::Build(AActor* Body, USceneComponent* Parent, const FFigureStyle& Style)
{
	using namespace CityLook;
	UMaterialInstanceDynamic* Cloth = Paint(Body, Style.bArmour ? ESurface::Metal : ESurface::Cloth, Style.Cloth);
	UMaterialInstanceDynamic* Skin = Paint(Body, ESurface::Cloth, Style.Skin);

	Root = AddJoint(Body, Parent, FVector::ZeroVector);
	Root->SetRelativeScale3D(FVector(Style.Scale));
	Pelvis = AddJoint(Body, Root, FVector(0.f, 0.f, ThighLength + ShinLength + FootHeight));
	Spine = AddJoint(Body, Pelvis, FVector(0.f, 0.f, 6.f));
	Head = AddJoint(Body, Spine, FVector(2.f, 0.f, 56.f));

	AddShape(Body, Pelvis, EShape::Sphere, FVector::ZeroVector, FVector(24.f, 33.f, 24.f), Cloth);
	AddShape(Body, Spine, EShape::Cylinder, FVector(0.f, 0.f, 16.f), FVector(20.f, 28.f, 34.f), Cloth);
	AddShape(Body, Spine, EShape::Sphere, FVector(0.f, 0.f, 36.f), FVector(27.f, 42.f, 36.f), Cloth);
	AddShape(Body, Spine, EShape::Cylinder, FVector(1.f, 0.f, 54.f), FVector(10.f, 10.f, 12.f), Skin);
	AddShape(Body, Head, EShape::Sphere, FVector(1.f, 0.f, 10.f), FVector(20.f, 17.f, 25.f), Skin);
	if (Style.bHood)
	{
		AddShape(Body, Head, EShape::Sphere, FVector(-4.f, 0.f, 11.f), FVector(25.f, 24.f, 31.f), Cloth);
		AddShape(Body, Spine, EShape::Cone, FVector(-2.f, 0.f, 49.f), FVector(38.f, 48.f, 22.f), Cloth);
	}
	if (Style.bPack)
	{
		AddShape(Body, Spine, EShape::Cube, FVector(-20.f, 0.f, 26.f), FVector(16.f, 30.f, 42.f), Cloth);
		AddShape(Body, Spine, EShape::Cylinder, FVector(-20.f, 0.f, 52.f), FVector(13.f, 13.f, 38.f), Cloth, FRotator(0.f, 0.f, 90.f));
	}
	if (Style.bArmour)
	{
		AddShape(Body, Spine, EShape::Cube, FVector(9.f, 0.f, 34.f), FVector(12.f, 34.f, 26.f), Cloth, FRotator(-10.f, 0.f, 0.f));
	}
	if (Style.bCoat)
	{
		CoatBack = AddJoint(Body, Pelvis, FVector(-6.f, 0.f, 4.f));
		AddShape(Body, CoatBack, EShape::Cube, FVector(-4.f, 0.f, -28.f), FVector(4.f, 34.f, 60.f), Cloth, FRotator(-6.f, 0.f, 0.f));
	}

	for (int32 i = 0; i < 2; ++i)
	{
		const float Side = i == 0 ? -1.f : 1.f;
		Shoulder[i] = AddJoint(Body, Spine, FVector(0.f, Side * 21.f, 44.f));
		AddShape(Body, Shoulder[i], EShape::Sphere, FVector::ZeroVector, Style.bArmour ? FVector(22.f, 20.f, 20.f) : FVector(14.f, 14.f, 14.f), Cloth);
		AddShape(Body, Shoulder[i], EShape::Cylinder, FVector(0.f, 0.f, -14.f), FVector(10.f, 10.f, 28.f), Cloth);
		Elbow[i] = AddJoint(Body, Shoulder[i], FVector(0.f, 0.f, -28.f));
		AddShape(Body, Elbow[i], EShape::Sphere, FVector::ZeroVector, FVector(10.f), Cloth);
		AddShape(Body, Elbow[i], EShape::Cylinder, FVector(0.f, 0.f, -12.f), FVector(8.f, 8.f, 24.f), Cloth);
		AddShape(Body, Elbow[i], EShape::Sphere, FVector(0.f, 0.f, -28.f), FVector(8.f, 7.f, 11.f), Skin);

		Hip[i] = AddJoint(Body, Pelvis, FVector(0.f, Side * 9.f, 0.f));
		AddShape(Body, Hip[i], EShape::Cylinder, FVector(0.f, 0.f, -ThighLength * 0.5f), FVector(15.f, 15.f, ThighLength), Cloth);
		Knee[i] = AddJoint(Body, Hip[i], FVector(0.f, 0.f, -ThighLength));
		AddShape(Body, Knee[i], EShape::Sphere, FVector::ZeroVector, FVector(14.f), Cloth);
		AddShape(Body, Knee[i], EShape::Cylinder, FVector(0.f, 0.f, -ShinLength * 0.5f), FVector(11.f, 11.f, ShinLength), Cloth);
		AddShape(Body, Knee[i], EShape::Cube, FVector(5.f, 0.f, -ShinLength), FVector(26.f, 10.f, 9.f), Cloth);
	}
}

void FCityFigure::Animate(float Speed, float Sneak, float Aim, float AimPitch, bool bInAir, float DeltaSeconds)
{
	if (!Root)
	{
		return;
	}
	Clock += DeltaSeconds;
	Pace = FMath::FInterpTo(Pace, Speed, DeltaSeconds, 9.f);
	SneakBlend = FMath::FInterpTo(SneakBlend, Sneak, DeltaSeconds, 9.f);
	AimBlend = FMath::FInterpTo(AimBlend, Aim, DeltaSeconds, 11.f);

	// Phase follows distance walked, so the feet do not slide much at any speed.
	const float Run = FMath::Clamp((Pace - 300.f) / 300.f, 0.f, 1.f);
	const float Move = FMath::Clamp(Pace / 120.f, 0.f, 1.f);
	const float Stride = FMath::Lerp(FMath::Lerp(135.f, 95.f, SneakBlend), 235.f, Run);
	Phase = FMath::Fmod(Phase + Pace * DeltaSeconds / Stride * 2.f * PI, 2.f * PI);

	const float Breath = FMath::Sin(Clock * 1.7f);
	const float LegSwing = FMath::Lerp(25.f, 46.f, Run) * Move;
	float Reach = 0.f;
	for (int32 i = 0; i < 2; ++i)
	{
		const float Side = i == 0 ? -1.f : 1.f;
		const float P = Phase + (i == 0 ? 0.f : PI);
		const float Lift = FMath::Max(0.f, FMath::Cos(P));
		float HipAngle = LegSwing * FMath::Sin(P) + 58.f * SneakBlend;
		float KneeAngle = -(6.f + Lift * FMath::Lerp(42.f, 88.f, Run) * Move + 98.f * SneakBlend);
		if (bInAir)
		{
			HipAngle = i == 0 ? 42.f : -8.f;
			KneeAngle = i == 0 ? -70.f : -35.f;
		}
		Hip[i]->SetRelativeRotation(FRotator(HipAngle, 0.f, 0.f));
		Knee[i]->SetRelativeRotation(FRotator(KneeAngle, 0.f, 0.f));
		Reach = FMath::Max(Reach, ThighLength * FMath::Cos(Rad(HipAngle)) + ShinLength * FMath::Cos(Rad(HipAngle + KneeAngle)));

		// Arms swing against the legs. The right arm carries the weapon and rises to aim.
		const float Swing = -LegSwing * 0.8f * FMath::Sin(P);
		const float Bend = 14.f + 62.f * Run + 25.f * SneakBlend;
		const float Raise = (i == 1 ? 1.f : 0.75f) * AimBlend;
		Shoulder[i]->SetRelativeRotation(FRotator(FMath::Lerp(Swing + 2.f * Breath, 78.f + AimPitch, Raise), FMath::Lerp(0.f, i == 0 ? 34.f : 0.f, AimBlend), -Side * 5.f));
		Elbow[i]->SetRelativeRotation(FRotator(FMath::Lerp(Bend, i == 1 ? 10.f : 28.f, Raise), 0.f, 0.f));
	}

	// The lowest foot sets the height of the hips.
	const float Lean = -(4.f * Move + 15.f * Run + 32.f * SneakBlend) * (1.f - 0.6f * AimBlend);
	Pelvis->SetRelativeLocation(FVector(-10.f * SneakBlend, 0.f, Reach + FootHeight));
	Pelvis->SetRelativeRotation(FRotator(0.f, 5.f * Move * FMath::Sin(Phase), 0.f));
	Spine->SetRelativeRotation(FRotator(Lean + 0.8f * Breath, -8.f * Move * FMath::Sin(Phase), 0.f));
	Head->SetRelativeRotation(FRotator(-Lean * 0.8f, 9.f * FMath::Sin(Clock * 0.37f) * (1.f - Move), 0.f));
	if (CoatBack)
	{
		CoatBack->SetRelativeRotation(FRotator(-(7.f * Move + 34.f * Run) + 4.f * FMath::Sin(Phase * 2.f) * Move - 30.f * SneakBlend, 0.f, 0.f));
	}
}

void FCityFigure::Sit(float DeltaSeconds)
{
	if (!Root)
	{
		return;
	}
	Clock += DeltaSeconds;
	const float Breath = FMath::Sin(Clock * 1.1f);
	Pelvis->SetRelativeLocation(FVector(0.f, 0.f, 13.f));
	Spine->SetRelativeRotation(FRotator(-20.f + 1.5f * Breath, 0.f, 0.f));
	Head->SetRelativeRotation(FRotator(-6.f + 2.f * Breath, 14.f * FMath::Sin(Clock * 0.23f), 0.f));
	for (int32 i = 0; i < 2; ++i)
	{
		const float Side = i == 0 ? -1.f : 1.f;
		Hip[i]->SetRelativeRotation(FRotator(128.f, Side * 12.f, 0.f));
		Knee[i]->SetRelativeRotation(FRotator(-112.f, 0.f, 0.f));
		Shoulder[i]->SetRelativeRotation(FRotator(62.f, -Side * 8.f, 0.f));
		Elbow[i]->SetRelativeRotation(FRotator(38.f, 0.f, 0.f));
	}
}

void FCityFigure::Fall()
{
	if (!Root)
	{
		return;
	}
	Pelvis->SetRelativeLocation(FVector(0.f, 0.f, 13.f));
	Pelvis->SetRelativeRotation(FRotator(-84.f, 20.f, 0.f));
	Head->SetRelativeRotation(FRotator(0.f, 40.f, 0.f));
	for (int32 i = 0; i < 2; ++i)
	{
		Hip[i]->SetRelativeRotation(FRotator(i == 0 ? 24.f : 4.f, 0.f, 0.f));
		Knee[i]->SetRelativeRotation(FRotator(i == 0 ? -46.f : -8.f, 0.f, 0.f));
		Shoulder[i]->SetRelativeRotation(FRotator(i == 0 ? 60.f : 12.f, 0.f, i == 0 ? 40.f : -25.f));
	}
}
