#include "CityGameMode.h"
#include "CityAudio.h"
#include "CityGenerator.h"
#include "CityHUD.h"
#include "SafeguardUnit.h"
#include "Survivor.h"
#include "Wanderer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

namespace
{
	constexpr float BlastNoiseRadius = 7000.f;
	constexpr float BeamKillRadius = 170.f;
	constexpr float ReinforceSeconds = 20.f;
	constexpr int32 MaxUnits = 7;

	struct FSurvivorText { const TCHAR* Greeting; const TCHAR* ScanResult; };
	// In map order, top to bottom. All original lines.
	const FSurvivorText SurvivorLines[] =
	{
		{ TEXT("You crossed the bridge? Nobody crosses the bridge."), TEXT("GENE: ABSENT") },
		{ TEXT("When dust falls, the walls are about to move."), TEXT("GENE: ABSENT") },
		{ TEXT("I stopped walking here. It looked like an end."), TEXT("GENE: TRACE. SOURCE FURTHER UP.") },
	};
}

ACityGameMode::ACityGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AWanderer::StaticClass();
	HUDClass = ACityHUD::StaticClass();
}

void ACityGameMode::EnsureCity()
{
	if (City)
	{
		return;
	}
	City = GetWorld()->SpawnActor<ACityGenerator>();
	City->Build();
	const TArray<FIntPoint> Starts = City->FindMarks(TEXT('S'));
	Checkpoint = Starts.Num() > 0 ? City->CellToWorld(Starts[0]) : FVector::ZeroVector;
	const TArray<FIntPoint> Rests = City->FindMarks(TEXT('H'));
	RestPoint = Rests.Num() > 0 ? City->CellToWorld(Rests[0]) : Checkpoint;
	const TArray<FIntPoint> Edges = City->FindMarks(TEXT('E'));
	EdgePoint = Edges.Num() > 0 ? City->CellToWorld(Edges[0]) : Checkpoint;
	StartPoint = GetWorld()->SpawnActor<APlayerStart>(Checkpoint + FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
}

AActor* ACityGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	EnsureCity();
	return StartPoint ? StartPoint.Get() : Super::ChoosePlayerStart_Implementation(Player);
}

void ACityGameMode::StartPlay()
{
	EnsureCity();
	Super::StartPlay();

	int32 Index = 0;
	for (const FIntPoint& Cell : City->FindMarks(TEXT('N')))
	{
		ASurvivor* Person = GetWorld()->SpawnActor<ASurvivor>(City->CellToWorld(Cell), FRotator(0.f, 150.f + 70.f * Index, 0.f));
		const FSurvivorText& Text = SurvivorLines[FMath::Min(Index, static_cast<int32>(UE_ARRAY_COUNT(SurvivorLines)) - 1)];
		Person->Greeting = Text.Greeting;
		Person->ScanResult = Text.ScanResult;
		Person->bAtEdge = FVector::Dist2D(Person->GetActorLocation(), EdgePoint) < 1500.f;
		Survivors.Add(Person);
		++Index;
	}
	SpawnUnits();
	Drone = CityAudio::StartDrone(GetWorld(), 0.35f);
}

void ACityGameMode::SpawnUnits()
{
	for (ASafeguardUnit* Unit : Units)
	{
		if (IsValid(Unit))
		{
			Unit->Destroy();
		}
	}
	Units.Reset();
	for (TCHAR Mark = TEXT('1'); Mark < TEXT('9'); Mark += 2)
	{
		const TArray<FIntPoint> From = City->FindMarks(Mark);
		const TArray<FIntPoint> To = City->FindMarks(static_cast<TCHAR>(Mark + 1));
		if (From.Num() > 0 && To.Num() > 0)
		{
			ASafeguardUnit* Unit = GetWorld()->SpawnActor<ASafeguardUnit>();
			Unit->Setup(City, City->CellToWorld(From[0]), City->CellToWorld(To[0]));
			Units.Add(Unit);
		}
	}
}

AWanderer* ACityGameMode::GetWanderer() const
{
	return Cast<AWanderer>(UGameplayStatics::GetPlayerPawn(this, 0));
}

