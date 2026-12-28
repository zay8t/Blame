// Builds one act of the City from CityActs.h, owns the tile grid, and moves the walls.
#pragma once
#include "CoreMinimal.h"
#include "CityActs.h"
#include "GameFramework/Actor.h"
#include "CityGenerator.generated.h"

class AExponentialHeightFog;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UDirectionalLightComponent;
class UPointLightComponent;
class UPostProcessComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** One block among thousands drawn together. */
struct FCityPiece
{
	int32 Batch = -1;
	int32 Index = -1;
	FTransform Home;
	bool IsSet() const { return Batch >= 0; }
};

/** Blocks that share a shape and a material. The graphics card draws each batch in one go. */
struct FCityBatch
{
	UInstancedStaticMeshComponent* Mesh = nullptr;
	TArray<FTransform> Waiting;     // collected while building, added all at once
	int32 Count = 0;
};

/** Something to find: a charge cell, a record or a switch. */
struct FCityFind
{
	TCHAR Mark = TEXT('g');
	int32 Index = 0;                // records count in map order
	FVector At = FVector::ZeroVector;
	UStaticMeshComponent* Body = nullptr;     // the bright part of a cell, or the whole record
	UPointLightComponent* Light = nullptr;
	bool bTaken = false;                      // a switch that has been thrown stays thrown
};

struct FCityCell
{
	TCHAR Mark = TEXT(' ');
	bool bFloor = false;
	bool bWall = false;        // a wall stands here right now (before GBE damage)
	bool bUnbreakable = false;
	bool bCover = false;
	bool bPocket = false;
	bool bCarved = false;      // the GBE cut the wall open
	bool bFloorGone = false;   // the GBE cut the floor away
	bool bExplored = false;
	float WallHeight = 0.f;
	UStaticMeshComponent* Gate = nullptr;   // gates move, so each is its own part. Kept alive by the actor
	FCityPiece Wall;
	FCityPiece Floor;
	TArray<FCityPiece> Props;               // things leaning on this wall and the skin it wears, hidden when it is cut
	int32 Shade = 2;                        // of the wall

	/** Parts that slide into the floor: shifting walls and locked doors. */
	bool IsGate() const { return Mark == TEXT('a') || Mark == TEXT('b') || Mark == TEXT('d'); }
};

/** Ash from a thrown flask: three soft balls that swell, hang and thin out. */
USTRUCT()
struct FCityAsh
{
	GENERATED_BODY()
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Balls;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Skin;
	FVector At = FVector::ZeroVector;
	float Age = 0.f;
};

/** A cloud left by the GBE. It spreads and thins out. */
struct FCityPuff
{
	UStaticMeshComponent* Cloud = nullptr;
	UMaterialInstanceDynamic* Skin = nullptr;
	float Age = 100.f;
};

struct FCityDebris
{
	UStaticMeshComponent* Piece = nullptr;
	FVector Velocity = FVector::ZeroVector;
	float Life = 0.f;
};

UCLASS()
class BLAME_API ACityGenerator : public AActor
{
	GENERATED_BODY()

public:
	ACityGenerator();
	virtual void Tick(float DeltaSeconds) override;

	static constexpr float TileSize = 400.f;

	virtual void Destroyed() override;

	void Build(const CityActs::FAct& Act);
	/** Undoes GBE damage and puts the gates back. */
	void Restore();

	int32 GetRows() const { return Rows; }
	FIntPoint WorldToCell(const FVector& At) const;
	FVector CellToWorld(const FIntPoint& Cell) const;
	const FCityCell* Find(const FIntPoint& Cell) const;
	const TArray<FIntPoint>& FindMarks(TCHAR Mark) const;
	bool IsWalkable(const FIntPoint& Cell, bool bForUnit) const;
	bool IsPocket(const FVector& At) const;
	FIntPoint NearestWalkable(const FIntPoint& Cell) const;
	bool FindPath(const FVector& From, const FVector& To, TArray<FVector>& OutPath) const;

