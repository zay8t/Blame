#include "CityGenerator.h"
#include "CityAudio.h"
#include "CityLook.h"
#include "SafeguardUnit.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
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
	constexpr int32 MaxFloorsPerShot = 2;
	constexpr int32 MidCol = CityActs::Width / 2;
	constexpr float HalfCity = CityActs::Width * 200.f;   // half the width of the map
	constexpr float HideDepth = 90000.f;    // hidden blocks wait this far down. A scale of zero would upset the physics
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
	}

	Cells.SetNum(Rows * CityActs::Width);
	for (int32 Row = 0; Row < Rows; ++Row)
	{
		const FString Line(Act.Lines[Row]);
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
			if (Cell.Mark == TEXT('g') || Cell.Mark == TEXT('i'))
			{
				AddFind(Cell.Mark, Marks[Cell.Mark].Num() - 1, Base);
			}
		}
	}

	MarkShafts();
	AddFoundations(Act);
	AddDistantCity();
	AddProps(Act);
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
	return FIntPoint(FMath::RoundToInt(At.X / TileSize), FMath::RoundToInt(At.Y / TileSize) + MidCol);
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

FVector ACityGenerator::CarveBeam(const FVector& Start, const FVector& Direction, float Length)
{
	int32 Walls = 0;
	int32 Floors = 0;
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
	Shift = EShift::Off;
	ShiftTime = 0.f;
	ShutGroup = TEXT('b');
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
	TickShift(DeltaSeconds);
	TickDebris(DeltaSeconds);
	TickPuffs(DeltaSeconds);
	for (int32 i = 0; i < Builders.Num(); ++i)
	{
		// Slow travel along the City, then back again.
		const float Travel = Rows * TileSize;
		const float Along = FMath::Abs(FMath::Fmod(Clock * (90.f + 25.f * i) + i * 5200.f, Travel * 2.f) - Travel);
		FVector At = Builders[i]->GetRelativeLocation();
		At.X = Along;
		Builders[i]->SetRelativeLocation(At);
	}
}