float ACityGameMode::GetTremor() const
{
	return City ? City->GetTremor() : 0.f;
}

void ACityGameMode::Say(const FString& Text, float Seconds)
{
	Line = Text;
	LineTime = Seconds;
}

void ACityGameMode::DismissTitle()
{
	if (Phase == ECityPhase::Title && PhaseTime > 1.f)
	{
		Phase = ECityPhase::Playing;
		PhaseTime = 0.f;
	}
}

void ACityGameMode::ReportNoise(const FVector& At, float Radius)
{
	// Quiet sounds stay inside a pocket. A GBE blast does not.
	if (City->IsPocket(At) && Radius < 3000.f)
	{
		return;
	}
	for (ASafeguardUnit* Unit : Units)
	{
		if (IsValid(Unit))
		{
			Unit->HearNoise(At, Radius);
		}
	}
}

FVector ACityGameMode::FireBeam(const FVector& Start, const FVector& Direction, float Length)
{
	const FVector End = City->CarveBeam(Start, Direction, Length);
	CityAudio::Play2D(GetWorld(), ECitySound::BeamBlast, 1.f);

	for (int32 i = Units.Num() - 1; i >= 0; --i)
	{
		ASafeguardUnit* Unit = Units[i];
		if (IsValid(Unit) && FMath::PointDistToSegment(Unit->GetActorLocation() + FVector(0.f, 0.f, 140.f), Start, End) < BeamKillRadius)
		{
			Unit->Destruct();
			Units.RemoveAt(i);
		}
	}
	// The price of firing: everything nearby comes to look, and more arrive later.
	LastBlast = Start;
	ReportNoise(Start, BlastNoiseRadius);
	ReinforceTime = ReinforceSeconds;
	return End;
}

void ACityGameMode::SendReinforcement()
{
	const AWanderer* Player = GetWanderer();
	if (!Player || Units.Num() >= MaxUnits)
	{
		return;
	}
	TArray<FVector> Options;
	for (const TCHAR Mark : { TEXT('P'), TEXT('1'), TEXT('2'), TEXT('3'), TEXT('4'), TEXT('5'), TEXT('6'), TEXT('7'), TEXT('8') })
	{
		for (const FIntPoint& Cell : City->FindMarks(Mark))
		{
			const FVector At = City->CellToWorld(Cell);
			TArray<FVector> Route;
			if (FVector::Dist2D(At, Player->GetActorLocation()) > 2000.f && City->FindPath(At, LastBlast, Route))
			{
				Options.Add(At);
			}
		}
	}
	if (Options.Num() > 0)
	{
		const FVector At = Options[FMath::RandRange(0, Options.Num() - 1)];
		ASafeguardUnit* Unit = GetWorld()->SpawnActor<ASafeguardUnit>();
		Unit->Setup(City, At, LastBlast);
		Unit->Investigate(LastBlast);
		Units.Add(Unit);
	}
}

void ACityGameMode::PlayerCaught(bool bFell)
{
	if (Phase != ECityPhase::Playing)
	{
		return;
	}
	Phase = ECityPhase::Lost;
	PhaseTime = 0.f;
	Say(bFell ? TEXT("There is no bottom.") : TEXT("Unregistered human removed."), 3.f);
	CityAudio::Play2D(GetWorld(), bFell ? ECitySound::Impact : ECitySound::UnitShriek, 0.8f);
}

void ACityGameMode::ReturnToCheckpoint()
{
	City->Restore();
	SpawnUnits();
	ReinforceTime = 0.f;
	if (AWanderer* Player = GetWanderer())
	{
		Player->Revive(Checkpoint, 0.f);
	}
}

void ACityGameMode::RestartSlice()
{
	if (Phase != ECityPhase::Ended || PhaseTime < 4.f)
	{
		return;
	}
	Checkpoint = StartPoint->GetActorLocation() * FVector(1.f, 1.f, 0.f);
	for (ASurvivor* Person : Survivors)
	{
		Person->bGreeted = false;
	}
	Line.Reset();
	ReturnToCheckpoint();
	Phase = ECityPhase::Title;
	PhaseTime = 0.f;
}

