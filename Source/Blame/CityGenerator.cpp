#include "CityGenerator.h"
#include "CityAudio.h"
#include "CityLook.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SafeguardUnit.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float FloorThickness = 100.f;
	constexpr float FoundationDepth = 1600.f;   // outer walls reach down to the solid mass below
	constexpr float DoorHeight = 420.f;     // height of the hole the GBE leaves
	constexpr float GateHeight = 900.f;
	constexpr float CoverHeight = 150.f;
	constexpr float WarningSeconds = 5.f;
	constexpr float MovingSeconds = 3.f;
	constexpr float RestingSeconds = 40.f;
	constexpr int32 MaxWallsPerShot = 8;
	constexpr int32 MaxPuffs = 4;
	constexpr float PuffSeconds = 7.f;
	constexpr float AshSeconds = 11.f;     // how long a cloud hangs. Same as ASH in Web/game.js
	constexpr float AshRadius = 380.f;
	/** A cloud swells in half a second and shrinks in its last two. */
	float AshSize(float Age) { return AshRadius * FMath::Clamp(FMath::Min(Age / 0.5f, (AshSeconds - Age) / 2.f), 0.f, 1.f); }
	constexpr int32 MaxFloorsPerShot = 2;
	constexpr int32 MidCol = CityActs::Width / 2;
	constexpr float HalfCity = CityActs::Width * 200.f;   // half the width of the map
	constexpr float HideDepth = 90000.f;    // hidden blocks wait this far down. A scale of zero would upset the physics
	constexpr float VentPeriod = 7.f;
	constexpr float VentWarning = 1.3f;
	constexpr float VentFires = 5.6f;       // seconds into the period
	constexpr int32 MaxJets = 36;
	constexpr int32 MaxJetLights = 5;
	constexpr float GustSpeed = 270.f;      // the player walks at 300
	constexpr float WaterHeight = 55.f;

	/** Seconds of calm, of warning and of hazard, and how long it takes to rise and fall. In the order of EHazard. */
	struct FHazardTiming { float Calm; float Warning; float Active; float Ramp; };
	constexpr FHazardTiming HazardTimings[] = { { 0.f, 0.f, 0.f, 1.f }, { 14.f, 3.f, 5.f, 0.6f }, { 26.f, 5.f, 16.f, 3.f }, { 18.f, 2.5f, 11.f, 0.8f } };

	constexpr int32 ShaftTiles = 30;        // holes at least this large have no bottom
}

ACityGenerator::ACityGenerator()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	CubeShape = Cube.Object;
	CylinderShape = Cylinder.Object;
	ConeShape = Cone.Object;       // kept here so the figures' shapes are always cooked
	SphereShape = Sphere.Object;
	Rng.Initialize(4711);
}

// ---------------------------------------------------------------- building

void ACityGenerator::Build(const CityActs::FAct& Act)
{
	if (bBuilt)
	{
		return;
	}
	bBuilt = true;

	Rows = Act.Height;
	Rng.Initialize(4711 + Rows * 13);
	LampPower *= Act.Look.Lamps;
	const FString WallName(Act.Look.Walls);
	CityLook::ESurface Walls = CityLook::ESurface::Concrete;
	if (WallName == TEXT("Panel")) { Walls = CityLook::ESurface::Panel; }
	if (WallName == TEXT("Plate")) { Walls = CityLook::ESurface::Plate; }
	if (WallName == TEXT("Growth")) { Walls = CityLook::ESurface::Growth; }
	for (const float Tone : { 0.05f, 0.11f, 0.17f, 0.24f })
	{
		const float Grey = Tone * Act.Look.Stone;
		const CityLook::ESurface Surface = Tone > 0.2f ? CityLook::ESurface::Metal : Walls;
		UMaterialInstanceDynamic* Shade = CityLook::Paint(this, Surface, FLinearColor(Grey * 0.96f, Grey, Grey * 1.05f));
		Shade->SetScalarParameterValue(TEXT("Wet"), Act.Look.Wet);
		Shades.Add(Shade);
		// The Capitol's walls have windows drawn on them. Its pipes and ledges must not.
		const bool bPlain = Surface == CityLook::ESurface::Panel;
		Trims.Add(bPlain ? CityLook::Paint(this, CityLook::ESurface::Concrete, FLinearColor(Grey * 0.96f, Grey, Grey * 1.05f)) : Shade);
	}

	Cells.SetNum(Rows * CityActs::Width);
	for (int32 Row = 0; Row < Rows; ++Row)
	{
		const FString Line(Act.Lines[Row]);
		RoomRows.Add(Line.Contains(TEXT("@")));
		for (int32 Col = 0; Col < CityActs::Width; ++Col)
		{
			FCityCell& Cell = Cells[Row * CityActs::Width + Col];
			Cell.Mark = Col < Line.Len() ? Line[Col] : TEXT(' ');
			Marks.FindOrAdd(Cell.Mark).Add(FIntPoint(Row, Col));
			Cell.bUnbreakable = Cell.Mark == TEXT('@');
			Cell.bWall = Cell.bUnbreakable || Cell.Mark == TEXT('#') || Cell.Mark == ShutGroup || Cell.Mark == TEXT('d');
			Cell.bFloor = Cell.Mark != TEXT(' ') && !Cell.bUnbreakable;
			Cell.bCover = Cell.Mark == TEXT('c');
			Cell.bPocket = Cell.Mark == TEXT('h') || Cell.Mark == TEXT('H') || Cell.Mark == TEXT('l') || Cell.Mark == TEXT('n') || Cell.Mark == TEXT('C');

			const FVector Base = CellToWorld(FIntPoint(Row, Col));
			if (Cell.bFloor)
			{
				// Rooms sit on solid mass. Bridges have nothing under them.
				const float Depth = Line.Contains(TEXT("@")) ? FoundationDepth : FloorThickness;
				Cell.Floor = AddPiece(Base - FVector(0.f, 0.f, Depth * 0.5f), FVector(TileSize, TileSize, Depth), (Row + Col) % 7 == 0 ? 1 : 2, true);
			}
			if (Cell.bUnbreakable || Cell.Mark == TEXT('#') || Cell.IsGate())
			{
				// Neighbouring tiles share a height, which reads as large slabs.
				FRandomStream Slab((Row / 3) * 97 + (Col / 4) * 31 + 5);
				Cell.WallHeight = Cell.IsGate() ? GateHeight : Slab.FRandRange(1100.f, 2600.f) + (Cell.bUnbreakable ? 900.f : 0.f);
				if (Cell.bUnbreakable && Slab.FRand() < 0.14f)
				{
					Cell.WallHeight += Slab.FRandRange(3000.f, 11000.f);   // a tower that goes on up into the haze
				}
				const int32 Shade = Slab.RandRange(0, 2);
				if (Cell.IsGate())
				{
					Cell.Gate = AddBlock(Base, FVector(TileSize), 3, true);
				}
				else
				{
					Cell.Shade = Shade;
					Cell.Wall = AddPiece(Base, FVector(TileSize), Shade, true);
				}
				PlaceWall(FIntPoint(Row, Col), Cell);
				AddDetail(Row, Col, Cell);
			}
			if (Cell.bCover)
			{
				AddPiece(Base + FVector(0.f, 0.f, CoverHeight * 0.5f), FVector(330.f, 330.f, CoverHeight), 3, true);
			}
			if (Cell.Mark == TEXT('L') || Cell.Mark == TEXT('l'))
			{
				AddLamp(Base + FVector(150.f, 150.f, 0.f));
			}
			if (Cell.Mark == TEXT('l'))
			{
				AddPlant(Base + FVector(95.f, 40.f, 0.f));
			}
			if (Cell.Mark == TEXT('g') || Cell.Mark == TEXT('i') || Cell.Mark == TEXT('k'))
			{
				AddFind(Cell.Mark, Marks[Cell.Mark].Num() - 1, Base);
			}
		}
	}

	MarkShafts();
	AddFoundations(Act);
	AddDistantCity();
	AddProps(Act);
	AddSkin(Act);
	AddHazard(Act);
	FlushBatches();
	AddLighting(Act.Look);

	for (int32 i = 0; i < 140; ++i)
	{
		FCityDebris Item;
		Item.Piece = AddBlock(FVector::ZeroVector, FVector(Rng.FRandRange(5.f, 26.f), Rng.FRandRange(5.f, 26.f), Rng.FRandRange(4.f, 16.f)), 3, false);
		Item.Piece->SetVisibility(false);
		Debris.Add(Item);
	}
}

void ACityGenerator::AddFoundations(const CityActs::FAct& Act)
{
	const float Wide = CityActs::Width * TileSize;
	for (int32 Row = 0; Row < Rows; ++Row)
	{
		// Rows with outer walls are rooms. Rows without them are bridges, with nothing underneath.
		const bool bRoom = Row < Rows && FString(Act.Lines[Row]).Contains(TEXT("@"));
		if (bRoom)
		{
			if (Row % 4 == 3)
			{
				// Slabs overhead, so rooms feel like gaps inside something larger. Every third stretch is as high as a cathedral.
				AddPiece(FVector(Row * TileSize, 0.f, 3000.f + 250.f * (Row % 3) + (Row / 24 % 3) * 2100.f), FVector(320.f, Wide * 1.6f, 420.f), 0, false);
			}
			// Solid mass far below the floor, except under shafts. Runs that repeat in the next row become one block.
			for (int32 Col = 0; Col < CityActs::Width; ++Col)
			{
				const auto IsMass = [this, &Act](int32 R, int32 C)
				{
					return R >= 0 && R < Rows && C >= 0 && C < CityActs::Width && !Shafts[R * CityActs::Width + C] && FString(Act.Lines[R]).Contains(TEXT("@"));
				};
				const auto RunEnd = [&IsMass](int32 R, int32 C)
				{
					// The last column of the run that starts here, or -1 if no run starts here.
					if (!IsMass(R, C) || IsMass(R, C - 1))
					{
						return -1;
					}
					while (IsMass(R, C + 1))
					{
						++C;
					}
					return C;
				};
				const int32 End = RunEnd(Row, Col);
				if (End < 0 || RunEnd(Row - 1, Col) == End)
				{
					continue;
				}
				int32 Last = Row;
				while (RunEnd(Last + 1, Col) == End)
				{
					++Last;
				}
				const FVector A = CellToWorld(FIntPoint(Row, Col));
				const FVector B = CellToWorld(FIntPoint(Last, End));
				AddPiece((A + B) * 0.5f - FVector(0.f, 0.f, 21500.f), FVector(B.X - A.X + TileSize, B.Y - A.Y + TileSize, 40000.f), 0, true);
			}
		}
	}
	for (const FIntPoint& Cell : FindMarks(TEXT('E')))
	{
		AddPiece(CellToWorld(Cell) - FVector(0.f, 0.f, 20600.f), FVector(900.f, 900.f, 41000.f), 0, true);
	}
}

