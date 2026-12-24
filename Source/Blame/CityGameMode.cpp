#include "CityGameMode.h"
#include "CityAudio.h"
#include "CityGenerator.h"
#include "CityHUD.h"
#include "CitySave.h"
#include "Partner.h"
#include "SafeguardUnit.h"
#include "Survivor.h"
#include "Wanderer.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Sound/SoundWaveProcedural.h"

namespace
{
	constexpr float BlastNoiseRadius = 7000.f;
	constexpr float BeamKillRadius = 170.f;
	constexpr float ReinforceSeconds = 20.f;
	constexpr float CardSeconds = 5.f;
	constexpr float PartnerRange = 1000.f;   // how close a partner must be to finish an act
	constexpr int32 MaxUnits = 12;
	const TCHAR* const SaveSlot = TEXT("BlameSave");
}

ACityGameMode::ACityGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AWanderer::StaticClass();
	HUDClass = ACityHUD::StaticClass();
}

AWanderer* ACityGameMode::GetWanderer() const
{
	return Cast<AWanderer>(UGameplayStatics::GetPlayerPawn(this, 0));
}

float ACityGameMode::GetTremor() const
{
	return City ? City->GetTremor() : 0.f;
}

float ACityGameMode::GetCardAlpha() const
{
	return Phase == ECityPhase::Playing ? FMath::Clamp(CardTime, 0.f, 1.f) : 0.f;
}

FVector ACityGameMode::FindPoint(TCHAR Mark, const FVector& Otherwise) const
{
	const TArray<FIntPoint> Found = City->FindMarks(Mark);
	return Found.Num() > 0 ? City->CellToWorld(Found[0]) : Otherwise;
}

// ---------------------------------------------------------------- acts

void ACityGameMode::BuildAct(int32 Index)
{
	ActIndex = FMath::Clamp(Index, 0, CityActs::Count - 1);
	const CityActs::FAct& Act = GetAct();

	for (ASafeguardUnit* Unit : Units)
	{
		if (IsValid(Unit))
		{
			Unit->Destroy();
		}
	}
	Units.Reset();
	for (ASurvivor* Person : Survivors)
	{
		Person->Destroy();
	}
	Survivors.Reset();
	if (Partner)
	{
		Partner->Destroy();
		Partner = nullptr;
	}
	if (City)
	{
		City->Destroy();
	}

	City = GetWorld()->SpawnActor<ACityGenerator>();
	City->Build(Act);
	StartSpot = FindPoint(TEXT('S'), FVector::ZeroVector);
	RestSpot = FindPoint(TEXT('H'), StartSpot);
	EdgeSpot = FindPoint(TEXT('E'), StartSpot);

	// People, in map order.
	for (int32 Row = 0, Index2 = 0; Row < Act.Height; ++Row)
	{
		const FString Text(Act.Lines[Row]);
		for (int32 Col = 0; Col < Text.Len(); ++Col)
		{
			if ((Text[Col] == TEXT('n') || Text[Col] == TEXT('N')) && Index2 < Act.PeopleCount)
			{
				const FVector At = City->CellToWorld(FIntPoint(Row, Col));
				const FVector Toward = (RestSpot - At).GetSafeNormal2D();
				ASurvivor* Person = GetWorld()->SpawnActor<ASurvivor>(At, Toward.IsNearlyZero() ? FRotator::ZeroRotator : Toward.Rotation());
				Person->Greeting = Act.People[Index2].Greeting;
				Person->ScanResult = Act.People[Index2].ScanResult;
				Survivors.Add(Person);
				++Index2;
			}
		}
	}
	if (Act.Partner != EPartner::None)
	{
		Partner = GetWorld()->SpawnActor<APartner>();
		Partner->Setup(Act.Partner, FindPoint(TEXT('C'), StartSpot), false);
	}
	if (Save)
	{
		City->SetBrightness(Save->Brightness);
	}
}

AActor* ACityGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if (!City)
	{
		BuildAct(0);
	}
	if (!StartPoint)
	{
		StartPoint = GetWorld()->SpawnActor<APlayerStart>(StartSpot + FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	}
	return StartPoint;
}

