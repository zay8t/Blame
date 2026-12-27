#include "CityLook.h"
#include "CityModels.h"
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
	constexpr float ShinLength = 41.f;      // to the ankle
	constexpr float FootHeight = 8.f;

	/** How much of an upper-body move each joint takes. Order of CityMoves::EJoint. */
	constexpr float UpperShare[CityMoves::JointCount] = { 0.f, 0.7f, 1.f, 1.f, 1.f, 1.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 0.f, 0.f, 0.f };

	/** Goes from A to B the short way. */
	FQuat Between(const FQuat& A, const FQuat& B, float Share)
	{
		const double Dot = A.X * B.X + A.Y * B.Y + A.Z * B.Z + A.W * B.W;
		const double Keep = 1.0 - Share;
		const double Take = Dot < 0.0 ? -Share : Share;
		FQuat Out(A.X * Keep + B.X * Take, A.Y * Keep + B.Y * Take, A.Z * Keep + B.Z * Take, A.W * Keep + B.W * Take);
		Out.Normalize();
		return Out;
	}

	FQuat MakeTurn(float Pitch, float Yaw = 0.f, float Roll = 0.f) { return FRotator(Pitch, Yaw, Roll).Quaternion(); }

	FQuat ReadTurn(const CityMoves::FMove& Move, int32 Frame, int32 Joint)
	{
		const int16* At = Move.Turns + (Frame * CityMoves::JointCount + Joint) * 4;
		return FQuat(At[0] / 10000.0, At[1] / 10000.0, At[2] / 10000.0, At[3] / 10000.0);
	}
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