UStaticMeshComponent* ACityGenerator::AddBlock(const FVector& Center, const FVector& Size, int32 Shade, bool bSolid, bool bRound)
{
	UStaticMeshComponent* Block = NewObject<UStaticMeshComponent>(this);
	Block->SetMobility(EComponentMobility::Movable);
	Block->SetupAttachment(RootComponent);
	Block->SetStaticMesh(bRound ? CylinderShape : CubeShape);
	Block->SetMaterial(0, Shades[FMath::Clamp(Shade, 0, Shades.Num() - 1)]);
	Block->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	Block->SetCastShadow(bSolid);
	Block->SetRelativeLocation(Center);
	Block->SetRelativeScale3D(Size / 100.f);   // engine shapes are 100 cm wide
	Block->RegisterComponent();
	return Block;
}

FCityPiece ACityGenerator::AddToBatch(const FString& Key, UStaticMesh* Mesh, UMaterialInstanceDynamic* Skin, bool bSolid, bool bShadow, const FTransform& Where)
{
	int32 Number = -1;
	if (const int32* Known = BatchNames.Find(Key))
	{
		Number = *Known;
	}
	else
	{
		UInstancedStaticMeshComponent* Drawn = NewObject<UInstancedStaticMeshComponent>(this);
		Drawn->SetMobility(EComponentMobility::Movable);
		Drawn->SetupAttachment(RootComponent);
		Drawn->SetStaticMesh(Mesh);
		Drawn->SetMaterial(0, Skin);
		Drawn->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
		Drawn->SetCastShadow(bShadow);
		BatchMeshes.Add(Drawn);
		FCityBatch Batch;
		Batch.Mesh = Drawn;
		Number = Batches.Add(Batch);
		BatchNames.Add(Key, Number);
	}
	FCityBatch& Batch = Batches[Number];
	FCityPiece Piece;
	Piece.Batch = Number;
	Piece.Index = Batch.Count++;
	Piece.Home = Where;
	if (bFlushed)
	{
		Batch.Mesh->AddInstance(Where);
	}
	else
	{
		Batch.Waiting.Add(Where);
	}
	return Piece;
}

FCityPiece ACityGenerator::AddPiece(const FVector& Center, const FVector& Size, int32 Shade, bool bSolid, bool bRound, bool bShadow)
{
	const int32 Tone = FMath::Clamp(Shade, 0, Shades.Num() - 1);
	const FString Key = FString::Printf(TEXT("%d%d%d%d"), Tone, bSolid ? 1 : 0, bRound ? 1 : 0, bShadow ? 1 : 0);
	return AddToBatch(Key, bRound ? CylinderShape : CubeShape, Shades[Tone], bSolid, bShadow && bSolid, FTransform(FRotator::ZeroRotator, Center, Size / 100.f));
}

void ACityGenerator::AddMega(const TCHAR* Name, const FVector& Center, const FVector& Size, int32 Shade)
{
	const FString Kind(Name);
	if (UStaticMesh* Mesh = CityLook::Model(Kind))
	{
		// The pieces are modelled 10 m x 10 m x 100 m. Spans lie along Y, and arches fill Y and Z.
		const bool bLong = Kind == TEXT("mega_span") || Kind == TEXT("mega_rib");
		const FVector Drawn(1000.f, bLong ? 10000.f : 1000.f, Kind == TEXT("mega_span") ? 1000.f : 10000.f);
		const FVector Scale(Size.X / Drawn.X, Size.Y / Drawn.Y, Size.Z / Drawn.Z);
		AddToBatch(FString::Printf(TEXT("%s%d"), Name, Shade), Mesh, Shades[Shade], false, false, FTransform(FRotator::ZeroRotator, Center, Scale));
		UStaticMesh* Windows = CityLook::Has(CityLook::ESurface::Light) ? CityLook::Model(Kind + TEXT("_glow")) : nullptr;
		if (Windows)
		{
			AddToBatch(Kind + TEXT("_glow"), Windows, GetWindowSkin(), false, false, FTransform(FRotator::ZeroRotator, Center, Scale));
		}
	}
	else if (Kind != TEXT("mega_rib"))
	{
		AddPiece(Center, Size, Shade, false, Kind == TEXT("mega_shaft"), false);
	}
}

FCityPiece ACityGenerator::AddProp(const FString& Name, UMaterialInstanceDynamic* Skin, const FTransform& Where)
{
	UStaticMesh* Mesh = CityLook::Model(Name);
	return Mesh ? AddToBatch(Name, Mesh, Skin, false, true, Where) : FCityPiece();
}

void ACityGenerator::FlushBatches()
{
	for (FCityBatch& Batch : Batches)
	{
		Batch.Mesh->AddInstances(Batch.Waiting, false);
		Batch.Mesh->RegisterComponent();
		Batch.Waiting.Empty();
	}
	bFlushed = true;
}

void ACityGenerator::MovePiece(const FCityPiece& Piece, const FTransform& Where)
{
	if (!Piece.IsSet())
	{
		return;
	}
	if (bFlushed)
	{
		Batches[Piece.Batch].Mesh->UpdateInstanceTransform(Piece.Index, Where, false, true, true);
	}
	else
	{
		Batches[Piece.Batch].Waiting[Piece.Index] = Where;
	}
}

void ACityGenerator::ShowPiece(const FCityPiece& Piece, bool bShow)
{
	FTransform Where = Piece.Home;
	if (!bShow)
	{
		Where.AddToTranslation(FVector(0.f, 0.f, -HideDepth));
	}
	MovePiece(Piece, Where);
}