void ACityGameMode::StartPlay()
{
	if (UGameplayStatics::DoesSaveGameExist(SaveSlot, 0))
	{
		Save = Cast<UCitySave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
	}
	if (!Save)
	{
		Save = Cast<UCitySave>(UGameplayStatics::CreateSaveGameObject(UCitySave::StaticClass()));
	}
	Save->Act = FMath::Clamp(Save->Act, 0, CityActs::Count - 1);
	Save->HighestAct = FMath::Clamp(Save->HighestAct, 0, CityActs::Count - 1);
	if (!City)
	{
		BuildAct(0);
	}
	Super::StartPlay();
	Drone = CityAudio::StartDrone(GetWorld());
	ApplySettings(true);
}

void ACityGameMode::StartAct(int32 Index, bool bAtRest)
{
	BuildAct(Index);
	Phase = ECityPhase::Playing;
	PhaseTime = 0.f;
	CardTime = CardSeconds;
	bAtRestPoint = bAtRest;
	bToldIntro = bAtRest;
	bPartnerSaved = GetAct().bPartnerFromStart || (bAtRest && GetAct().Partner != EPartner::None);
	OpenPage(EMenuPage::None);
	Line.Reset();
	ReturnToCheckpoint();
	Fade = 1.f;

	Save->bHasProgress = true;
	Save->Act = ActIndex;
	Save->bAtRest = bAtRest;
	Save->HighestAct = FMath::Max(Save->HighestAct, ActIndex);
	WriteSave();
}

void ACityGameMode::FinishAct()
{
	if (Phase != ECityPhase::Playing)
	{
		return;
	}
	Phase = ActIndex + 1 < CityActs::Count ? ECityPhase::ActDone : ECityPhase::Ended;
	PhaseTime = 0.f;
	CityAudio::Play2D(GetWorld(), ECitySound::Rest, 0.7f);
	if (Phase == ECityPhase::Ended)
	{
		Save->bHasProgress = false;
	}
	else
	{
		Save->Act = ActIndex + 1;
		Save->bAtRest = false;
		Save->HighestAct = FMath::Max(Save->HighestAct, Save->Act);
	}
	WriteSave();
}

ASafeguardUnit* ACityGameMode::SpawnUnit(EUnitKind Kind, const FVector& From, const FVector& To)
{
	ASafeguardUnit* Unit = GetWorld()->SpawnActor<ASafeguardUnit>();
	Unit->Setup(Kind, City, From, To);
	Units.Add(Unit);
	return Unit;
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
			SpawnUnit(EUnitKind::Safeguard, City->CellToWorld(From[0]), City->CellToWorld(To[0]));
		}
	}
	for (const FIntPoint& Cell : City->FindMarks(TEXT('s')))
	{
		SpawnUnit(EUnitKind::Silicon, City->CellToWorld(Cell), City->CellToWorld(Cell));
	}
}

void ACityGameMode::PlacePartner()
{
	if (Partner)
	{
		// A saved partner starts beside the player. Otherwise it waits at its mark.
		const FVector Beside = (bAtRestPoint ? RestSpot : StartSpot) + FVector(0.f, 130.f, 0.f);
		Partner->PlaceAt(bPartnerSaved ? Beside : FindPoint(TEXT('C'), StartSpot), bPartnerSaved);
	}
}

void ACityGameMode::ReturnToCheckpoint()
{
	City->Restore();
	SpawnUnits();
	ReinforceTime = 0.f;
	FallenTime = 0.f;
	bHunterRevealed = false;
	PlacePartner();
	if (AWanderer* Player = GetWanderer())
	{
		Player->Revive(bAtRestPoint ? RestSpot : StartSpot, 0.f);
	}
}

void ACityGameMode::RevealHunter()
{
	bHunterRevealed = true;
	SpawnUnit(EUnitKind::Hunter, FindPoint(TEXT('X'), EdgeSpot), StartSpot);
	Say(TEXT("It was wearing her face."), 4.f);
	if (GetAct().bPartnerDiesAtReveal && Partner && Partner->HasJoined())
	{
		Partner->Die();
		FallenTime = 4.5f;
	}
}

// ---------------------------------------------------------------- events

void ACityGameMode::Say(const FString& Text, float Seconds)
{
	Line = Text;
	LineTime = Seconds;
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
			if (Unit->TakeBeam())
			{
				Units.RemoveAt(i);
			}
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
		SpawnUnit(EUnitKind::Safeguard, At, LastBlast)->Investigate(LastBlast);
	}
}