namespace
{
	UMaterialInterface* LoadSurface(CityLook::ESurface Surface)
	{
		static const TCHAR* const Paths[] =
		{
			TEXT("/Game/City/M_Concrete.M_Concrete"),
			TEXT("/Game/City/M_Metal.M_Metal"),
			TEXT("/Game/City/M_Cloth.M_Cloth"),
			TEXT("/Game/City/M_Panel.M_Panel"),
			TEXT("/Game/City/M_Plate.M_Plate"),
			TEXT("/Game/City/M_Growth.M_Growth"),
			TEXT("/Game/City/M_Flake.M_Flake"),
			TEXT("/Game/City/M_Leaf.M_Leaf"),
			TEXT("/Game/City/M_Smoke.M_Smoke"),
			TEXT("/Game/City/M_Haze.M_Haze"),
			TEXT("/Game/City/M_Light.M_Light"),
		};
		return LoadObject<UMaterialInterface>(nullptr, Paths[static_cast<int32>(Surface)], nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

bool CityLook::Has(ESurface Surface)
{
	return LoadSurface(Surface) != nullptr;
}

UMaterialInstanceDynamic* CityLook::Paint(UObject* Outer, ESurface Surface, const FLinearColor& Tint)
{
	// Made by Tools/Unreal/make_materials.py. Without it the game still runs, in flat colours.
	UMaterialInterface* Base = LoadSurface(Surface);
	if (!Base && (Surface == ESurface::Flake || Surface == ESurface::Leaf))
	{
		Base = LoadSurface(Surface == ESurface::Flake ? ESurface::Metal : ESurface::Cloth);
	}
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

UStaticMesh* CityLook::Model(const FString& Name)
{
	const FString Path = FString::Printf(TEXT("/Game/City/SM_%s.SM_%s"), *Name, *Name);
	return LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
}

UStaticMeshComponent* CityLook::AddModel(AActor* Body, USceneComponent* Parent, const FString& Name, UMaterialInstanceDynamic* Skin)
{
	UStaticMesh* Mesh = Model(Name);
	if (!Mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Part = AddShape(Body, Parent, EShape::Cube, FVector::ZeroVector, FVector(100.f), Skin);
	Part->SetStaticMesh(Mesh);
	Part->SetMaterial(0, Skin);
	return Part;
}

void FCityFigure::Build(AActor* Body, USceneComponent* Parent, const FFigureStyle& Style)
{
	using namespace CityLook;
	UMaterialInstanceDynamic* Cloth = Style.Ghost ? Style.Ghost : Paint(Body, Style.bArmour ? ESurface::Metal : ESurface::Cloth, Style.Cloth);
	UMaterialInstanceDynamic* Skin = Style.Ghost ? Style.Ghost : Paint(Body, ESurface::Cloth, Style.Skin);

	// Shapes are the fallback. With the Blender parts imported, Block does nothing and the parts are worn at the end.
	const bool bModels = Model(TEXT("face_man")) != nullptr;
	const auto Block = [Body, bModels](USceneComponent* Joint, EShape Kind, const FVector& At, const FVector& Size, UMaterialInstanceDynamic* Paintwork, const FRotator& Turn = FRotator::ZeroRotator)
	{
		if (!bModels)
		{
			AddShape(Body, Joint, Kind, At, Size, Paintwork, Turn);
		}
	};

	Root = AddJoint(Body, Parent, FVector::ZeroVector);
	Root->SetRelativeScale3D(FVector(Style.Scale));
	Scale = Style.Scale;
	bStalks = FCString::Strcmp(Style.Body, TEXT("hunter")) == 0;
	Phase = FMath::FRand();
	Clock = FMath::FRandRange(0.f, 20.f);
	Pelvis = AddJoint(Body, Root, FVector(0.f, 0.f, ThighLength + ShinLength + FootHeight));
	Spine = AddJoint(Body, Pelvis, FVector(0.f, 0.f, 6.f));
	Head = AddJoint(Body, Spine, FVector(2.f, 0.f, 56.f));

	Block(Pelvis, EShape::Sphere, FVector::ZeroVector, FVector(24.f, 33.f, 24.f), Cloth);
	Block(Spine, EShape::Cylinder, FVector(0.f, 0.f, 16.f), FVector(20.f, 28.f, 34.f), Cloth);
	Block(Spine, EShape::Sphere, FVector(0.f, 0.f, 36.f), FVector(27.f, 42.f, 36.f), Cloth);
	Block(Spine, EShape::Cylinder, FVector(1.f, 0.f, 54.f), FVector(10.f, 10.f, 12.f), Skin);
	Block(Head, EShape::Sphere, FVector(1.f, 0.f, 10.f), FVector(20.f, 17.f, 25.f), Skin);
	if (Style.bHood)
	{
		Block(Head, EShape::Sphere, FVector(-4.f, 0.f, 11.f), FVector(25.f, 24.f, 31.f), Cloth);
		Block(Spine, EShape::Cone, FVector(-2.f, 0.f, 49.f), FVector(38.f, 48.f, 22.f), Cloth);
	}
	if (Style.bPack)
	{
		Block(Spine, EShape::Cube, FVector(-20.f, 0.f, 26.f), FVector(16.f, 30.f, 42.f), Cloth);
		Block(Spine, EShape::Cylinder, FVector(-20.f, 0.f, 52.f), FVector(13.f, 13.f, 38.f), Cloth, FRotator(0.f, 0.f, 90.f));
	}
	if (Style.bArmour)
	{
		Block(Spine, EShape::Cube, FVector(9.f, 0.f, 34.f), FVector(12.f, 34.f, 26.f), Cloth, FRotator(-10.f, 0.f, 0.f));
	}
	if (Style.bCoat)
	{
		CoatBack = AddJoint(Body, Pelvis, FVector(-6.f, 0.f, 4.f));
		Block(CoatBack, EShape::Cube, FVector(-4.f, 0.f, -28.f), FVector(4.f, 34.f, 60.f), Cloth, FRotator(-6.f, 0.f, 0.f));
	}

	for (int32 i = 0; i < 2; ++i)
	{
		const float Side = i == 0 ? -1.f : 1.f;
		Shoulder[i] = AddJoint(Body, Spine, FVector(0.f, Side * 21.f, 44.f));
		Block(Shoulder[i], EShape::Sphere, FVector::ZeroVector, Style.bArmour ? FVector(22.f, 20.f, 20.f) : FVector(14.f, 14.f, 14.f), Cloth);
		Block(Shoulder[i], EShape::Cylinder, FVector(0.f, 0.f, -14.f), FVector(10.f, 10.f, 28.f), Cloth);
		Elbow[i] = AddJoint(Body, Shoulder[i], FVector(0.f, 0.f, -28.f));
		Block(Elbow[i], EShape::Sphere, FVector::ZeroVector, FVector(10.f), Cloth);
		Block(Elbow[i], EShape::Cylinder, FVector(0.f, 0.f, -12.f), FVector(8.f, 8.f, 24.f), Cloth);
		Wrist[i] = AddJoint(Body, Elbow[i], FVector(0.f, 0.f, -26.f));
		Block(Wrist[i], EShape::Sphere, FVector(0.f, 0.f, -4.f), FVector(8.f, 7.f, 13.f), Skin);

		Hip[i] = AddJoint(Body, Pelvis, FVector(0.f, Side * 9.f, 0.f));
		Block(Hip[i], EShape::Cylinder, FVector(0.f, 0.f, -ThighLength * 0.5f), FVector(15.f, 15.f, ThighLength), Cloth);
		Knee[i] = AddJoint(Body, Hip[i], FVector(0.f, 0.f, -ThighLength));
		Ankle[i] = AddJoint(Body, Knee[i], FVector(0.f, 0.f, -ShinLength));
		Block(Knee[i], EShape::Sphere, FVector::ZeroVector, FVector(14.f), Cloth);
		Block(Knee[i], EShape::Cylinder, FVector(0.f, 0.f, -ShinLength * 0.5f), FVector(11.f, 11.f, ShinLength), Cloth);
		Block(Ankle[i], EShape::Cube, FVector(5.f, 0.f, -3.5f), FVector(26.f, 10.f, 9.f), Cloth);
	}

	if (!bModels)
	{
		return;
	}
	UMaterialInstanceDynamic* Metal = Style.Ghost ? Style.Ghost : Paint(Body, Style.bArmour ? ESurface::Flake : ESurface::Metal, Style.bArmour ? Style.Cloth : FLinearColor(0.09f, 0.092f, 0.096f));
	UMaterialInstanceDynamic* Dark = Style.Ghost ? Style.Ghost : Paint(Body, ESurface::Cloth, FLinearColor(0.02f, 0.02f, 0.022f));
	if (Style.bArmour)
	{
		Cloth = Paint(Body, ESurface::Cloth, Style.Cloth);
	}
	for (const CityModels::FWorn& Item : CityModels::Worn)
	{
		if (FCString::Strcmp(Item.Body, Style.Body) != 0)
		{
			continue;
		}
		UMaterialInstanceDynamic* Paintwork = Item.Surface == TEXT('m') ? Metal : (Item.Surface == TEXT('d') ? Dark : (Item.Surface == TEXT('s') ? Skin : Cloth));
		USceneComponent* Joints[2] = { nullptr, nullptr };
		switch (Item.Joint)
		{
		case CityModels::EJoint::Pelvis:   Joints[0] = Pelvis; break;
		case CityModels::EJoint::Spine:    Joints[0] = Spine; break;
		case CityModels::EJoint::Head:     Joints[0] = Head; break;
		case CityModels::EJoint::Coat:     Joints[0] = CoatBack; break;
		case CityModels::EJoint::Upperarm: Joints[0] = Shoulder[0]; Joints[1] = Shoulder[1]; break;
		case CityModels::EJoint::Forearm:  Joints[0] = Elbow[0]; Joints[1] = Elbow[1]; break;
		case CityModels::EJoint::Thigh:    Joints[0] = Hip[0]; Joints[1] = Hip[1]; break;
		case CityModels::EJoint::Shin:     Joints[0] = Knee[0]; Joints[1] = Knee[1]; break;
		case CityModels::EJoint::Hand:     Joints[0] = Wrist[0]; Joints[1] = Wrist[1]; break;
		case CityModels::EJoint::Foot:     Joints[0] = Ankle[0]; Joints[1] = Ankle[1]; break;
		}
		// A name that ends in _l or _r is worn on that side only.
		const FString Mesh(Item.Mesh);
		if (Joints[1] && Mesh.EndsWith(TEXT("_l")))
		{
			Joints[1] = nullptr;
		}
		else if (Joints[1] && Mesh.EndsWith(TEXT("_r")))
		{
			Joints[0] = nullptr;
		}
		for (USceneComponent* Joint : Joints)
		{
			if (Joint)
			{
				AddModel(Body, Joint, Item.Mesh, Paintwork);
			}
		}
	}
}

// ---------------------------------------------------------------- motion capture

/** Mixes a move into the pose. At runs from 0 to 1 over the move. */
void FCityFigure::Mix(CityMoves::EMove Move, float At, float Weight, bool bUpper)
{
	if (Weight <= 0.001f)
	{
		return;
	}
	const CityMoves::FMove& Data = CityMoves::Moves[static_cast<int32>(Move)];
	const float Place = Data.bLoop ? (At - FMath::FloorToFloat(At)) * Data.Frames : FMath::Clamp(At, 0.f, 1.f) * (Data.Frames - 1);
	const int32 First = FMath::Min(FMath::FloorToInt(Place), Data.Frames - 1);
	const int32 Second = Data.bLoop ? (First + 1) % Data.Frames : FMath::Min(First + 1, Data.Frames - 1);
	const float Part = FMath::Clamp(Place - First, 0.f, 1.f);
	for (int32 i = 0; i < CityMoves::JointCount; ++i)
	{
		const float Share = Weight * (bUpper ? UpperShare[i] : 1.f);
		if (Share > 0.001f)
		{
			Pose.Turns[i] = Between(Pose.Turns[i], Between(ReadTurn(Data, First, i), ReadTurn(Data, Second, i), Part), Share);
		}
	}
	if (!bUpper)
	{
		Pose.Height = FMath::Lerp(Pose.Height, FMath::Lerp(Data.Height[First], Data.Height[Second], Part), Weight);
	}
}

void FCityFigure::Play(CityMoves::EMove Move, float From, float To, float Speed, bool bUpper, bool bCancel, float Quick)
{
	bActing = true;
	bActStay = false;
	bActUpper = bUpper;
	bActCancel = bCancel;
	Act = Move;
	ActAt = From;
	ActTo = To;
	ActSpeed = Speed;
	ActQuick = Quick;
	ActWeight = 0.f;
}

void FCityFigure::TickAct(float DeltaSeconds)
{
	if (!bActing)
	{
		return;
	}
	const float Seconds = CityMoves::Moves[static_cast<int32>(Act)].Seconds;
	const float Left = (ActTo - ActAt) * Seconds / ActSpeed;
	ActAt = FMath::Min(ActTo, ActAt + DeltaSeconds * ActSpeed / Seconds);
	ActWeight = bActStay || Left > 0.3f ? FMath::FInterpTo(ActWeight, 1.f, DeltaSeconds, 1.6f / ActQuick) : FMath::Min(ActWeight, Left / 0.3f);
	if (!bActStay && ActAt >= ActTo)
	{
		bActing = false;
		return;
	}
	Mix(Act, ActAt, ActWeight, bActUpper);
}

/** Raises the weapon. The arms are set against the whole body, so leaning does not move the aim. */
void FCityFigure::Point(float Weight, float Pitch)
{
	if (Weight <= 0.001f)
	{
		return;
	}
	FQuat* Turns = Pose.Turns;
	Turns[CityMoves::Spine] = Between(Turns[CityMoves::Spine], MakeTurn(-4.f + Pitch * 0.25f, -14.f), Weight * 0.6f);
	Turns[CityMoves::Head] = Between(Turns[CityMoves::Head], MakeTurn(Pitch * 0.5f, 14.f), Weight * 0.7f);
	const FQuat Back = (Turns[CityMoves::Pelvis] * Turns[CityMoves::Spine]).Inverse();
	Turns[CityMoves::UpperarmR] = Between(Turns[CityMoves::UpperarmR], Back * MakeTurn(80.f + Pitch, -3.f), Weight);
	Turns[CityMoves::ForearmR] = Between(Turns[CityMoves::ForearmR], MakeTurn(9.f), Weight);
	Turns[CityMoves::HandR] = Between(Turns[CityMoves::HandR], FQuat::Identity, Weight);
	Turns[CityMoves::UpperarmL] = Between(Turns[CityMoves::UpperarmL], Back * MakeTurn(66.f + Pitch, 38.f), Weight * 0.92f);
	Turns[CityMoves::ForearmL] = Between(Turns[CityMoves::ForearmL], MakeTurn(34.f, 14.f), Weight * 0.92f);
	Turns[CityMoves::HandL] = Between(Turns[CityMoves::HandL], MakeTurn(6.f), Weight);
}

/** Puts the pose on the joints and lets the coat follow. */
void FCityFigure::Settle(float DeltaSeconds, float Go, float Run)
{
	USceneComponent* const Joints[CityMoves::JointCount] = { Pelvis, Spine, Head, Shoulder[0], Elbow[0], Wrist[0], Hip[0], Knee[0], Ankle[0], Shoulder[1], Elbow[1], Wrist[1], Hip[1], Knee[1], Ankle[1] };
	for (int32 i = 0; i < CityMoves::JointCount; ++i)
	{
		Joints[i]->SetRelativeRotation(Pose.Turns[i]);
	}
	Pelvis->SetRelativeLocation(FVector(0.f, 0.f, Pose.Height));
	Spine->SetRelativeScale3D(FVector(1.f + 0.008f * FMath::Sin(Clock * 1.7f), 1.f, 1.f));      // breath
	if (!CoatBack)
	{
		return;
	}
	// Cloth: pushed by the legs, dragged by speed, and always a little late.
	const auto BackAngle = [this](int32 Joint)
	{
		const FQuat& T = Pose.Turns[Joint];
		return FMath::RadiansToDegrees(static_cast<float>(FMath::Atan2(2.0 * (T.X * T.Z + T.W * T.Y), 1.0 - 2.0 * (T.X * T.X + T.Y * T.Y))));
	};
	const float Left = BackAngle(CityMoves::ThighL);
	const float Right = BackAngle(CityMoves::ThighR);
	const float Sat = FMath::Clamp(-(FMath::Min(Left, Right) + 60.f) / 40.f, 0.f, 1.f);
	const float Want = FMath::Lerp(-FMath::Clamp(3.f + FMath::Max(Left, Right) * 0.75f, 0.f, 48.f) - 5.f * Go - 20.f * Run - BackAngle(CityMoves::Pelvis) * 0.5f, -66.f, Sat);
	const float Step = FMath::Min(DeltaSeconds, 0.05f);
	Sway += ((Want - Tail) * 60.f - Sway * 9.f) * Step;
	Tail = FMath::Clamp(Tail + Sway * Step, -100.f, 6.f);
	CoatBack->SetRelativeRotation(FRotator(Tail + 1.2f * FMath::Sin(Clock * 0.9f), 0.f, 1.6f * FMath::Sin(Phase * 2.f * PI) * Go));
}

void FCityFigure::Animate(float Speed, float Sneak, float Aim, float AimPitch, bool bInAir, float DeltaSeconds)
{
	if (!Root)
	{
		return;
	}
	using CityMoves::EMove;
	const auto Of = [](EMove Move) -> const CityMoves::FMove& { return CityMoves::Moves[static_cast<int32>(Move)]; };
	if (bActing && bActCancel && (Speed > 60.f || Aim > 0.f || Sneak > 0.f))
	{
		ActTo = FMath::Min(ActTo, ActAt + 0.02f);
	}
	Clock += DeltaSeconds;
	Pace = FMath::FInterpTo(Pace, Speed, DeltaSeconds, 9.f);
	SneakBlend = FMath::FInterpTo(SneakBlend, Sneak, DeltaSeconds, 9.f);
	AimBlend = FMath::FInterpTo(AimBlend, Aim, DeltaSeconds, 11.f);
	AirBlend = FMath::FInterpTo(AirBlend, bInAir ? 1.f : 0.f, DeltaSeconds, 9.f);
	FearBlend = FMath::FInterpTo(FearBlend, Scared, DeltaSeconds, 3.f);

	// Phase follows distance walked, so the feet do not slide much at any speed.
	const float Rate = Pace / Scale;
	const float Go = FMath::Clamp(Rate / 70.f, 0.f, 1.f);
	const float Run = FMath::Clamp((Rate - 170.f) / 260.f, 0.f, 1.f);
	const EMove Slow = bStalks ? EMove::Stalk : EMove::Walk;
	const float Stride = FMath::Lerp(FMath::Lerp(Of(Slow).Stride, Of(EMove::Run).Stride, Run), Of(EMove::Sneak).Stride, SneakBlend);
	Phase = FMath::Fmod(Phase + Rate * DeltaSeconds / Stride, 1.f);

	Mix(EMove::Idle, Clock / Of(EMove::Idle).Seconds, 1.f);
	Mix(EMove::Scared, Clock / Of(EMove::Scared).Seconds, FearBlend);
	Mix(Slow, Phase, Go);
	Mix(EMove::Run, Phase, Go * Run);
	Mix(EMove::Crouch, 0.f, SneakBlend * (1.f - Go));
	Mix(EMove::Sneak, Phase, SneakBlend * Go);
	Mix(EMove::Run, 0.3f, AirBlend * 0.85f);
	TickAct(DeltaSeconds);
	Point(AimBlend, AimPitch);
	Settle(DeltaSeconds, Go, Run);
}

void FCityFigure::Sit(float DeltaSeconds)
{
	if (!Root)
	{
		return;
	}
	Clock += DeltaSeconds;
	Mix(CityMoves::EMove::Sit, Clock / CityMoves::Moves[static_cast<int32>(CityMoves::EMove::Sit)].Seconds * 0.55f, 1.f);
	Settle(DeltaSeconds, 0.f, 0.f);
	if (CoatBack)
	{
		CoatBack->SetRelativeRotation(FRotator(-70.f, 0.f, 0.f));
	}
}

void FCityFigure::Fall()
{
	Play(CityMoves::EMove::Fall, 0.f, 1.f, 1.f, false, false, 0.1f);
	bActStay = true;
}

void FCityFigure::Lie(float DeltaSeconds)
{
	if (!Root)
	{
		return;
	}
	Clock += DeltaSeconds;
	if (!bActing || !bActStay)
	{
		Fall();
	}
	TickAct(DeltaSeconds);
	Settle(DeltaSeconds, 0.f, 0.f);
}