/** Finds holes large enough to have no bottom. Small pits keep the solid mass 15 m below. */
void ACityGenerator::MarkShafts()
{
	Shafts.Init(false, Cells.Num());
	TArray<bool> Seen;
	Seen.Init(false, Cells.Num());
	for (int32 i = 0; i < Cells.Num(); ++i)
	{
		if (Seen[i] || Cells[i].Mark != TEXT(' '))
		{
			continue;
		}
		TArray<int32> Hole;
		Hole.Add(i);
		Seen[i] = true;
		for (int32 Head = 0; Head < Hole.Num(); ++Head)
		{
			const FIntPoint Cell(Hole[Head] / CityActs::Width, Hole[Head] % CityActs::Width);
			for (const FIntPoint& Step : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
			{
				const FIntPoint Next(Cell.X + Step.X, Cell.Y + Step.Y);
				const int32 Index = Next.X * CityActs::Width + Next.Y;
				const FCityCell* Data = Find(Next);
				if (Data && !Seen[Index] && Data->Mark == TEXT(' '))
				{
					Seen[Index] = true;
					Hole.Add(Index);
				}
			}
		}
		if (Hole.Num() >= ShaftTiles)
		{
			for (const int32 Index : Hole)
			{
				Shafts[Index] = true;
			}
		}
	}
}

void ACityGenerator::AddFind(TCHAR Mark, int32 Index, const FVector& At)
{
	const bool bCell = Mark == TEXT('g');
	FCityFind Item;
	Item.Mark = Mark;
	Item.Index = Index;
	Item.At = At;
	if (Mark == TEXT('k'))
	{
		AddSwitch(Item);
		Finds.Add(Item);
		return;
	}
	// A record is a leaning post. A charge cell is a small bright drum on a stand.
	if (bCell)
	{
		if (!AddProp(TEXT("find_cell"), Shades[3], FTransform(FRotator::ZeroRotator, At)).IsSet())
		{
			AddPiece(At + FVector(0.f, 0.f, 35.f), FVector(46.f, 46.f, 70.f), 1, false);
		}
		Item.Body = AddBlock(At + FVector(0.f, 0.f, 88.f), FVector(20.f, 20.f, 34.f), 3, false, true);
	}
	else
	{
		Item.Body = AddBlock(At + FVector(0.f, 0.f, 80.f), FVector(16.f, 70.f, 160.f), 3, false);
		Item.Body->SetRelativeRotation(FRotator(-9.f, 0.f, 0.f));
	}
	if (UStaticMesh* Mesh = CityLook::Model(bCell ? TEXT("find_core") : TEXT("find_record")))
	{
		Item.Body->SetStaticMesh(Mesh);
		Item.Body->SetMaterial(0, Shades[3]);
		Item.Body->SetRelativeLocationAndRotation(At, FRotator::ZeroRotator);
		Item.Body->SetRelativeScale3D(FVector(1.f));
	}
	Item.Light = NewObject<UPointLightComponent>(this);
	Item.Light->SetMobility(EComponentMobility::Movable);
	Item.Light->SetupAttachment(RootComponent);
	Item.Light->SetRelativeLocation(At + FVector(bCell ? 0.f : -60.f, 0.f, 130.f));
	Item.Light->SetIntensityUnits(ELightUnits::Unitless);
	Item.Light->SetIntensity(bCell ? 9000.f : 5000.f);
	Item.Light->SetLightColor(FLinearColor(0.86f, 0.94f, 1.f));
	Item.Light->SetAttenuationRadius(700.f);
	Item.Light->SetCastShadows(false);
	Item.Light->MaxDrawDistance = 9000.f;
	Item.Light->MaxDistanceFadeRange = 2000.f;
	Item.Light->RegisterComponent();
	Finds.Add(Item);
}

void ACityGenerator::AddSwitch(FCityFind& Item)
{
	// A cabinet with one long lever.
	const FVector Pivot = Item.At + FVector(0.f, 0.f, 112.f);
	if (!AddProp(TEXT("switch_base"), Shades[3], FTransform(FRotator::ZeroRotator, Item.At)).IsSet())
	{
		AddPiece(Item.At + FVector(20.f, 0.f, 70.f), FVector(50.f, 80.f, 140.f), 3, false);
	}
	Item.Body = AddBlock(Pivot, FVector(8.f, 8.f, 90.f), 1, false);
	if (UStaticMesh* Mesh = CityLook::Model(TEXT("switch_lever")))
	{
		Item.Body->SetStaticMesh(Mesh);
		Item.Body->SetRelativeScale3D(FVector(1.f));
	}
	Item.Body->SetRelativeRotation(FRotator(40.f, 0.f, 0.f));
	Item.Light = NewObject<UPointLightComponent>(this);
	Item.Light->SetMobility(EComponentMobility::Movable);
	Item.Light->SetupAttachment(RootComponent);
	Item.Light->SetRelativeLocation(Item.At + FVector(-60.f, 0.f, 190.f));
	Item.Light->SetIntensityUnits(ELightUnits::Unitless);
	Item.Light->SetIntensity(12000.f);
	Item.Light->SetLightColor(FLinearColor(0.86f, 0.94f, 1.f));
	Item.Light->SetAttenuationRadius(900.f);
	Item.Light->SetCastShadows(false);
	Item.Light->MaxDrawDistance = 12000.f;
	Item.Light->MaxDistanceFadeRange = 2000.f;
	Item.Light->RegisterComponent();
}

// ---------------------------------------------------------------- switches

int32 ACityGenerator::CountSwitches(bool bThrown) const
{
	int32 Total = 0;
	for (const FCityFind& Item : Finds)
	{
		Total += Item.Mark == TEXT('k') && Item.bTaken == bThrown ? 1 : 0;
	}
	return Total;
}

bool ACityGenerator::IsNearSwitch(const FVector& At) const
{
	for (const FCityFind& Item : Finds)
	{
		if (Item.Mark == TEXT('k') && !Item.bTaken && FVector::Dist2D(Item.At, At) < 260.f && FMath::Abs(At.Z) < 300.f)
		{
			return true;
		}
	}
	return false;
}

bool ACityGenerator::ThrowSwitch(const FVector& At, bool& bOutOpened)
{
	bOutOpened = false;
	for (FCityFind& Item : Finds)
	{
		if (Item.Mark == TEXT('k') && !Item.bTaken && FVector::Dist2D(Item.At, At) < 260.f && FMath::Abs(At.Z) < 300.f)
		{
			Item.bTaken = true;
			Item.Body->SetRelativeRotation(FRotator(-40.f, 0.f, 0.f));
			Item.Light->SetIntensity(2500.f);
			CityAudio::PlayAt(GetWorld(), ECitySound::Switch, Item.At, 1.f, 4000.f);
			bOutOpened = OpenSwitchDoors();
			return true;
		}
	}
	return false;
}

void ACityGenerator::SetSwitchesAbove(float X)
{
	for (FCityFind& Item : Finds)
	{
		if (Item.Mark == TEXT('k') && Item.At.X < X)
		{
			Item.bTaken = true;
			Item.Body->SetRelativeRotation(FRotator(-40.f, 0.f, 0.f));
			Item.Light->SetIntensity(2500.f);
		}
	}
}

/** Opens every door that has no waiting switch above it. Returns true if one moved. */
bool ACityGenerator::OpenSwitchDoors()
{
	bool bMoved = false;
	if (FindMarks(TEXT('k')).Num() == 0)
	{
		return false;
	}
	for (const FIntPoint& Cell : FindMarks(TEXT('d')))
	{
		FCityCell* Data = FindMutable(Cell);
		const FVector At = CellToWorld(Cell);
		const bool bWaiting = Finds.ContainsByPredicate([&At](const FCityFind& Item) { return Item.Mark == TEXT('k') && !Item.bTaken && Item.At.X < At.X; });
		if (Data->bWall && !bWaiting)
		{
			Data->bWall = false;
			PlaceWall(Cell, *Data);
			bMoved = true;
		}
	}
	return bMoved;
}

// ---------------------------------------------------------------- hazards

void ACityGenerator::AddHazard(const CityActs::FAct& Act)
{
	Hazard = Act.Hazard;
	if (Hazard == EHazard::Tide)
	{
		// One thin slab of water for each run of floor. The whole batch rises and falls together. Bridges and pockets stay dry.
		UMaterialInstanceDynamic* Water = CityLook::Paint(this, CityLook::ESurface::Concrete, FLinearColor(0.012f, 0.013f, 0.015f));
		Water->SetScalarParameterValue(TEXT("Wet"), 1.f);
		for (int32 Row = 0; Row < Rows; ++Row)
		{
			for (int32 Col = 0; Col < CityActs::Width; ++Col)
			{
				const int32 First = Col;
				while (IsFloodable(FIntPoint(Row, Col)))
				{
					++Col;
				}
				if (Col > First)
				{
					const FVector Middle = (CellToWorld(FIntPoint(Row, First)) + CellToWorld(FIntPoint(Row, Col - 1))) * 0.5f;
					WaterBatch = AddToBatch(TEXT("water"), CubeShape, Water, false, false, FTransform(FRotator::ZeroRotator, Middle, FVector(TileSize, TileSize * (Col - First), 10.f) / 100.f)).Batch;
				}
			}
		}
	}
	for (const FIntPoint& Cell : FindMarks(TEXT('v')))
	{
		if (!AddProp(TEXT("vent_grate"), Shades[3], FTransform(FRotator::ZeroRotator, CellToWorld(Cell))).IsSet())
		{
			AddPiece(CellToWorld(Cell) + FVector(0.f, 0.f, 3.f), FVector(260.f, 260.f, 6.f), 3, false);
		}
	}
	if (FindMarks(TEXT('v')).Num() > 0)
	{
		const bool bSmoke = CityLook::Has(CityLook::ESurface::Smoke);
		for (int32 i = 0; i < MaxJets; ++i)
		{
			UMaterialInstanceDynamic* Fire = CityLook::Paint(this, bSmoke ? CityLook::ESurface::Smoke : CityLook::ESurface::Cloth, FLinearColor(0.85f, 0.9f, 0.95f));
			Fire->SetScalarParameterValue(TEXT("Density"), 0.12f);
			UStaticMeshComponent* Jet = CityLook::AddShape(this, RootComponent, bSmoke ? CityLook::EShape::Sphere : CityLook::EShape::Cylinder, FVector::ZeroVector, FVector(100.f), Fire);
			Jet->SetCastShadow(false);
			Jet->SetVisibility(false);
			Jets.Add(Jet);
		}
		for (int32 i = 0; i < MaxJetLights; ++i)
		{
			UPointLightComponent* Lit = NewObject<UPointLightComponent>(this);
			Lit->SetMobility(EComponentMobility::Movable);
			Lit->SetupAttachment(RootComponent);
			Lit->SetIntensityUnits(ELightUnits::Unitless);
			Lit->SetIntensity(30000.f);
			Lit->SetLightColor(FLinearColor(1.f, 0.97f, 0.92f));
			Lit->SetAttenuationRadius(1300.f);
			Lit->SetCastShadows(false);
			Lit->RegisterComponent();
			Lit->SetVisibility(false);
			JetLights.Add(Lit);
		}
	}
}

/** Water covers the floors of rooms. */
bool ACityGenerator::IsFloodable(const FIntPoint& Cell) const
{
	const FCityCell* Data = Find(Cell);
	return Data && Data->bFloor && !Data->bPocket && Data->Mark != TEXT('#') && RoomRows.IsValidIndex(Cell.X) && RoomRows[Cell.X];
}

void ACityGenerator::TickHazard(float DeltaSeconds)
{
	if (Hazard == EHazard::None)
	{
		return;
	}
	const FHazardTiming& Timing = HazardTimings[static_cast<int32>(Hazard)];
	const float Begins = Timing.Calm + Timing.Warning;
	const float Total = Begins + Timing.Active;
	HazardTime += DeltaSeconds;
	if (HazardTime >= Total)
	{
		HazardTime -= Total;
		++HazardCount;
	}
	const bool bWas = bHazardComing;
	bHazardComing = HazardTime >= Timing.Calm && HazardTime < Begins;
	HazardLevel = HazardTime < Begins ? 0.f : FMath::Clamp(FMath::Min(HazardTime - Begins, Total - HazardTime) / Timing.Ramp, 0.f, 1.f);
	if (bHazardComing && !bWas)
	{
		CityAudio::Play2D(GetWorld(), Hazard == EHazard::Wind ? ECitySound::Gust : (Hazard == EHazard::Tide ? ECitySound::Tide : ECitySound::UnitDown), 0.8f);
	}

	if (Hazard == EHazard::Wind)
	{
		// Grit flies past, so the direction can be seen. A little comes first.
		GustTime -= DeltaSeconds;
		const APawn* Walker = UGameplayStatics::GetPlayerPawn(this, 0);
		if (Walker && GustTime <= 0.f && (bHazardComing || HazardLevel > 0.f))
		{
			GustTime = bHazardComing ? 0.14f : 0.04f;
			const float Side = HazardCount % 2 == 0 ? 1.f : -1.f;
			BurstDebris(Walker->GetActorLocation() + FVector(FMath::FRandRange(-900.f, 900.f), Side * -900.f, FMath::FRandRange(0.f, 420.f)), 1, 60.f);
			FCityDebris& Last = Debris[(NextDebris + Debris.Num() - 1) % Debris.Num()];
			Last.Velocity = FVector(0.f, Side * (bHazardComing ? 900.f : 2300.f), 160.f);
		}
	}
	else if (Hazard == EHazard::Tide && Batches.IsValidIndex(WaterBatch))
	{
		Batches[WaterBatch].Mesh->SetRelativeLocation(FVector(0.f, 0.f, FMath::Lerp(-30.f, WaterHeight - 5.f, HazardLevel)));
	}
	else if (Hazard == EHazard::Dark)
	{
		// The lamps where people live stay on.
		const float Want = bHazardComing ? (FMath::FRand() < 0.25f ? 0.25f : 1.f) : 1.f - HazardLevel;
		ScaleLamps(Want);
	}
}

void ACityGenerator::ScaleLamps(float Want)
{
	if (FMath::Abs(Want - LampScale) <= 0.02f)
	{
		return;
	}
	LampScale = Want;
	for (int32 i = 0; i < Suns.Num(); ++i)
	{
		Suns[i]->SetIntensity(SunPower[i] * FMath::Lerp(0.3f, 1.f, LampScale));
	}
	for (UPointLightComponent* Lamp : Lamps)
	{
		if (!IsPocket(Lamp->GetRelativeLocation()))
		{
			Lamp->SetIntensity(LampPower * LampScale);
		}
	}
}

void ACityGenerator::TickPower(float DeltaSeconds)
{
	if (!bPowerDrops)
	{
		return;
	}
	const float Before = DropTime;
	const float Begins = DropCalm + DropWarning;
	DropTime += DeltaSeconds;
	if (Before < DropCalm && DropTime >= DropCalm)
	{
		CityAudio::Play2D(GetWorld(), ECitySound::UnitDown, 0.5f);
	}
	if (DropTime >= Begins + DropSeconds)
	{
		DropTime = FMath::FRandRange(0.f, 35.f);
	}
	DropLevel = FMath::Clamp(FMath::Min(DropTime - Begins, Begins + DropSeconds - DropTime) / 1.2f, 0.f, 1.f);
	const bool bFlickers = DropTime >= DropCalm && DropTime < Begins;
	ScaleLamps(bFlickers ? (FMath::FRand() < 0.3f ? 0.3f : 1.f) : FMath::Lerp(1.f, 0.25f, DropLevel));
}

FVector ACityGenerator::GetGust(const FVector& At, bool bLow) const
{
	if (Hazard != EHazard::Wind || HazardLevel <= 0.f || IsPocket(At))
	{
		return FVector::ZeroVector;
	}
	const float Side = HazardCount % 2 == 0 ? 1.f : -1.f;
	float Force = GustSpeed * HazardLevel * (bLow ? 0.2f : 1.f);
	for (float D = 200.f; D <= 1000.f; D += 200.f)
	{
		const FCityCell* Upwind = Find(WorldToCell(At - FVector(0.f, Side * D, 0.f)));
		if (Upwind && Upwind->bWall && !Upwind->bCarved)
		{
			Force = 0.f;      // out of the wind
			break;
		}
	}
	return FVector(0.f, Side * Force, 0.f);
}

float ACityGenerator::GetFlood(const FVector& At) const
{
	return Hazard == EHazard::Tide && At.Z < 260.f && IsFloodable(WorldToCell(At)) ? HazardLevel : 0.f;
}

float ACityGenerator::GetSightScale(bool bLow) const
{
	if (Hazard == EHazard::Dark)
	{
		return FMath::Lerp(1.f, 0.42f, HazardLevel);
	}
	if (Hazard == EHazard::None)
	{
		return FMath::Lerp(1.f, 0.6f, DropLevel);
	}
	return Hazard == EHazard::Tide && bLow ? FMath::Lerp(1.f, 0.5f, HazardLevel) : 1.f;
}

bool ACityGenerator::BreakLamp(const FVector& From, const FVector& To, FVector& OutHead)
{
	bool bHit = false;
	for (UPointLightComponent* Lamp : Lamps)
	{
		// A lamp that is out is a light that is not visible.
		const FVector Head = Lamp->GetRelativeLocation() - FVector(0.f, 0.f, 10.f);
		if (Lamp->IsVisible() && !IsPocket(Head) && FMath::PointDistToSegment(Head, From, To) < 85.f)
		{
			Lamp->SetVisibility(false);
			BurstDebris(Head, 6, 260.f);
			OutHead = Head;
			bHit = true;
		}
	}
	return bHit;
}

TArray<FVector> ACityGenerator::ListBrokenLamps() const
{
	TArray<FVector> Spots;
	for (const UPointLightComponent* Lamp : Lamps)
	{
		if (!Lamp->IsVisible())
		{
			Spots.Add(Lamp->GetRelativeLocation());
		}
	}
	return Spots;
}

bool ACityGenerator::IsDarkAt(const FVector& At) const
{
	bool bDark = false;
	for (const UPointLightComponent* Lamp : Lamps)
	{
		if (FVector::Dist2D(Lamp->GetRelativeLocation(), At) < 1100.f)
		{
			if (Lamp->IsVisible())
			{
				return false;
			}
			bDark = true;
		}
	}
	return bDark;
}

float ACityGenerator::GetHearScale() const
{
	return Hazard == EHazard::Dark ? FMath::Lerp(1.f, 1.5f, HazardLevel) : 1.f;
}

float ACityGenerator::SecondsToFire(const FIntPoint& Cell) const
{
	const FCityCell* Data = Find(Cell);
	if (!Data || Data->Mark != TEXT('v') || Data->bFloorGone)
	{
		return 1000.f;
	}
	const float Now = FMath::Fmod(VentTime + (Cell.X * 7 + Cell.Y * 3) % 5 * 1.4f, VentPeriod);
	return FMath::Max(0.f, VentFires - Now);
}

void ACityGenerator::SetThud(float AtX, float Radius, float Seconds, float Shake)
{
	ThudX = AtX;
	ThudRadius = Radius;
	ThudTime = Seconds;
	Tremor = FMath::Max(Tremor, Shake);
}

bool ACityGenerator::IsStill() const
{
	return FindMarks(TEXT('k')).Num() > 0 && CountSwitches(false) == 0;
}

bool ACityGenerator::IsRoaring(const FVector& At) const
{
	if (FVector::Dist2D(At, LoudAt) < LoudRadius || (ThudTime > 0.f && FMath::Abs(At.X - ThudX) < ThudRadius))
	{
		return true;
	}
	const FIntPoint Middle = WorldToCell(At);
	for (int32 X = -2; X <= 2; ++X)
	{
		for (int32 Y = -2; Y <= 2; ++Y)
		{
			if (SecondsToFire(FIntPoint(Middle.X + X, Middle.Y + Y)) <= 0.f)
			{
				return true;
			}
		}
	}
	return false;
}

void ACityGenerator::TickVents(float DeltaSeconds)
{
	const APawn* Walker = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Jets.Num() == 0 || !Walker)
	{
		return;
	}
	VentTime += DeltaSeconds;
	SteamTime -= DeltaSeconds;
	// The nearest vents get a jet, ring by ring. A thin one is the warning.
	const FIntPoint Middle = WorldToCell(Walker->GetActorLocation());
	int32 Used = 0;
	int32 Lit = 0;
	for (int32 Ring = 0; Ring < 16 && Used < Jets.Num(); ++Ring)
	{
		for (int32 X = -Ring; X <= Ring && Used < Jets.Num(); ++X)
		{
			for (int32 Y = -Ring; Y <= Ring && Used < Jets.Num(); Y += FMath::Abs(X) == Ring ? 1 : FMath::Max(1, 2 * Ring))
			{
				const FIntPoint Cell(Middle.X + X, Middle.Y + Y);
				const float Wait = SecondsToFire(Cell);
				if (Wait > VentWarning)
				{
					continue;
				}
				const bool bFire = Wait <= 0.f;
				const float Tall = bFire ? FMath::FRandRange(620.f, 760.f) : 70.f + 90.f * (VentWarning - Wait);
				const float Broad = bFire ? 230.f : 60.f;
				const FVector At = CellToWorld(Cell);
				Jets[Used]->SetRelativeLocation(At + FVector(0.f, 0.f, Tall * 0.45f));
				Jets[Used]->SetRelativeScale3D(FVector(Broad, Broad, Tall) / 100.f);
				Jets[Used]->SetVisibility(true);
				++Used;
				if (bFire && Lit < JetLights.Num())
				{
					JetLights[Lit]->SetRelativeLocation(At + FVector(0.f, 0.f, 220.f));
					JetLights[Lit]->SetVisibility(true);
					++Lit;
				}
				if (bFire && Ring < 5 && SteamTime <= 0.f)
				{
					SteamTime = 1.f;
					CityAudio::PlayAt(GetWorld(), ECitySound::Steam, At, 0.7f, 2600.f);
				}
			}
		}
	}
	for (int32 i = Used; i < Jets.Num(); ++i)
	{
		Jets[i]->SetVisibility(false);
	}
	for (int32 i = Lit; i < JetLights.Num(); ++i)
	{
		JetLights[i]->SetVisibility(false);
	}
}