	/** Cuts walls and floors along the beam. Returns where the beam stops. */
	FVector CarveBeam(const FVector& Start, const FVector& Direction, float Length);
	/** True if the last beam opened a sealed wall. Such a shot was needed. */
	bool DidCutSeal() const { return bCutSeal; }
	/** A sealed wall that only the GBE opens: three wall tiles between solid ones, @###@ on the map. */
	bool IsSeal(const FIntPoint& Cell) const;
	void Explore(const FVector& At);
	/** Picks up a charge cell (g) or reads a record (i) within reach. Returns its number, or -1. */
	int32 TakeFind(const FVector& At, TCHAR Mark);
	void BeginShifting();
	bool IsNearLockedDoor(const FVector& At, float Radius) const;
	void OpenDoors(const FVector& At, float Radius);
	/** 0 is dark, 10 is bright, 5 is the intended look. */
	void SetBrightness(int32 Level);
	/** Graphics quality, 0 low to 3 epic. Turns reflections and motion blur on where the PC can take them. */
	void SetQuality(int32 Level);
	/** Rings on the wet floor. */
	void Splash(const FVector& At, float Strength);
	void Puff(const FVector& At);
	/** A cloud of ash that eyes cannot see through. */
	void AddAsh(const FVector& At);
	/** True if a cloud of ash hides Body from Eye. */
	/** Something here is so loud that nobody hears a footstep. A radius of 0 means it has stopped. */
	void SetLoud(const FVector& At, float Radius) { LoudAt = At; LoudRadius = Radius; }
	/** A footfall of the porter. For a moment nothing within Radius along the City can be heard, and the ground shakes by Shake, 0 to 1. */
	/** Where each tram rail crosses the City, along X. */
	const TArray<float>& GetTramLines() const { return TramLines; }
	static constexpr float TramHeight = 6200.f;
	void SetThud(float AtX, float Radius, float Seconds, float Shake);
	/** True once the last switch has been thrown and the builders have stopped. */
	bool IsStill() const;
	/** In acts without another hazard the power drops now and then: the lamps fade and nothing sees as far. */
	void SetPowerDrops(bool bOn) { bPowerDrops = bOn && Hazard == EHazard::None; }
	bool IsPowerLow() const { return bPowerDrops && DropTime > DropCalm + DropWarning; }
	bool IsInAsh(const FVector& At) const { return IsAshBetween(At, At); }
	bool IsAshBetween(const FVector& Eye, const FVector& Body) const;
	void BurstDebris(const FVector& At, int32 Count, float Speed);

	// The act's hazard, and the vents.
	EHazard GetHazardKind() const { return Hazard; }
	/** 0 while calm, 1 at its worst. */
	float GetHazard() const { return HazardLevel; }
	/** True for the few seconds of warning before it. */
	bool IsHazardComing() const { return bHazardComing; }
	int32 GetHazardCount() const { return HazardCount; }
	/** How fast the wind carries someone standing here, in cm/s. */
	FVector GetGust(const FVector& At, bool bLow) const;
	/** 0 on dry floor, 1 in deep water. */
	float GetFlood(const FVector& At) const;
	/** How far eyes and ears reach just now, against their normal reach. */
	float GetSightScale(bool bLow) const;
	/** A bolt or a blast that passes through the head of a lamp puts it out. The lamps where people live are out of reach. */
	bool BreakLamp(const FVector& From, const FVector& To, FVector& OutHead);
	/** True under a broken lamp, where no other lamp reaches. */
	bool IsDarkAt(const FVector& At) const;
	/** How far eyes reach into such a dark place, against their normal reach. */
	float DarkSight = 0.55f;
	/** Where the broken lamps are. */
	TArray<FVector> ListBrokenLamps() const;
	float GetHearScale() const;
	/** 0 while the vent on this tile is firing. A large number if there is no vent. */
	float SecondsToFire(const FIntPoint& Cell) const;
	/** True close to a firing vent, where nobody can hear a footstep. */
	bool IsRoaring(const FVector& At) const;

	// Switches. A door opens when every switch above it on the map has been thrown.
	int32 CountSwitches(bool bThrown) const;
	bool IsNearSwitch(const FVector& At) const;
	/** Returns true if there was one to throw. bOutOpened tells whether a door opened. */
	bool ThrowSwitch(const FVector& At, bool& bOutOpened);
	/** For a saved game: those above this point were thrown before. */
	void SetSwitchesAbove(float X);

	/** 0 = still, 1 = the City is moving. Drives camera shake. */
	float GetTremor() const { return Tremor; }

private:
	enum class EShift : uint8 { Off, Resting, Warning, Moving };