void ACityGameMode::ScanFrom(const FVector& At)
{
	ASurvivor* Best = nullptr;
	float BestDistance = 900.f;
	for (ASurvivor* Person : Survivors)
	{
		const float Distance = FVector::Dist2D(Person->GetActorLocation(), At);
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Person;
		}
	}
	if (!Best)
	{
		Say(TEXT("NO HUMAN IN RANGE"), 2.f);
		return;
	}
	Say(Best->ScanResult, 4.f);
	if (Best->bAtEdge)
	{
		Phase = ECityPhase::Ended;
		PhaseTime = 0.f;
		CityAudio::Play2D(GetWorld(), ECitySound::Rest, 0.7f);
	}
}

void ACityGameMode::TryRest()
{
	AWanderer* Player = GetWanderer();
	if (Player && FVector::Dist2D(Player->GetActorLocation(), RestPoint) < 350.f)
	{
		Checkpoint = RestPoint;
		Player->Refill();
		RestBlink = 2.5f;
		Say(TEXT("You sleep. The City keeps building."), 4.f);
		CityAudio::Play2D(GetWorld(), ECitySound::Rest, 0.6f);
	}
}

void ACityGameMode::TickPlaying(float DeltaSeconds)
{
	AWanderer* Player = GetWanderer();
	if (!Player)
	{
		return;
	}
	const FVector At = Player->GetActorLocation();
	City->Explore(At);

	for (const FIntPoint& Cell : City->FindMarks(TEXT('T')))
	{
		// Anywhere past the trigger row counts, so it cannot be walked around.
		if (At.X > City->CellToWorld(Cell).X)
		{
			City->BeginShifting();
		}
	}
	for (ASurvivor* Person : Survivors)
	{
		if (!Person->bGreeted && FVector::Dist2D(Person->GetActorLocation(), At) < 520.f)
		{
			Person->bGreeted = true;
			Say(Person->Greeting, 5.f);
		}
	}

	if (FVector::Dist2D(At, RestPoint) < 350.f)
	{
		Prompt = TEXT("E  rest");
	}
	else if (FVector::Dist2D(At, EdgePoint) < 900.f)
	{
		Prompt = TEXT("Q  scan");
	}

	if (ReinforceTime > 0.f)
	{
		ReinforceTime -= DeltaSeconds;
		if (ReinforceTime <= 0.f)
		{
			SendReinforcement();
		}
	}
}

void ACityGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!City)
	{
		return;
	}
	PhaseTime += DeltaSeconds;
	RestBlink -= DeltaSeconds;
	Prompt.Reset();
	CityAudio::FeedDrone(Drone);

	if (LineTime > 0.f)
	{
		LineTime -= DeltaSeconds;
		if (LineTime <= 0.f)
		{
			Line.Reset();
		}
	}

	// Something enormous moves, far away, at long and uneven intervals.
	ImpactTime -= DeltaSeconds;
	if (ImpactTime <= 0.f)
	{
		ImpactTime = FMath::FRandRange(18.f, 50.f);
		CityAudio::Play2D(GetWorld(), ECitySound::Impact, FMath::FRandRange(0.12f, 0.35f));
	}

	const AWanderer* Player = GetWanderer();
	float WantFade = 0.f;
	switch (Phase)
	{
	case ECityPhase::Playing:
		TickPlaying(DeltaSeconds);
		WantFade = (RestBlink > 0.8f || (Player && Player->IsBlackedOut())) ? 1.f : 0.f;
		break;
	case ECityPhase::Lost:
		WantFade = 1.f;
		if (PhaseTime > 2.6f)
		{
			ReturnToCheckpoint();
			Phase = ECityPhase::Playing;
			PhaseTime = 0.f;
		}
		break;
	case ECityPhase::Ended:
		WantFade = PhaseTime > 4.f ? 1.f : 0.f;
		break;
	default:
		break;
	}
	Fade = FMath::FInterpConstantTo(Fade, WantFade, DeltaSeconds, 1.1f);
}