int32 ACityGenerator::TakeFind(const FVector& At, TCHAR Mark)
{
	for (FCityFind& Item : Finds)
	{
		if (Item.Mark == Mark && !Item.bTaken && FVector::Dist2D(Item.At, At) < 200.f && FMath::Abs(At.Z) < 300.f)
		{
			Item.bTaken = true;
			Item.Light->SetVisibility(false);
			if (Mark == TEXT('g'))
			{
				Item.Body->SetVisibility(false);
			}
			return Item.Index;
		}
	}
	return -1;
}

void ACityGenerator::AddDetail(int32 Row, int32 Col, FCityCell& Cell)
{
	if (Cell.IsGate())
	{
		return;
	}
	const FVector Base = CellToWorld(FIntPoint(Row, Col));
	const float Top = Cell.WallHeight;
	// Everything here starts above door height, so it never blocks a hole cut by the GBE.
	if (Rng.FRand() < 0.35f)
	{
		AddPiece(Base + FVector(0.f, 0.f, Rng.FRandRange(600.f, Top)), FVector(TileSize + 50.f, TileSize + 50.f, Rng.FRandRange(30.f, 110.f)), Rng.RandRange(0, 3), false);
	}
	if (Rng.FRand() < 0.3f)
	{
		const float Side = Rng.FRand() < 0.5f ? -1.f : 1.f;
		const float Length = Top - 500.f;
		AddPiece(Base + FVector(Rng.FRandRange(-150.f, 150.f), Side * 215.f, 500.f + Length * 0.5f), FVector(38.f, 38.f, Length), 1, false, true);
	}
}

void ACityGenerator::AddDistantCity()
{
	const float Length = Rows * TileSize;
	const int32 Blocks = 260 + Rows * 3;     // longer acts get more of it
	for (int32 i = 0; i < Blocks; ++i)
	{
		const float Side = Rng.FRand() < 0.5f ? -1.f : 1.f;
		const float Away = HalfCity + 1000.f + 60000.f * FMath::Square(Rng.FRand());
		const FVector Size(Rng.FRandRange(600.f, 6400.f), Rng.FRandRange(600.f, 5200.f), Rng.FRandRange(16000.f, 90000.f));
		const FVector Center(Rng.FRandRange(-9000.f, Length + 30000.f), Side * (Away + Size.Y * 0.5f), Rng.FRandRange(-16000.f, 16000.f));
		const int32 Shade = Rng.RandRange(0, 1);
		if (i % 11 == 0)
		{
			AddMega(TEXT("mega_shaft"), Center, FVector(Size.X, Size.X, Size.Z), Shade);
		}
		else if (Away < HalfCity + 16000.f)
		{
			AddMega(i % 2 ? TEXT("mega_tower") : TEXT("mega_stack"), Center, Size, Shade);
		}
		else
		{
			AddPiece(Center, Size, Shade, false, false, false);
		}
		if (i % 3 == 0)
		{
			// Ledges and spans that lead nowhere.
			AddPiece(FVector(Center.X, Center.Y, Rng.FRandRange(-6000.f, 9000.f)), FVector(Size.X * 1.5f, Size.Y * 1.8f, Rng.FRandRange(80.f, 420.f)), 1, false);
		}
	}
	// Spans as long as a city, crossing far overhead and far below, with shafts hanging from them.
	for (float X = 6000.f; X < Length; X += Rng.FRandRange(7000.f, 15000.f))
	{
		const bool bAbove = Rng.FRand() < 0.7f;
		const float Z = bAbove ? Rng.FRandRange(14000.f, 30000.f) : -Rng.FRandRange(5000.f, 16000.f);
		const float Deep = Rng.FRandRange(900.f, 3200.f);
		AddMega(TEXT("mega_span"), FVector(X, 0.f, Z), FVector(Rng.FRandRange(1200.f, 4200.f), 170000.f, Deep), 0);
		for (int32 i = 0; bAbove && i < 3; ++i)
		{
			const float Hang = Rng.FRandRange(3000.f, 9000.f);
			AddMega(TEXT("mega_shaft"), FVector(X, (Rng.FRand() < 0.5f ? -1.f : 1.f) * Rng.FRandRange(HalfCity, 40000.f), Z - Deep * 0.5f - Hang * 0.5f), FVector(1400.f, 1400.f, Hang), 1);
		}
	}
	// Arches over the whole City. Their feet stand outside the map.
	for (int32 Row = 14; Row < Rows; Row += 26)
	{
		AddMega(TEXT("mega_rib"), FVector(Row * TileSize, 0.f, 2600.f + 900.f * (Row % 3)), FVector(1500.f, HalfCity * 2.f + 5600.f, 17000.f), Row % 2);
	}
	// Rails for the trams, between the arches and above most walls. The tallest have them run through.
	for (int32 Row = 27; Row < Rows; Row += 26)
	{
		const float X = Row * TileSize;
		AddPiece(FVector(X, 0.f, TramHeight), FVector(260.f, 90000.f, 160.f), 0, false, false, false);
		AddPiece(FVector(X, 0.f, TramHeight + 150.f), FVector(90.f, 90000.f, 140.f), 0, false, false, false);
		for (const float Side : { -1.f, 1.f })
		{
			AddPiece(FVector(X + 260.f, Side * (HalfCity + 900.f), TramHeight - 9700.f), FVector(260.f, 420.f, 20000.f), 0, false, false, false);
		}
		TramLines.Add(X);
	}
	// Walls that close off the view ahead and behind.
	for (int32 i = 0; i < 40; ++i)
	{
		const bool bAhead = i % 2 == 0;
		const float X = bAhead ? Length + Rng.FRandRange(9000.f, 40000.f) : -Rng.FRandRange(3500.f, 16000.f);
		AddPiece(FVector(X, Rng.FRandRange(-24000.f, 24000.f), Rng.FRandRange(-9000.f, 9000.f)), FVector(Rng.FRandRange(800.f, 2500.f), Rng.FRandRange(2200.f, 9200.f), Rng.FRandRange(20000.f, 80000.f)), 0, false, false, false);
	}
	// Builders: huge machines that crawl along the far walls for ever.
	for (int32 i = 0; i < 10; ++i)
	{
		const float Side = i % 2 == 0 ? -1.f : 1.f;
		Builders.Add(AddBlock(FVector(i * 5200.f, Side * (HalfCity + 1600.f + 900.f * i), 900.f + 1300.f * i), FVector(1500.f + 420.f * i, 700.f + 160.f * i, 520.f + 130.f * i), 3, false));
	}
}