	FCityCell* FindMutable(const FIntPoint& Cell);
	UStaticMeshComponent* AddBlock(const FVector& Center, const FVector& Size, int32 Shade, bool bSolid, bool bRound = false);
	/** Adds a still block to a batch. Set bShadow false for far scenery. */
	FCityPiece AddPiece(const FVector& Center, const FVector& Size, int32 Shade, bool bSolid, bool bRound = false, bool bShadow = true);
	/** Adds a Blender part to a batch. */
	FCityPiece AddProp(const FString& Name, UMaterialInstanceDynamic* Skin, const FTransform& Where);
	FCityPiece AddToBatch(const FString& Key, UStaticMesh* Mesh, UMaterialInstanceDynamic* Skin, bool bSolid, bool bShadow, const FTransform& Where);
	/** A large Blender piece stretched to fill a box. Without the import it is a plain block, and an arch is left out. */
	void AddMega(const TCHAR* Name, const FVector& Center, const FVector& Size, int32 Shade);
	void MovePiece(const FCityPiece& Piece, const FTransform& Where);
	void ShowPiece(const FCityPiece& Piece, bool bShow);
	void FlushBatches();
	void AddFind(TCHAR Mark, int32 Index, const FVector& At);
	void AddSwitch(FCityFind& Item);
	void AddHazard(const CityActs::FAct& Act);
	void TickHazard(float DeltaSeconds);
	void TickVents(float DeltaSeconds);
	bool OpenSwitchDoors();
	bool IsFloodable(const FIntPoint& Cell) const;
	void MarkShafts();
	void AddFoundations(const CityActs::FAct& Act);
	void AddDistantCity();
	void AddDetail(int32 Row, int32 Col, FCityCell& Cell);
	void AddProps(const CityActs::FAct& Act);
	/** Hangs the Blender skin on the plain walls. */
	void AddSkin(const CityActs::FAct& Act);
	UMaterialInstanceDynamic* GetWindowSkin();
	/** Adds one piece of skin to the batch of its block of the map, which is not drawn from far away. */
	FCityPiece AddCladding(const FString& Name, int32 Shade, const FTransform& Where);
	void AddLighting(const CityActs::FLook& ActLook);
	void AddLamp(const FVector& At);
	void AddPlant(const FVector& At);
	void AddStoveAir(const FVector& At);
	void TickPuffs(float DeltaSeconds);
	void TickAsh(float DeltaSeconds);
	bool HasLineOnGrid(const FVector& A, const FVector& B) const;
	bool IsGateOccupied(TCHAR Group) const;
	void PlaceWall(const FIntPoint& Cell, FCityCell& Data);
	void PlaceGates(TCHAR Group, float ShutAmount);
	void TickShift(float DeltaSeconds);
	void TickDebris(float DeltaSeconds);

	UPROPERTY() TObjectPtr<UStaticMesh> CubeShape;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderShape;
	UPROPERTY() TObjectPtr<UStaticMesh> ConeShape;
	UPROPERTY() TObjectPtr<UStaticMesh> SphereShape;
	UPROPERTY() TObjectPtr<UPostProcessComponent> Look;
	UPROPERTY() TObjectPtr<AExponentialHeightFog> FogActor;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Shades;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Trims;      // for the pieces that hang on walls
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Builders;

	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> WindowSkin;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Cladding;      // drawn only near the camera
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> BatchMeshes;   // keeps the batches alive
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lamps;

	TArray<FCityCell> Cells;
	TArray<bool> RoomRows;          // rows with outer walls. The others are bridges
	TArray<bool> Shafts;            // tiles with nothing at all below them
	TMap<int32, TArray<FIntPoint>> Marks;   // by letter
	TArray<FCityBatch> Batches;
	TMap<FString, int32> BatchNames;
	TArray<FCityFind> Finds;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Jets;    // fire from the vents nearest the player
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> JetLights;
	EHazard Hazard = EHazard::None;
	float HazardTime = 0.f;
	float HazardLevel = 0.f;
	int32 HazardCount = 0;
	bool bHazardComing = false;
	float LampScale = 1.f;
	// The power drops. The numbers match DROP in Web/city.js.
	static constexpr float DropCalm = 95.f;
	static constexpr float DropWarning = 1.6f;
	static constexpr float DropSeconds = 16.f;
	bool bPowerDrops = false;
	float DropTime = 30.f;
	float DropLevel = 0.f;
	void TickPower(float DeltaSeconds);
	void ScaleLamps(float Want);
	UPROPERTY() TArray<TObjectPtr<UDirectionalLightComponent>> Suns;   // the sun, then the fill
	float SunPower[2] = { 0.f, 0.f };
	float VentTime = 0.f;
	float SteamTime = 0.f;
	float GustTime = 0.f;
	int32 WaterBatch = -1;
	bool bFlushed = false;
	int32 Rows = 0;
	float LampPower = 45000.f;
	TArray<FCityDebris> Debris;
	TArray<FCityPuff> Puffs;
	int32 NextPuff = 0;
	FVector LoudAt = FVector::ZeroVector;
	TArray<float> TramLines;
	float LoudRadius = 0.f;
	bool bCutSeal = false;
	float ThudX = 0.f;
	float ThudRadius = 0.f;
	float ThudTime = 0.f;      // left
	UPROPERTY() TArray<FCityAsh> Ashes;
	int32 NextDrop = 0;
	FRandomStream Rng;
	EShift Shift = EShift::Off;
	float ShiftTime = 0.f;
	float DustTime = 0.f;
	float Tremor = 0.f;
	float Clock = 0.f;
	int32 NextDebris = 0;
	TCHAR ShutGroup = TEXT('b');
	bool bBuilt = false;
};