bool ACityGameMode::GuardianStrike(const FVector& From)
{
	for (int32 i = Units.Num() - 1; i >= 0; --i)
	{
		ASafeguardUnit* Unit = Units[i];
		if (IsValid(Unit) && Unit->GetKind() != EUnitKind::Hunter && Unit->GetState() == EUnitState::Chase && FVector::Dist2D(Unit->GetActorLocation(), From) < 1000.f)
		{
			Unit->Destruct();
			Units.RemoveAt(i);
			return true;
		}
	}
	return false;
}

void ACityGameMode::PlayerCaught(ELoss Reason)
{
	if (Phase != ECityPhase::Playing)
	{
		return;
	}
	Phase = ECityPhase::Lost;
	PhaseTime = 0.f;
	Say(Reason == ELoss::Fell ? TEXT("There is no bottom.") : (Reason == ELoss::ChildTaken ? TEXT("They took the child.") : TEXT("Unregistered human removed.")), 3.f);
	CityAudio::Play2D(GetWorld(), Reason == ELoss::Fell ? ECitySound::Impact : ECitySound::UnitShriek, 0.8f);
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
	if (GetAct().bScanToFinish && FVector::Dist2D(Best->GetActorLocation(), EdgeSpot) < 1500.f)
	{
		FinishAct();
	}
}