void ACityGenerator::AddLamp(const FVector& At)
{
	AddPiece(At + FVector(0.f, 0.f, 260.f), FVector(14.f, 14.f, 520.f), 1, false, true);
	UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetupAttachment(RootComponent);
	Lamp->SetRelativeLocation(At + FVector(0.f, 0.f, 545.f));
	Lamp->SetIntensityUnits(ELightUnits::Unitless);
	Lamp->SetIntensity(LampPower);
	Lamp->SetLightColor(FLinearColor(0.86f, 0.94f, 1.f));
	Lamp->SetAttenuationRadius(2400.f);
	Lamp->MaxDrawDistance = 11000.f;
	Lamp->MaxDistanceFadeRange = 2500.f;
	Lamp->RegisterComponent();
	Lamps.Add(Lamp);
}

/** The only plants in the City grow under the lamps where people live. */
void ACityGenerator::AddPlant(const FVector& At)
{
	UMaterialInstanceDynamic* Pot = CityLook::Paint(this, CityLook::ESurface::Metal, FLinearColor(0.08f, 0.082f, 0.086f));
	UMaterialInstanceDynamic* Leaf = CityLook::Paint(this, CityLook::ESurface::Leaf, FLinearColor(0.11f, 0.125f, 0.115f));
	if (UStaticMeshComponent* Stand = CityLook::AddModel(this, RootComponent, TEXT("prop_plant"), Pot))
	{
		Stand->SetRelativeLocation(At);
	}
	if (UStaticMeshComponent* Leaves = CityLook::AddModel(this, RootComponent, TEXT("prop_leaves"), Leaf))
	{
		Leaves->SetRelativeLocation(At);
	}
}

/** Smoke above the chimney and shimmering air around it. */
void ACityGenerator::AddStoveAir(const FVector& At)
{
	if (CityLook::Has(CityLook::ESurface::Smoke))
	{
		UMaterialInstanceDynamic* Smoke = CityLook::Paint(this, CityLook::ESurface::Smoke, FLinearColor(0.5f, 0.52f, 0.55f));
		Smoke->SetScalarParameterValue(TEXT("Density"), 0.05f);
		CityLook::AddShape(this, RootComponent, CityLook::EShape::Sphere, At + FVector(0.f, 0.f, 400.f), FVector(110.f, 110.f, 340.f), Smoke)->SetCastShadow(false);
	}
	if (CityLook::Has(CityLook::ESurface::Haze))
	{
		UMaterialInstanceDynamic* Air = CityLook::Paint(this, CityLook::ESurface::Haze, FLinearColor::White);
		CityLook::AddShape(this, RootComponent, CityLook::EShape::Sphere, At + FVector(0.f, 0.f, 130.f), FVector(150.f, 150.f, 230.f), Air)->SetCastShadow(false);
	}
}

void ACityGenerator::Puff(const FVector& At)
{
	if (!CityLook::Has(CityLook::ESurface::Smoke))
	{
		return;
	}
	if (Puffs.Num() < MaxPuffs)
	{
		FCityPuff New;
		New.Skin = CityLook::Paint(this, CityLook::ESurface::Smoke, FLinearColor(0.42f, 0.45f, 0.48f));
		New.Cloud = CityLook::AddShape(this, RootComponent, CityLook::EShape::Sphere, At, FVector(100.f), New.Skin);
		New.Cloud->SetCastShadow(false);
		Puffs.Add(New);
		NextPuff = Puffs.Num() - 1;
	}
	FCityPuff& Item = Puffs[NextPuff];
	NextPuff = (NextPuff + 1) % MaxPuffs;
	Item.Age = 0.f;
	Item.Cloud->SetWorldLocation(At);
	Item.Cloud->SetVisibility(true);
}

void ACityGenerator::TickPuffs(float DeltaSeconds)
{
	for (FCityPuff& Item : Puffs)
	{
		if (Item.Age >= PuffSeconds)
		{
			continue;
		}
		Item.Age += DeltaSeconds;
		Item.Cloud->SetRelativeScale3D(FVector(2.6f + 3.8f * FMath::Sqrt(Item.Age)));
		Item.Cloud->AddWorldOffset(FVector(0.f, 0.f, 22.f * DeltaSeconds));
		Item.Skin->SetScalarParameterValue(TEXT("Density"), 0.035f * FMath::Max(0.f, 1.f - Item.Age / PuffSeconds));
		if (Item.Age >= PuffSeconds)
		{
			Item.Cloud->SetVisibility(false);
		}
	}
}

void ACityGenerator::AddAsh(const FVector& At)
{
	const bool bSoft = CityLook::Has(CityLook::ESurface::Smoke);
	FCityAsh New;
	New.At = FVector(At.X, At.Y, FMath::Max(At.Z, 0.0) + 120.0);
	New.Skin = CityLook::Paint(this, bSoft ? CityLook::ESurface::Smoke : CityLook::ESurface::Cloth, FLinearColor(0.3f, 0.32f, 0.35f));
	for (int32 i = 0; i < 3; ++i)
	{
		UStaticMeshComponent* Ball = CityLook::AddShape(this, RootComponent, CityLook::EShape::Sphere, New.At, FVector(1.f), New.Skin);
		Ball->SetCastShadow(false);
		New.Balls.Add(Ball);
	}
	Ashes.Add(New);
}

void ACityGenerator::TickAsh(float DeltaSeconds)
{
	for (int32 i = Ashes.Num() - 1; i >= 0; --i)
	{
		FCityAsh& Item = Ashes[i];
		Item.Age += DeltaSeconds;
		const float Size = AshSize(Item.Age);
		for (int32 Ball = 0; Ball < Item.Balls.Num(); ++Ball)
		{
			const float Turn = Ball * 2.1f + Item.Age * 0.15f;
			Item.Balls[Ball]->SetWorldLocation(Item.At + FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0.15f * Ball) * (Size * 0.4f));
			// The shape is 100 across, and the balls together fill the radius that hides things.
			Item.Balls[Ball]->SetRelativeScale3D(FVector(FMath::Max(0.01f, Size * 0.0145f)));
		}
		Item.Skin->SetScalarParameterValue(TEXT("Density"), 0.05f);
		if (Item.Age >= AshSeconds)
		{
			for (UStaticMeshComponent* Ball : Item.Balls)
			{
				Ball->DestroyComponent();
			}
			Ashes.RemoveAt(i);
		}
	}
}

bool ACityGenerator::IsAshBetween(const FVector& Eye, const FVector& Body) const
{
	const FVector Way = Body - Eye;
	const double Length = FMath::Max(1.0, static_cast<double>(FVector::DotProduct(Way, Way)));
	for (const FCityAsh& Item : Ashes)
	{
		const double Part = FMath::Clamp(static_cast<double>(FVector::DotProduct(Item.At - Eye, Way)) / Length, 0.0, 1.0);
		if (FVector::Dist(Eye + Way * Part, Item.At) < AshSize(Item.Age))
		{
			return true;
		}
	}
	return false;
}

void ACityGenerator::Splash(const FVector& At, float Strength)
{
	// The floor material draws a spreading ring for each of the last four splashes.
	static const FName Names[] = { TEXT("Drop0"), TEXT("Drop1"), TEXT("Drop2"), TEXT("Drop3") };
	const FLinearColor Drop(static_cast<float>(At.X), static_cast<float>(At.Y), static_cast<float>(GetWorld()->GetTimeSeconds()), Strength);
	for (UMaterialInstanceDynamic* Shade : Shades)
	{
		Shade->SetVectorParameterValue(Names[NextDrop], Drop);
	}
	NextDrop = (NextDrop + 1) % 4;
}

