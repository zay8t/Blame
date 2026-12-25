// Builds one act of the City from CityActs.h, owns the tile grid, and moves the walls.
#pragma once
#include "CoreMinimal.h"
#include "CityActs.h"
#include "GameFramework/Actor.h"
#include "CityGenerator.generated.h"

class AExponentialHeightFog;
class UMaterialInstanceDynamic;
class UPostProcessComponent;
class UStaticMesh;
class UStaticMeshComponent;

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
	UStaticMeshComponent* Wall = nullptr;   // kept alive by the actor that owns them
	UStaticMeshComponent* Floor = nullptr;
	TArray<UStaticMeshComponent*> Props;    // things leaning on this wall, hidden when it is cut

	/** Parts that slide into the floor: shifting walls and locked doors. */
	bool IsGate() const { return Mark == TEXT('a') || Mark == TEXT('b') || Mark == TEXT('d'); }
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
	TArray<FIntPoint> FindMarks(TCHAR Mark) const;
	bool IsWalkable(const FIntPoint& Cell, bool bForUnit) const;
	bool IsPocket(const FVector& At) const;
	FIntPoint NearestWalkable(const FIntPoint& Cell) const;
	bool FindPath(const FVector& From, const FVector& To, TArray<FVector>& OutPath) const;

	/** Cuts walls and floors along the beam. Returns where the beam stops. */
	FVector CarveBeam(const FVector& Start, const FVector& Direction, float Length);
	void Explore(const FVector& At);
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
	void BurstDebris(const FVector& At, int32 Count, float Speed);

	/** 0 = still, 1 = the City is moving. Drives camera shake. */
	float GetTremor() const { return Tremor; }

private:
	enum class EShift : uint8 { Off, Resting, Warning, Moving };

	FCityCell* FindMutable(const FIntPoint& Cell);
	UStaticMeshComponent* AddBlock(const FVector& Center, const FVector& Size, int32 Shade, bool bSolid, bool bRound = false);
	void AddFoundations(const CityActs::FAct& Act);
	void AddDistantCity();
	void AddDetail(int32 Row, int32 Col, FCityCell& Cell);
	void AddProps(const CityActs::FAct& Act);
	void AddLighting(const CityActs::FLook& ActLook);
	void AddLamp(const FVector& At);
	void AddPlant(const FVector& At);
	void AddStoveAir(const FVector& At);
	void TickPuffs(float DeltaSeconds);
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
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Builders;

	TArray<FCityCell> Cells;
	int32 Rows = 0;
	float LampPower = 45000.f;
	TArray<FCityDebris> Debris;
	TArray<FCityPuff> Puffs;
	int32 NextPuff = 0;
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