void ACityGameMode::TryRest()
{
	AWanderer* Player = GetWanderer();
	if (Player && FVector::Dist2D(Player->GetActorLocation(), RestSpot) < 350.f)
	{
		bAtRestPoint = true;
		bPartnerSaved = Partner && Partner->HasJoined();
		Player->Refill();
		// A partner who has not joined yet still waits here after loading, so this is safe to save.
		Save->Act = ActIndex;
		Save->bAtRest = !GetAct().bPartnerFromStart && Partner && !bPartnerSaved ? false : true;
		WriteSave();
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
	for (const FIntPoint& Cell : City->FindMarks(TEXT('R')))
	{
		if (!bHunterRevealed && At.X > City->CellToWorld(Cell).X)
		{
			RevealHunter();
		}
	}
	if (FallenTime > 0.f)
	{
		FallenTime -= DeltaSeconds;
		if (FallenTime <= 0.f)
		{
			Say(TEXT("Take my notes. Go."), 4.f);
		}
	}
	if (!bToldIntro && CardTime <= 0.f)
	{
		bToldIntro = true;
		Say(GetAct().Intro, 5.f);
	}
	for (ASurvivor* Person : Survivors)
	{
		if (!Person->bGreeted && LineTime <= 0.f && FVector::Dist2D(Person->GetActorLocation(), At) < 520.f)
		{
			Person->bGreeted = true;
			Say(Person->Greeting, 5.f);
		}
	}
	if (Partner && !Partner->HasJoined() && !Partner->IsDead() && FVector::Dist2D(Partner->GetActorLocation(), At) < 300.f)
	{
		Partner->Join();
		Say(GetAct().PartnerLine, 5.f);
	}

	// Silicon Life and the Safeguard are enemies too. Lure one into the other.
	for (int32 i = Units.Num() - 1; i >= 0; --i)
	{
		ASafeguardUnit* Prey = Units[i];
		if (!IsValid(Prey) || Prey->GetKind() != EUnitKind::Silicon || Prey->IsAsleep())
		{
			continue;
		}
		for (ASafeguardUnit* Unit : Units)
		{
			if (IsValid(Unit) && Unit->GetKind() == EUnitKind::Safeguard && FVector::Dist2D(Unit->GetActorLocation(), Prey->GetActorLocation()) < 220.f)
			{
				Unit->Investigate(Prey->GetActorLocation());
				Prey->Destruct();
				Units.RemoveAt(i);
				break;
			}
		}
	}

	const float ToEdge = FVector::Dist2D(At, EdgeSpot);
	if (FVector::Dist2D(At, RestSpot) < 350.f && !FMath::IsNearlyEqual(RestSpot.X, StartSpot.X))
	{
		Prompt = TEXT("E  rest and save");
	}
	else if (GetAct().bScanToFinish && ToEdge < 900.f)
	{
		Prompt = TEXT("Q  scan");
	}
	else if (!GetAct().bScanToFinish && ToEdge < 300.f)
	{
		// Partners who are alive must arrive too.
		const bool bAlone = Partner && !Partner->IsDead() && (!Partner->HasJoined() || FVector::Dist2D(Partner->GetActorLocation(), At) > PartnerRange);
		if (bAlone)
		{
			Prompt = TEXT("Not alone.");
		}
		else
		{
			FinishAct();
		}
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
	if (!City || !Save)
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
		CardTime -= DeltaSeconds;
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
	case ECityPhase::ActDone:
		WantFade = PhaseTime > 2.f ? 1.f : 0.f;
		if (PhaseTime > 7.f)
		{
			StartAct(ActIndex + 1, false);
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

// ---------------------------------------------------------------- menus

TArray<FMenuEntry> ACityGameMode::GetMenu() const
{
	TArray<FMenuEntry> Menu;
	const auto Put = [&Menu](EMenuItem Item, const FString& Text, int32 Value = 0)
	{
		FMenuEntry Entry;
		Entry.Item = Item;
		Entry.Text = Text;
		Entry.Value = Value;
		Menu.Add(Entry);
	};
	static const TCHAR* const QualityNames[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic") };

	switch (Page)
	{
	case EMenuPage::Main:
		if (Save && Save->bHasProgress)
		{
			Put(EMenuItem::Continue, FString::Printf(TEXT("Continue  (act %d)"), Save->Act + 1));
		}
		Put(EMenuItem::NewGame, TEXT("New game"));
		Put(EMenuItem::Acts, TEXT("Acts"));
		Put(EMenuItem::Settings, TEXT("Settings"));
		Put(EMenuItem::Controls, TEXT("Controls"));
		Put(EMenuItem::Quit, TEXT("Quit"));
		break;
	case EMenuPage::Pause:
		Put(EMenuItem::Resume, TEXT("Resume"));
		Put(EMenuItem::Retry, TEXT("Return to checkpoint"));
		Put(EMenuItem::Settings, TEXT("Settings"));
		Put(EMenuItem::Controls, TEXT("Controls"));
		Put(EMenuItem::ToTitle, TEXT("Title screen"));
		break;
	case EMenuPage::Settings:
		Put(EMenuItem::Volume, FString::Printf(TEXT("Volume  <  %d  >"), Save->Volume));
		Put(EMenuItem::Sensitivity, FString::Printf(TEXT("Look speed  <  %d  >"), Save->Sensitivity));
		Put(EMenuItem::InvertY, Save->bInvertY ? TEXT("Invert look  <  On  >") : TEXT("Invert look  <  Off  >"));
		Put(EMenuItem::Brightness, FString::Printf(TEXT("Brightness  <  %d  >"), Save->Brightness));
		Put(EMenuItem::Quality, FString::Printf(TEXT("Graphics  <  %s  >"), QualityNames[FMath::Clamp(Save->Quality, 0, 3)]));
		Put(EMenuItem::Fullscreen, Save->bFullscreen ? TEXT("Fullscreen  <  On  >") : TEXT("Fullscreen  <  Off  >"));
		Put(EMenuItem::Back, TEXT("Back"));
		break;
	case EMenuPage::Acts:
		for (int32 i = 0; i <= Save->HighestAct; ++i)
		{
			Put(EMenuItem::PlayAct, FString::Printf(TEXT("%d  %s"), i + 1, CityActs::All[i].Name), i);
		}
		Put(EMenuItem::Back, TEXT("Back"));
		break;
	case EMenuPage::Controls:
		Put(EMenuItem::Back, TEXT("Back"));
		break;
	default:
		break;
	}
	return Menu;
}

void ACityGameMode::SetFrozen(bool bFrozen)
{
	UGameplayStatics::SetGamePaused(this, bFrozen);
}

void ACityGameMode::OpenPage(EMenuPage NewPage)
{
	if (NewPage == EMenuPage::Main || NewPage == EMenuPage::Pause)
	{
		ParentPage = NewPage;
	}
	Page = NewPage;
	MenuIndex = 0;
}

void ACityGameMode::TogglePause()
{
	switch (Page)
	{
	case EMenuPage::None:
		if (Phase == ECityPhase::Playing)
		{
			OpenPage(EMenuPage::Pause);
			SetFrozen(true);
		}
		else if (Phase == ECityPhase::Ended && PhaseTime > 5.f)
		{
			MenuAccept();
		}
		break;
	case EMenuPage::Pause:
		OpenPage(EMenuPage::None);
		SetFrozen(false);
		break;
	case EMenuPage::Main:
		break;
	default:
		OpenPage(ParentPage);
		break;
	}
}

void ACityGameMode::MenuMove(int32 Step)
{
	const int32 Count = GetMenu().Num();
	if (Count > 0)
	{
		MenuIndex = (MenuIndex + Step + Count) % Count;
	}
}

void ACityGameMode::MenuAdjust(int32 Step)
{
	const TArray<FMenuEntry> Menu = GetMenu();
	if (Page != EMenuPage::Settings || !Menu.IsValidIndex(MenuIndex))
	{
		return;
	}
	bool bVideo = false;
	switch (Menu[MenuIndex].Item)
	{
	case EMenuItem::Volume:      Save->Volume = FMath::Clamp(Save->Volume + Step, 0, 10); break;
	case EMenuItem::Sensitivity: Save->Sensitivity = FMath::Clamp(Save->Sensitivity + Step, 0, 10); break;
	case EMenuItem::Brightness:  Save->Brightness = FMath::Clamp(Save->Brightness + Step, 0, 10); break;
	case EMenuItem::InvertY:     Save->bInvertY = !Save->bInvertY; break;
	case EMenuItem::Quality:     Save->Quality = FMath::Clamp(Save->Quality + Step, 0, 3); bVideo = true; break;
	case EMenuItem::Fullscreen:  Save->bFullscreen = !Save->bFullscreen; bVideo = true; break;
	default: return;
	}
	ApplySettings(bVideo);
	WriteSave();
}

void ACityGameMode::MenuAccept()
{
	if (Page == EMenuPage::None)
	{
		if (Phase == ECityPhase::Ended && PhaseTime > 5.f)
		{
			Phase = ECityPhase::Title;
			BuildAct(0);
			bAtRestPoint = false;
			bPartnerSaved = false;
			ReturnToCheckpoint();
			OpenPage(EMenuPage::Main);
		}
		return;
	}
	const TArray<FMenuEntry> Menu = GetMenu();
	if (!Menu.IsValidIndex(MenuIndex))
	{
		return;
	}
	const FMenuEntry Entry = Menu[MenuIndex];
	switch (Entry.Item)
	{
	case EMenuItem::Continue: StartAct(Save->Act, Save->bAtRest); break;
	case EMenuItem::NewGame:  StartAct(0, false); break;
	case EMenuItem::PlayAct:
		SetFrozen(false);
		StartAct(Entry.Value, false);
		break;
	case EMenuItem::Acts:     OpenPage(EMenuPage::Acts); break;
	case EMenuItem::Settings: OpenPage(EMenuPage::Settings); break;
	case EMenuItem::Controls: OpenPage(EMenuPage::Controls); break;
	case EMenuItem::Back:     OpenPage(ParentPage); break;
	case EMenuItem::Resume:   TogglePause(); break;
	case EMenuItem::Retry:
		TogglePause();
		ReturnToCheckpoint();
		Fade = 1.f;
		break;
	case EMenuItem::ToTitle:
		SetFrozen(false);
		Phase = ECityPhase::Title;
		Line.Reset();
		LineTime = 0.f;
		OpenPage(EMenuPage::Main);
		break;
	case EMenuItem::Quit:
		UKismetSystemLibrary::QuitGame(this, UGameplayStatics::GetPlayerController(this, 0), EQuitPreference::Quit, false);
		break;
	default:
		MenuAdjust(1);
		break;
	}
}

void ACityGameMode::ApplySettings(bool bVideo)
{
	CityAudio::SetVolume(Save->Volume / 10.f);
	City->SetBrightness(Save->Brightness);
	if (AWanderer* Player = GetWanderer())
	{
		Player->SetLook(Save->Sensitivity, Save->bInvertY);
	}
	if (bVideo)
	{
		if (UGameUserSettings* Video = UGameUserSettings::GetGameUserSettings())
		{
			Video->SetOverallScalabilityLevel(Save->Quality);
			Video->SetFullscreenMode(Save->bFullscreen ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
			Video->ApplySettings(false);
		}
	}
}

void ACityGameMode::WriteSave()
{
	if (Save)
	{
		UGameplayStatics::SaveGameToSlot(Save, SaveSlot, 0);
	}
}