/** Furnishes the act: props against walls, cables across gaps. Web/city.js uses the same rule, so both versions match. */
void ACityGenerator::AddProps(const CityActs::FAct& Act)
{
	const auto Roll = [](int32 Row, int32 Col, uint32 Salt)
	{
		return static_cast<int32>(((static_cast<uint32>(Row + 7) * 73856093u) ^ (static_cast<uint32>(Col + 3) * 19349663u) ^ ((Salt + 1u) * 83492791u)) % 1000u);
	};
	const auto IsSolid = [this](int32 Row, int32 Col)
	{
		const FCityCell* Data = Find(FIntPoint(Row, Col));
		return Data && (Data->bUnbreakable || Data->Mark == TEXT('#'));
	};
	TArray<FString> ActProps;
	FString(Act.Look.Props).ParseIntoArray(ActProps, TEXT(" "));
	const TArray<FString> PocketProps = { TEXT("bedroll"), TEXT("crate"), TEXT("stove") };
	const float Stone = Act.Look.Stone;
	UMaterialInstanceDynamic* Metal = CityLook::Paint(this, CityLook::ESurface::Metal, FLinearColor(0.1f * Stone, 0.1f * Stone, 0.106f * Stone));
	UMaterialInstanceDynamic* Soft = CityLook::Paint(this, CityLook::ESurface::Cloth, FLinearColor(0.08f * Stone, 0.08f * Stone, 0.085f * Stone));
	UMaterialInstanceDynamic* Black = CityLook::Paint(this, CityLook::ESurface::Cloth, FLinearColor(0.02f, 0.02f, 0.021f));

	for (int32 Row = 0; Row < Rows; ++Row)
	{
		if (!FString(Act.Lines[Row]).Contains(TEXT("@")))
		{
			continue;
		}
		for (int32 Col = 0; Col < CityActs::Width; ++Col)
		{
			const FCityCell* Cell = Find(FIntPoint(Row, Col));
			if (!Cell || !Cell->bFloor || Cell->Mark == TEXT('#') || Cell->IsGate() || Cell->bCover)
			{
				continue;
			}
			const FVector Base = CellToWorld(FIntPoint(Row, Col));
			if (IsSolid(Row, Col - 1) && Roll(Row, Col, 0) < (Cell->bPocket ? 350 : 170))
			{
				int32 End = Col;
				while (End < CityActs::Width && !IsSolid(Row, End))
				{
					++End;
				}
				const int32 Span = End - Col;
				if (Span <= 9)
				{
					const FVector At(Base.X + Roll(Row, Col, 1) % 200 - 100, Base.Y + (Span - 1) * 0.5f * TileSize, 560.f + Roll(Row, Col, 2) % 260);
					AddProp(TEXT("prop_cable"), Black, FTransform(FRotator::ZeroRotator, At, FVector(1.f, static_cast<float>(Span), 1.f)));
				}
			}

			const bool bPlain = Cell->Mark == TEXT('.') || Cell->Mark == TEXT('h') || Cell->Mark == TEXT('s');
			if (!bPlain || Roll(Row, Col, 3) >= (Cell->bPocket ? 520 : 480))
			{
				continue;
			}
			struct FSide { int32 Row; int32 Col; float Yaw; };
			for (const FSide& Side : { FSide{ 1, 0, 180.f }, FSide{ -1, 0, 0.f }, FSide{ 0, 1, -90.f }, FSide{ 0, -1, 90.f } })
			{
				if (!IsSolid(Row + Side.Row, Col + Side.Col))
				{
					continue;
				}
				const TArray<FString>& Set = Cell->bPocket ? PocketProps : ActProps;
				if (Set.Num() > 0)
				{
					const FString& Kind = Set[Roll(Row, Col, 4) % Set.Num()];
					const bool bSoft = Kind == TEXT("bedroll") || Kind == TEXT("rubble") || Kind == TEXT("growth");
					const FTransform Where(FRotator(0.f, Side.Yaw, 0.f), Base + FVector(Side.Row * 168.f, Side.Col * 168.f, 0.f), FVector(1.f));
					const FCityPiece Prop = AddProp(FString(TEXT("prop_")) + Kind, bSoft ? Soft : Metal, Where);
					if (Prop.IsSet())
					{
						if (Kind == TEXT("stove"))
						{
							AddStoveAir(Base + FVector(Side.Row * 168.f, Side.Col * 168.f, 0.f));
						}
						FindMutable(FIntPoint(Row + Side.Row, Col + Side.Col))->Props.Add(Prop);
					}
				}
				break;
			}
		}
	}
}

UMaterialInstanceDynamic* ACityGenerator::GetWindowSkin()
{
	if (!WindowSkin)
	{
		WindowSkin = CityLook::Paint(this, CityLook::ESurface::Light, FLinearColor(0.62f, 0.74f, 0.73f));
	}
	return WindowSkin;
}

FCityPiece ACityGenerator::AddCladding(const FString& Name, int32 Shade, const FTransform& Where)
{
	const bool bLit = Name.EndsWith(TEXT("_glow"));
	UStaticMesh* Mesh = !bLit || CityLook::Has(CityLook::ESurface::Light) ? CityLook::Model(Name) : nullptr;
	if (!Mesh)
	{
		return FCityPiece();
	}
	// One batch for every 8 rows by 10 columns, so that only the ones near the camera cost anything.
	const FVector At = Where.GetLocation();
	const int32 Row = FMath::Max(0, static_cast<int32>(FMath::FloorToInt(At.X / TileSize / 8.f)));
	const int32 Col = static_cast<int32>(FMath::FloorToInt((At.Y / TileSize + MidCol) / 10.f));
	const FString Key = FString::Printf(TEXT("%s|%d|%d|%d"), *Name, Shade, Row, Col);
	const bool bNew = !BatchNames.Find(Key);
	const bool bShadow = Name == TEXT("high_ledge") || Name == TEXT("high_boxes") || Name == TEXT("high_mains") || Name == TEXT("truss_piece");
	const FCityPiece Piece = AddToBatch(Key, Mesh, bLit ? GetWindowSkin() : Trims[Shade].Get(), false, bShadow, Where);
	if (bNew)
	{
		UInstancedStaticMeshComponent* Drawn = Batches[Piece.Batch].Mesh;
		Drawn->ComponentTags.Add(bLit || Name == TEXT("truss_piece") ? TEXT("Far") : TEXT("Near"));
		Drawn->SetCullDistances(0, 9000);
		Cladding.Add(Drawn);
	}
	return Piece;
}

/** A piece at walking height, taller ones above it, a lip at every drop. The same rule runs in the browser version (clothe in Web/city.js). */
void ACityGenerator::AddSkin(const CityActs::FAct& Act)
{
	const auto Roll = [](int32 Row, int32 Col, uint32 Salt)
	{
		return static_cast<int32>(((static_cast<uint32>(Row + 7) * 73856093u) ^ (static_cast<uint32>(Col + 3) * 19349663u) ^ ((Salt + 1u) * 83492791u)) % 1000u);
	};
	const auto WallAt = [this](int32 Row, int32 Col)
	{
		FCityCell* Data = FindMutable(FIntPoint(Row, Col));
		return Data && Data->Wall.IsSet() ? Data : nullptr;
	};
	const auto Put = [this](const FString& Name, int32 Shade, const FVector& At, float Yaw, float Tall)
	{
		return AddCladding(Name, Shade, FTransform(FRotator(0.f, Yaw, 0.f), At, FVector(1.f, 1.f, Tall)));
	};
	static const TCHAR* const Faces[] = { TEXT("face_plate"), TEXT("face_door"), TEXT("face_pipes"), TEXT("face_duct"), TEXT("face_ribs"), TEXT("face_conduit") };
	static const TCHAR* const Highs[] = { TEXT("high_frames"), TEXT("high_slots"), TEXT("high_louvres"), TEXT("high_ledge"), TEXT("high_mains"), TEXT("high_boxes") };
	struct FSide { int32 Row; int32 Col; float Yaw; };
	static const FSide Sides[] = { { 1, 0, 180.f }, { -1, 0, 0.f }, { 0, 1, -90.f }, { 0, -1, 90.f } };

	for (int32 Row = 0; Row < Rows; ++Row)
	{
		const bool bRoom = FString(Act.Lines[Row]).Contains(TEXT("@"));
		for (int32 Col = 0; Col < CityActs::Width; ++Col)
		{
			const FCityCell& Cell = Cells[Row * CityActs::Width + Col];
			const FVector Base = CellToWorld(FIntPoint(Row, Col));
			if (Cell.bCover)
			{
				Put(TEXT("cover_skin"), 3, Base, 0.f, 1.f);
			}
			if (Cell.bWall && !Cell.IsGate())
			{
				continue;
			}
			for (int32 k = 0; k < 4; ++k)
			{
				const FSide& Side = Sides[k];
				const FVector At = Base + FVector(Side.Row * 200.f, Side.Col * 200.f, 0.f);
				FCityCell* Wall = WallAt(Row + Side.Row, Col + Side.Col);
				if (!Wall)
				{
					// A drop: the lip hangs on the floor's edge and faces out over it.
					const FCityCell* Next = Find(FIntPoint(Row + Side.Row, Col + Side.Col));
					if (Cell.bFloor && Next && Next->Mark == TEXT(' '))
					{
						Put(TEXT("edge_lip"), 2, At, Side.Yaw + 180.f, 1.f);
					}
					continue;
				}
				const auto Hang = [&Put, Wall, &At, &Side](const FString& Name, float Z, float Tall)
				{
					const FCityPiece Piece = Put(Name, Wall->Shade, At + FVector(0.f, 0.f, Z), Side.Yaw, Tall);
					if (Piece.IsSet())
					{
						Wall->Props.Add(Piece);
					}
				};
				const int32 Salted = Row * 5 + k;
				const float Top = Wall->WallHeight;
				if (Cell.bFloor && Roll(Salted, Col, 6) < 860)
				{
					Hang(Faces[Roll((Row / 3) * 3 + k, Col / 2, 7) < 400 ? 0 : Roll(Salted, Col, 8) % 6], 0.f, 1.f);
				}
				const int32 Kind = Roll((Row / 4) * 5 + k, Col / 4, 9) % 6;
				float Z = 400.f;
				for (int32 i = 0; Z + 500.f < FMath::Min(Top, 3300.f); ++i, Z += 700.f)
				{
					if (Roll(Salted, Col, 20 + i) >= 780)
					{
						continue;
					}
					const int32 Storey = Roll(Salted, Col, 30 + i) < 640 ? Kind : Roll(Salted, Col, 40 + i) % 6;
					const float Tall = FMath::Min(1.f, (Top - Z) / 700.f);
					Hang(Highs[Storey], Z, Tall);
					if (Storey == 1)
					{
						Hang(TEXT("high_slots_glow"), Z, Tall);
					}
				}
				if (Top < 3300.f)
				{
					Hang(TEXT("high_top"), Top - 4.f, 1.f);
				}
			}
			if (bRoom && Cell.bFloor && !Cell.bWall && Row % 5 == 2 && WallAt(Row, Col - 1))
			{
				// Steel across the street.
				int32 End = Col;
				while (End < CityActs::Width && !WallAt(Row, End))
				{
					++End;
				}
				if (End - Col <= 12 && End < CityActs::Width && Roll(Row, Col, 11) < 620)
				{
					for (int32 q = Col; q < End; ++q)
					{
						Put(TEXT("truss_piece"), 1, FVector(Base.X, (q - MidCol) * TileSize, 820.f + Roll(Row, Col, 12) % 420), 0.f, 1.f);
					}
				}
			}
		}
	}
}

void ACityGenerator::AddLighting(const CityActs::FLook& ActLook)
{
	// The light that casts shadows, in four cascades: sharp near the player, softer far away. Its beams show in the haze.
	UDirectionalLightComponent* Sun = NewObject<UDirectionalLightComponent>(this);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetupAttachment(RootComponent);
	Sun->SetRelativeRotation(FRotator(-58.f, 35.f, 0.f));
	Sun->SetIntensity(0.9f * FMath::Lerp(1.f, ActLook.Haze, 0.7f));
	Sun->SetLightColor(FLinearColor(0.8f, 0.9f, 1.f));
	Sun->SetCastShadows(true);
	Sun->DynamicShadowDistanceMovableLight = 14000.f;
	Sun->DynamicShadowCascades = 4;
	Sun->CascadeDistributionExponent = 2.5f;
	Sun->bCastVolumetricShadow = true;
	Sun->VolumetricScatteringIntensity = 3.f;
	Sun->bEnableLightShaftBloom = true;
	Sun->BloomScale = 0.06f;
	Sun->RegisterComponent();

	// A faint fill without shadows, so nothing goes fully black.
	UDirectionalLightComponent* Sky = NewObject<UDirectionalLightComponent>(this);
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->SetupAttachment(RootComponent);
	Sky->SetRelativeRotation(FRotator(-68.f, 35.f, 0.f));
	Sky->SetIntensity(0.28f * FMath::Lerp(1.f, ActLook.Haze, 0.7f));
	Sky->SetLightColor(FLinearColor(0.8f, 0.9f, 1.f));
	Sky->SetCastShadows(false);
	Sky->VolumetricScatteringIntensity = 0.f;     // the haze takes one directional light, and that is the sun
	Sky->RegisterComponent();
	Suns.Reset();
	Suns.Add(Sun);
	Suns.Add(Sky);
	SunPower[0] = Sun->Intensity;
	SunPower[1] = Sky->Intensity;

	FogActor = GetWorld()->SpawnActor<AExponentialHeightFog>();
	if (FogActor)
	{
		UExponentialHeightFogComponent* Fog = FogActor->GetComponent();
		Fog->SetFogDensity(0.05f * ActLook.Thickness);
		Fog->SetFogHeightFalloff(0.001f);
		Fog->SetFogInscatteringColor(FLinearColor(0.05f, 0.056f, 0.064f) * ActLook.Haze);
		Fog->SetFogMaxOpacity(1.f);
		Fog->SetStartDistance(500.f);
		Fog->SetVolumetricFog(true);
		Fog->SetVolumetricFogExtinctionScale(1.6f);
	}

	Look = NewObject<UPostProcessComponent>(this);
	Look->SetupAttachment(RootComponent);
	Look->bUnbound = true;
	FPostProcessSettings& S = Look->Settings;
	S.bOverride_ColorSaturation = true;
	S.ColorSaturation = FVector4(0.f, 0.f, 0.f, 1.f);       // monochrome
	S.bOverride_ColorContrast = true;
	S.ColorContrast = FVector4(1.16f, 1.16f, 1.16f, 1.f);
	S.bOverride_ColorGain = true;
	S.ColorGain = FVector4(0.96f, 1.f, 1.05f, 1.f);         // faint cold tint
	S.bOverride_AutoExposureMinBrightness = true;
	S.bOverride_AutoExposureMaxBrightness = true;
	SetBrightness(5);
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = 0.7f;
	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = 1.1f;
	S.bOverride_FilmGrainIntensity = true;
	S.FilmGrainIntensity = 0.35f;
	S.bOverride_MotionBlurAmount = true;
	S.bOverride_MotionBlurMax = true;
	S.MotionBlurMax = 4.f;
	S.bOverride_ReflectionMethod = true;
	S.bOverride_DynamicGlobalIlluminationMethod = true;
	S.bOverride_ScreenSpaceReflectionIntensity = true;
	S.ScreenSpaceReflectionIntensity = 100.f;
	S.bOverride_ScreenSpaceReflectionMaxRoughness = true;
	S.ScreenSpaceReflectionMaxRoughness = 0.4f;
	SetQuality(1);
	Look->RegisterComponent();
}

void ACityGenerator::SetQuality(int32 Level)
{
	if (Look)
	{
		// Epic uses Lumen for light and reflections. Medium and High reflect only what is on screen. Low does neither.
		FPostProcessSettings& S = Look->Settings;
		S.ReflectionMethod = Level >= 3 ? EReflectionMethod::Lumen : (Level >= 1 ? EReflectionMethod::ScreenSpace : EReflectionMethod::None);
		S.DynamicGlobalIlluminationMethod = Level >= 3 ? EDynamicGlobalIlluminationMethod::Lumen : EDynamicGlobalIlluminationMethod::None;
		S.MotionBlurAmount = Level >= 2 ? 0.4f : 0.f;
	}
	// How far away the walls wear their skin. The plain walls behind it are always drawn.
	const int32 Reach = Level >= 3 ? 12000 : (Level == 2 ? 8000 : (Level == 1 ? 4800 : 3000));
	for (UInstancedStaticMeshComponent* Drawn : Cladding)
	{
		const int32 Far = Drawn->ComponentHasTag(TEXT("Far")) ? Reach * 2 : Reach;
		Drawn->SetCullDistances(Far - 600, Far);
	}
	// Shadows from every lamp are beautiful and slow.
	for (UPointLightComponent* Lamp : Lamps)
	{
		Lamp->SetCastShadows(Level >= 2);
	}
}

void ACityGenerator::SetBrightness(int32 Level)
{
	if (Look)
	{
		// Lower exposure values make a brighter picture.
		const float Offset = (5 - Level) * 0.3f;
		Look->Settings.AutoExposureMinBrightness = -0.5f + Offset;
		Look->Settings.AutoExposureMaxBrightness = 0.5f + Offset;
	}
}

void ACityGenerator::Destroyed()
{
	if (IsValid(FogActor))
	{
		FogActor->Destroy();
	}
	Super::Destroyed();
}

// ---------------------------------------------------------------- grid

FIntPoint ACityGenerator::WorldToCell(const FVector& At) const
{
	return FIntPoint(static_cast<int32>(FMath::RoundToInt(At.X / TileSize)), static_cast<int32>(FMath::RoundToInt(At.Y / TileSize)) + MidCol);
}

FVector ACityGenerator::CellToWorld(const FIntPoint& Cell) const
{
	return FVector(Cell.X * TileSize, (Cell.Y - MidCol) * TileSize, 0.f);
}

const FCityCell* ACityGenerator::Find(const FIntPoint& Cell) const
{
	const bool bInside = Cell.X >= 0 && Cell.X < Rows && Cell.Y >= 0 && Cell.Y < CityActs::Width;
	const int32 Index = Cell.X * CityActs::Width + Cell.Y;
	return bInside && Cells.IsValidIndex(Index) ? &Cells[Index] : nullptr;
}

FCityCell* ACityGenerator::FindMutable(const FIntPoint& Cell)
{
	return const_cast<FCityCell*>(Find(Cell));
}

const TArray<FIntPoint>& ACityGenerator::FindMarks(TCHAR Mark) const
{
	static const TArray<FIntPoint> None;
	const TArray<FIntPoint>* Found = Marks.Find(Mark);
	return Found ? *Found : None;
}

bool ACityGenerator::IsWalkable(const FIntPoint& Cell, bool bForUnit) const
{
	const FCityCell* Data = Find(Cell);
	return Data && Data->bFloor && !Data->bFloorGone && !Data->bCover && (!Data->bWall || Data->bCarved) && !(bForUnit && Data->bPocket);
}

bool ACityGenerator::IsPocket(const FVector& At) const
{
	const FCityCell* Data = Find(WorldToCell(At));
	return Data && Data->bPocket;
}

FIntPoint ACityGenerator::NearestWalkable(const FIntPoint& Cell) const
{
	for (int32 Radius = 0; Radius < 6; ++Radius)
	{
		for (int32 X = -Radius; X <= Radius; ++X)
		{
			for (int32 Y = -Radius; Y <= Radius; ++Y)
			{
				const FIntPoint Near(Cell.X + X, Cell.Y + Y);
				if (FMath::Max(FMath::Abs(X), FMath::Abs(Y)) == Radius && IsWalkable(Near, true))
				{
					return Near;
				}
			}
		}
	}
	return Cell;
}

bool ACityGenerator::HasLineOnGrid(const FVector& A, const FVector& B) const
{
	const FVector Along = (B - A).GetSafeNormal2D();
	const FVector Side(-Along.Y * 110.f, Along.X * 110.f, 0.f);
	const float Length = FVector::Dist2D(A, B);
	for (float D = 0.f; D <= Length; D += 80.f)
	{
		const FVector P = A + Along * D;
		if (!IsWalkable(WorldToCell(P + Side), true) || !IsWalkable(WorldToCell(P - Side), true))
		{
			return false;
		}
	}
	return true;
}

bool ACityGenerator::FindPath(const FVector& From, const FVector& To, TArray<FVector>& OutPath) const
{
	OutPath.Reset();
	const FIntPoint Start = WorldToCell(From);
	const FIntPoint Goal = NearestWalkable(WorldToCell(To));
	if (!Find(Start) || !IsWalkable(Goal, true))
	{
		return false;
	}

	// Breadth-first search. The grid is about fifteen thousand tiles, and only units near the player search it.
	TArray<int32> Parent;
	Parent.Init(-1, Cells.Num());
	TArray<FIntPoint> Queue;
	Queue.Add(Start);
	Parent[Start.X * CityActs::Width + Start.Y] = Start.X * CityActs::Width + Start.Y;
	const FIntPoint Steps[] = { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) };
	for (int32 Head = 0; Head < Queue.Num(); ++Head)
	{
		const FIntPoint Cell = Queue[Head];
		if (Cell == Goal)
		{
			break;
		}
		for (const FIntPoint& Step : Steps)
		{
			const FIntPoint Next(Cell.X + Step.X, Cell.Y + Step.Y);
			const int32 Index = Next.X * CityActs::Width + Next.Y;
			if (IsWalkable(Next, true) && Parent[Index] < 0)
			{
				Parent[Index] = Cell.X * CityActs::Width + Cell.Y;
				Queue.Add(Next);
			}
		}
	}

	int32 Index = Goal.X * CityActs::Width + Goal.Y;
	if (Parent[Index] < 0)
	{
		return false;
	}
	TArray<FVector> Route;
	while (Parent[Index] != Index)
	{
		Route.Insert(CellToWorld(FIntPoint(Index / CityActs::Width, Index % CityActs::Width)), 0);
		Index = Parent[Index];
	}

	// Skip corners that can be walked in a straight line.
	FVector Here(From.X, From.Y, 0.f);
	int32 i = 0;
	while (i < Route.Num())
	{
		int32 Far = i;
		while (Far + 1 < Route.Num() && HasLineOnGrid(Here, Route[Far + 1]))
		{
			++Far;
		}
		OutPath.Add(Route[Far]);
		Here = Route[Far];
		i = Far + 1;
	}
	return true;
}

void ACityGenerator::Explore(const FVector& At)
{
	const FIntPoint Center = WorldToCell(At);
	for (int32 X = -2; X <= 2; ++X)
	{
		for (int32 Y = -2; Y <= 2; ++Y)
		{
			if (FCityCell* Cell = FindMutable(FIntPoint(Center.X + X, Center.Y + Y)))
			{
				Cell->bExplored = true;
			}
		}
	}
}

// ---------------------------------------------------------------- damage

void ACityGenerator::PlaceWall(const FIntPoint& Cell, FCityCell& Data)
{
	if (!Data.Gate && !Data.Wall.IsSet())
	{
		return;
	}
	const FVector Base = CellToWorld(Cell);
	const bool bGone = Data.bCarved && Data.IsGate();
	const float Bottom = Data.bCarved ? DoorHeight : (Data.IsGate() ? 0.f : (Data.bUnbreakable ? -FoundationDepth : -FloorThickness));
	const float Height = Data.WallHeight - Bottom;
	// An open gate waits under the floor.
	const float Drop = Data.IsGate() && !Data.bWall ? GateHeight + FloorThickness + 10.f : 0.f;
	const FVector Middle = Base + FVector(0.f, 0.f, Bottom + Height * 0.5f - Drop);
	const FVector Scale = FVector(TileSize, TileSize, Height) / 100.f;
	for (const FCityPiece& Prop : Data.Props)
	{
		ShowPiece(Prop, !Data.bCarved);
	}
	if (!Data.Gate)
	{
		MovePiece(Data.Wall, FTransform(FRotator::ZeroRotator, Middle, Scale));
		return;
	}
	Data.Gate->SetRelativeLocation(Middle);
	Data.Gate->SetRelativeScale3D(Scale);
	Data.Gate->SetVisibility(!bGone);
	Data.Gate->SetCollisionEnabled(bGone ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
}

bool ACityGenerator::IsSeal(const FIntPoint& Cell) const
{
	const auto MarkAt = [this, &Cell](int32 Col)
	{
		const FCityCell* Data = Find(FIntPoint(Cell.X, Col));
		return Data ? Data->Mark : TEXT(' ');
	};
	int32 Left = Cell.Y;
	int32 Right = Cell.Y;
	while (MarkAt(Left) == TEXT('#'))
	{
		--Left;
	}
	while (MarkAt(Right) == TEXT('#'))
	{
		++Right;
	}
	return Right - Left == 4 && MarkAt(Left) == TEXT('@') && MarkAt(Right) == TEXT('@');
}

FVector ACityGenerator::CarveBeam(const FVector& Start, const FVector& Direction, float Length)
{
	int32 Walls = 0;
	int32 Floors = 0;
	bCutSeal = false;
	for (float D = 0.f; D < Length; D += 40.f)
	{
		const FVector P = Start + Direction * D;
		const FIntPoint Cell = WorldToCell(P);
		FCityCell* Data = FindMutable(Cell);
		if (P.Z < -1400.f)
		{
			return P;
		}
		if (!Data)
		{
			continue;
		}
		if (Data->bWall && !Data->bCarved && P.Z > 0.f && P.Z < Data->WallHeight)
		{
			if (Data->bUnbreakable || P.Z > 750.f || Walls >= MaxWallsPerShot)
			{
				BurstDebris(P, 14, 260.f);
				return P;
			}
			++Walls;
			Data->bCarved = true;
			bCutSeal |= IsSeal(Cell);
			PlaceWall(Cell, *Data);
			BurstDebris(CellToWorld(Cell) + FVector(0.f, 0.f, 200.f), 16, 520.f);
		}
		if (Data->bFloor && !Data->bFloorGone && P.Z <= 0.f && P.Z > -FloorThickness)
		{
			if (Floors >= MaxFloorsPerShot || Data->bWall)
			{
				return P;
			}
			++Floors;
			Data->bFloorGone = true;
			ShowPiece(Data->Floor, false);
			BurstDebris(CellToWorld(Cell), 16, 420.f);
		}
	}
	return Start + Direction * Length;
}

void ACityGenerator::Restore()
{
	for (UPointLightComponent* Lamp : Lamps)
	{
		Lamp->SetVisibility(true);
	}
	Shift = EShift::Off;
	ShiftTime = 0.f;
	ShutGroup = TEXT('b');
	HazardTime = 0.f;       // a new try starts in the calm
	HazardCount = 0;
	for (FCityFind& Item : Finds)
	{
		if (Item.Mark == TEXT('g') && Item.bTaken)
		{
			Item.bTaken = false;
			Item.Body->SetVisibility(true);
			Item.Light->SetVisibility(true);
		}
	}
	for (int32 i = 0; i < Cells.Num(); ++i)
	{
		FCityCell& Cell = Cells[i];
		if (Cell.IsGate())
		{
			Cell.bWall = Cell.Mark == ShutGroup || Cell.Mark == TEXT('d');
		}
		if (Cell.bFloorGone)
		{
			Cell.bFloorGone = false;
			ShowPiece(Cell.Floor, true);
		}
		if (Cell.bCarved || Cell.IsGate())
		{
			Cell.bCarved = false;
			PlaceWall(FIntPoint(i / CityActs::Width, i % CityActs::Width), Cell);
		}
	}
	OpenSwitchDoors();
}

void ACityGenerator::BurstDebris(const FVector& At, int32 Count, float Speed)
{
	for (int32 i = 0; i < Count && Debris.Num() > 0; ++i)
	{
		FCityDebris& Item = Debris[NextDebris];
		NextDebris = (NextDebris + 1) % Debris.Num();
		Item.Life = FMath::FRandRange(1.5f, 3.f);
		Item.Velocity = FMath::VRand() * Speed;
		Item.Piece->SetWorldLocationAndRotation(At + FMath::VRand() * 140.f, FMath::VRand().Rotation());
		Item.Piece->SetVisibility(true);
	}
}

bool ACityGenerator::IsNearLockedDoor(const FVector& At, float Radius) const
{
	for (const FIntPoint& Cell : FindMarks(TEXT('d')))
	{
		const FCityCell* Data = Find(Cell);
		if (Data->bWall && !Data->bCarved && FVector::Dist2D(CellToWorld(Cell), At) < Radius)
		{
			return true;
		}
	}
	return false;
}

void ACityGenerator::OpenDoors(const FVector& At, float Radius)
{
	for (const FIntPoint& Cell : FindMarks(TEXT('d')))
	{
		FCityCell* Data = FindMutable(Cell);
		if (Data->bWall && FVector::Dist2D(CellToWorld(Cell), At) < Radius)
		{
			Data->bWall = false;
			PlaceWall(Cell, *Data);
			BurstDebris(CellToWorld(Cell) + FVector(0.f, 0.f, 200.f), 10, 120.f);
			CityAudio::PlayAt(GetWorld(), ECitySound::Impact, CellToWorld(Cell), 0.7f, 3000.f);
		}
	}
}

// ---------------------------------------------------------------- the shifting City

void ACityGenerator::BeginShifting()
{
	if (Shift == EShift::Off)
	{
		Shift = EShift::Warning;
		ShiftTime = 0.f;
		CityAudio::Play2D(GetWorld(), ECitySound::Rumble, 0.9f);
	}
}

bool ACityGenerator::IsGateOccupied(TCHAR Group) const
{
	TArray<const AActor*> Bodies;
	Bodies.Add(UGameplayStatics::GetPlayerPawn(this, 0));
	for (TActorIterator<ASafeguardUnit> It(GetWorld()); It; ++It)
	{
		Bodies.Add(*It);
	}
	for (const FIntPoint& Cell : FindMarks(Group))
	{
		for (const AActor* Body : Bodies)
		{
			if (Body && FVector::Dist2D(Body->GetActorLocation(), CellToWorld(Cell)) < 340.f)
			{
				return true;
			}
		}
	}
	return false;
}

void ACityGenerator::PlaceGates(TCHAR Group, float ShutAmount)
{
	for (const FIntPoint& Cell : FindMarks(Group))
	{
		if (FCityCell* Data = FindMutable(Cell))
		{
			const float Drop = (GateHeight + FloorThickness + 10.f) * (1.f - ShutAmount);
			Data->Gate->SetRelativeLocation(CellToWorld(Cell) + FVector(0.f, 0.f, GateHeight * 0.5f - Drop));
		}
	}
}

void ACityGenerator::TickShift(float DeltaSeconds)
{
	const TCHAR Opening = ShutGroup;
	const TCHAR Closing = ShutGroup == TEXT('a') ? TEXT('b') : TEXT('a');
	float WantTremor = 0.f;
	ShiftTime += DeltaSeconds;

	switch (Shift)
	{
	case EShift::Resting:
		if (ShiftTime > RestingSeconds)
		{
			Shift = EShift::Warning;
			ShiftTime = 0.f;
			CityAudio::Play2D(GetWorld(), ECitySound::Rumble, 0.9f);
		}
		break;

	case EShift::Warning:
		WantTremor = 0.45f;
		DustTime -= DeltaSeconds;
		if (DustTime <= 0.f)
		{
			// Dust falls exactly where a wall is about to move.
			DustTime = 0.12f;
			for (const TCHAR Group : { Opening, Closing })
			{
				for (const FIntPoint& Cell : FindMarks(Group))
				{
					BurstDebris(CellToWorld(Cell) + FVector(FMath::FRandRange(-180.f, 180.f), FMath::FRandRange(-180.f, 180.f), 800.f), 1, 20.f);
				}
			}
		}
		// The wall waits for anyone standing in the gap, so nobody is crushed.
		if (ShiftTime > WarningSeconds && !IsGateOccupied(Closing))
		{
			Shift = EShift::Moving;
			ShiftTime = 0.f;
			for (const FIntPoint& Cell : FindMarks(Closing))
			{
				FCityCell* Data = FindMutable(Cell);
				Data->bWall = true;
				Data->bCarved = false;
				PlaceWall(Cell, *Data);
			}
			PlaceGates(Closing, 0.f);
		}
		break;

	case EShift::Moving:
	{
		WantTremor = 1.f;
		const float Alpha = FMath::Clamp(ShiftTime / MovingSeconds, 0.f, 1.f);
		PlaceGates(Closing, Alpha);
		PlaceGates(Opening, 1.f - Alpha);
		if (Alpha >= 1.f)
		{
			for (const FIntPoint& Cell : FindMarks(Opening))
			{
				FCityCell* Data = FindMutable(Cell);
				Data->bWall = false;
				Data->bCarved = false;
				PlaceWall(Cell, *Data);
			}
			ShutGroup = Closing;
			Shift = EShift::Resting;
			ShiftTime = 0.f;
			CityAudio::Play2D(GetWorld(), ECitySound::Impact, 1.f);
		}
		break;
	}

	default:
		break;
	}
	Tremor = FMath::FInterpTo(Tremor, WantTremor, DeltaSeconds, 3.f);
}

void ACityGenerator::TickDebris(float DeltaSeconds)
{
	for (FCityDebris& Item : Debris)
	{
		if (Item.Life <= 0.f)
		{
			continue;
		}
		Item.Life -= DeltaSeconds;
		Item.Velocity.Z -= 700.f * DeltaSeconds;
		Item.Piece->AddWorldOffset(Item.Velocity * DeltaSeconds);
		if (Item.Life <= 0.f)
		{
			Item.Piece->SetVisibility(false);
		}
	}
}

void ACityGenerator::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;
	ThudTime -= DeltaSeconds;
	TickShift(DeltaSeconds);
	TickDebris(DeltaSeconds);
	TickPuffs(DeltaSeconds);
	TickAsh(DeltaSeconds);
	TickHazard(DeltaSeconds);
	TickPower(DeltaSeconds);
	TickVents(DeltaSeconds);
	// When the last switch is thrown the builders stop. All but one.
	const bool bStill = IsStill();
	for (int32 i = 0; i < Builders.Num(); ++i)
	{
		if (bStill && i > 0)
		{
			break;
		}
		// Slow travel along the City, then back again.
		const float Travel = Rows * TileSize;
		const float Along = FMath::Abs(FMath::Fmod(Clock * (90.f + 25.f * i) + i * 5200.f, Travel * 2.f) - Travel);
		FVector At = Builders[i]->GetRelativeLocation();
		At.X = Along;
		Builders[i]->SetRelativeLocation(At);
	}
}
