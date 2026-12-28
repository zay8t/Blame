#include "CityGameMode.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Bell.h"
#include "CityAudio.h"
#include "CityGenerator.h"
#include "CityHUD.h"
#include "CitySave.h"
#include "Echo.h"
#include "Partner.h"
#include "Porter.h"
#include "Tram.h"
#include "SafeguardUnit.h"
#include "Survivor.h"
#include "Wanderer.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/InputSettings.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#if PLATFORM_WINDOWS
#include "Windows/MinWindows.h"      // MediaSoundComponent.h can fail to compile without it
// Windows gives these names a W at the end, which would break the calls of the same name in Unreal.
#undef UpdateResource
#undef PlaySound
#undef GetObject
#undef DrawText
#endif
#include "MediaPlayer.h"
#include "MediaSoundComponent.h"
#include "MediaTexture.h"
#include "Horn.h"
#include "Mason.h"
#include "Moth.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundWaveProcedural.h"

namespace
{
	constexpr float BlastNoiseRadius = 7000.f;
	constexpr float BeamKillRadius = 170.f;
	constexpr float ReinforceSeconds = 20.f;
	constexpr float CardSeconds = 5.f;
	constexpr float PartnerRange = 1000.f;   // how close a partner must be to finish an act
	constexpr int32 MaxUnits = 12;           // near the player. The rest of the act is not counted
	constexpr float NearCity = 12000.f;
	constexpr int32 FirstLives = 3;          // in the endless descent. Each floor finished gives one back
	constexpr int32 MostLives = 5;

	struct FFindInfo
	{
		const TCHAR* Name;
		const TCHAR* Text;
		int32 Most;
	};
	// In the order of EFind.
	const FFindInfo FindInfo[] = {
		{ TEXT("Wrapped boots"), TEXT("Your steps carry less far"), 2 },
		{ TEXT("Deep satchel"), TEXT("One more ash flask after every rest"), 2 },
		{ TEXT("Spare cell"), TEXT("The emitter holds one more charge"), 1 },
		{ TEXT("Quick coil"), TEXT("The emitter charges a third faster"), 1 },
		{ TEXT("Heat sink"), TEXT("Each shot strains you less"), 1 },
		{ TEXT("Knee braces"), TEXT("You run an eighth faster"), 1 },
		{ TEXT("Grey cloth"), TEXT("They take longer to notice you"), 2 },
		{ TEXT("Spare heart"), TEXT("Two more lives"), 99 },
		{ TEXT("Long ear"), TEXT("A listening horn lasts twice as long"), 1 },
		{ TEXT("Soot coat"), TEXT("Broken lamps hide you better"), 1 },
	};
	static_assert(UE_ARRAY_COUNT(FindInfo) == static_cast<int32>(EFind::Count), "Every find needs its text");
	// What a floor of the descent can dare the player to do. The order and numbers match DARES in Web/game.js.
	const TCHAR* const DareInfo[] = { TEXT("let nothing chase you"), TEXT("fire only to open the way"), TEXT("do not be caught, and do not fall"), TEXT("do not stop to rest"), TEXT("ring two bells"), TEXT("put out three lamps") };
	constexpr int32 RingDare = 4;
	constexpr int32 LampDare = 5;            // this and the bells are things to do, so they cannot be lost
	constexpr int32 BellsToRing = 2;
	constexpr int32 LampsToBreak = 3;
	const TCHAR* const SaveSlot = TEXT("BlameSave");

	const FCityLevel Levels[] =
	{
		{ TEXT("Easy"), 0.6f, 0.88f, 4, 30.f },
		{ TEXT("Normal"), 1.f, 1.f, 3, 45.f },
		{ TEXT("Hard"), 1.35f, 1.06f, 2, 60.f },
	};
}

// Marks for a whole run of an act. The order is kept in the save, and matches MARKS in Web/game.js.
static const TCHAR* const MarkNames[] = { TEXT("Unseen"), TEXT("No shot wasted"), TEXT("Never lost") };
static constexpr int32 MarkKinds = UE_ARRAY_COUNT(MarkNames);
static constexpr int32 MarksPerLife = 12;      // every so many give one more life in the endless descent

FString ACityGameMode::ListMarks(int32 Bits) const
{
	FString Text;
	for (int32 i = 0; i < MarkKinds; ++i)
	{
		if (Bits >> i & 1)
		{
			Text += (Text.IsEmpty() ? TEXT("") : TEXT(", ")) + FString(MarkNames[i]);
		}
	}
	return Text;
}

int32 ACityGameMode::CountMarks(int32 Index) const
{
	int32 Total = 0;
	for (int32 i = 0; i < MarkKinds; ++i)
	{
		Total += Save->Marks[Index] >> i & 1;
	}
	return Total;
}

int32 ACityGameMode::ExtraLives() const
{
	int32 Total = 0;
	for (int32 i = 0; i < CityActs::Count; ++i)
	{
		Total += CountMarks(i);
	}
	return Total / MarksPerLife;
}

static FString Clock(float Seconds)
{
	const int32 Whole = FMath::RoundToInt(Seconds);
	return FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60);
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
	ActIndex = FMath::Clamp(Index, 0, CityActs::Count);     // Count itself is the endless descent
	if (IsDeep())
	{
		MakeFloor();
	}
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
	for (AMoth* Moth : Moths)
	{
		Moth->Destroy();
	}
	Moths.Reset();
	for (ACityBell* Bell : Bells)
	{
		Bell->Destroy();
	}
	Bells.Reset();
	for (ACityHorn* Horn : Horns)
	{
		Horn->Destroy();
	}
	Horns.Reset();
	ListenTime = 0.f;
	if (Mason)
	{
		Mason->Destroy();
		Mason = nullptr;
	}
	ReleaseEcho();
	for (ATram* Tram : Trams)
	{
		Tram->Destroy();
	}
	Trams.Reset();
	if (Porter)
	{
		Porter->Destroy();
		Porter = nullptr;
	}
	bMetMoth = false;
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
	City->DarkSight = CountFind(EFind::Soot) > 0 ? 0.4f : 0.55f;
	City->Build(Act);
	City->SetPowerDrops(ActIndex >= 2);
	StartSpot = FindPoint(TEXT('S'), FVector::ZeroVector);
	Rests.Reset();
	for (const FIntPoint& Cell : City->FindMarks(TEXT('H')))
	{
		Rests.Add(City->CellToWorld(Cell));
	}
	EdgeSpot = FindPoint(TEXT('E'), StartSpot);

	if (ActIndex > 0)
	{
		Mason = GetWorld()->SpawnActor<AMason>();
		Mason->Setup(StartSpot + FVector(3000.f, 0.f, 0.f));
	}
	for (const float FirstWait : { 6.f, 20.f })
	{
		ATram* Tram = GetWorld()->SpawnActor<ATram>();
		Tram->Setup(FirstWait);
		Trams.Add(Tram);
	}
	if (ActIndex >= 3)
	{
		Porter = GetWorld()->SpawnActor<APorter>();
		Porter->Setup();
	}
	// Bells hang on some of the lamps without a moth, and listening horns on some of the rest, from act 2 on.
	if (ActIndex > 0)
	{
		for (const FIntPoint& Cell : City->FindMarks(TEXT('L')))
		{
			if ((Cell.X * 7 + Cell.Y * 3) % 5 != 0 && (Cell.X * 5 + Cell.Y * 11) % 6 == 0)
			{
				ACityBell* Bell = GetWorld()->SpawnActor<ACityBell>();
				Bell->Setup(City->CellToWorld(Cell) + FVector(150.f, 150.f, 0.f), City->CellToWorld(Cell));
				Bells.Add(Bell);
			}
			else if ((Cell.X * 7 + Cell.Y * 3) % 5 != 0 && (Cell.X * 3 + Cell.Y * 5) % 9 == 0)
			{
				ACityHorn* Horn = GetWorld()->SpawnActor<ACityHorn>();
				Horn->Setup(City->CellToWorld(Cell) + FVector(150.f, 150.f, 0.f), City->CellToWorld(Cell));
				Horns.Add(Horn);
			}
		}
	}
	// Moths live at about one lamp in five, from act 3 on.
	if (ActIndex > 1)
	{
		for (const FIntPoint& Cell : City->FindMarks(TEXT('L')))
		{
			if ((Cell.X * 7 + Cell.Y * 3) % 5 == 0)
			{
				AMoth* Moth = GetWorld()->SpawnActor<AMoth>();
				Moth->Setup(City->CellToWorld(Cell) + FVector(0.f, 0.f, 430.f));
				Moths.Add(Moth);
			}
		}
	}

	// People, in map order.
	for (int32 Row = 0, Index2 = 0; Row < Act.Height; ++Row)
	{
		const FString Text(Act.Lines[Row]);
		for (int32 Col = 0; Col < Text.Len(); ++Col)
		{
			if ((Text[Col] == TEXT('n') || Text[Col] == TEXT('N')) && Index2 < Act.PeopleCount)
			{
				const FVector At = City->CellToWorld(FIntPoint(Row, Col));
				const FVector Toward = (RestSpot(NearestRest(At)) - At).GetSafeNormal2D();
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
		City->SetQuality(Save->Quality);
	}
}

/** Joins stretches of the City into a floor. Deeper floors are longer, and their enemies notice and run faster. */
int32 ACityGameMode::Today()
{
	return static_cast<int32>(FDateTime::UtcNow().ToUnixTimestamp() / 86400);
}

void ACityGameMode::SeedForDay(int32 Salt) const
{
	if (DescentDay > 0)
	{
		FMath::RandInit(DescentDay * 1009 + Floor * 31 + Salt);
	}
}

void ACityGameMode::EndSeed() const
{
	if (DescentDay > 0)
	{
		FMath::RandInit(static_cast<int32>(FDateTime::UtcNow().GetTicks() & 0x7fffffff));
	}
}

void ACityGameMode::BeginDescent(bool bOfTheDay)
{
	DescentDay = bOfTheDay ? Today() : 0;
	Floor = 1;
	Lives = FirstLives + (bOfTheDay ? 0 : ExtraLives());      // the day is the same for everyone
	bDescentOver = false;
	for (int32& Many : HeldFinds)
	{
		Many = 0;
	}
	StartAct(CityActs::Count, -1);
}

void ACityGameMode::MakeFloor()
{
	SeedForDay(0);
	DeepLines.Reset();
	const auto Join = [this](const CityActs::FStretch& Stretch)
	{
		for (int32 Row = 0; Row < Stretch.Height; ++Row)
		{
			DeepLines.Add(Stretch.Lines[Row]);
		}
	};
	constexpr int32 PartCount = UE_ARRAY_COUNT(CityActs::DeepParts);
	constexpr int32 ShelterCount = UE_ARRAY_COUNT(CityActs::DeepShelters);
	TArray<int32> Order;
	for (int32 i = 0; i < PartCount; ++i)
	{
		Order.Insert(i, FMath::RandRange(0, Order.Num()));
	}
	const int32 Length = FMath::Min(3 + Floor / 2, 7);
	Join(CityActs::DeepStarts[0]);
	for (int32 i = 0; i < Length; ++i)
	{
		Join(CityActs::DeepParts[Order[i]]);
		if (i == 1 && Floor % 4 == 0)
		{
			Join(CityActs::DeepHunts[0]);
		}
		if (i % 2 == 1 || Length < 4)
		{
			Join(CityActs::DeepShelters[FMath::RandRange(0, ShelterCount - 1)]);
		}
	}
	Join(CityActs::DeepEnds[0]);

	DeepPeople.Reset();
	for (const CityActs::FAct& Other : CityActs::All)
	{
		for (int32 i = 0; i < Other.PeopleCount; ++i)
		{
			if (FCString::Strcmp(Other.People[i].ScanResult, TEXT("GENE: ABSENT")) == 0)
			{
				DeepPeople.Insert(Other.People[i], FMath::RandRange(0, DeepPeople.Num()));
			}
		}
	}

	DeepName = FString::Printf(TEXT("Floor %d"), Floor);
	DeepAct = CityActs::FAct();
	DeepAct.Name = *DeepName;
	DeepAct.Intro = Floor > 1 ? TEXT("Further down. It is not smaller here.") : TEXT("Nobody has drawn this floor.");
	DeepAct.Outro = TEXT("There is another floor below.");
	DeepAct.PartnerLine = TEXT("");
	DeepAct.Partner = EPartner::None;
	DeepAct.Lines = DeepLines.GetData();
	DeepAct.Height = DeepLines.Num();
	DeepAct.People = DeepPeople.GetData();
	DeepAct.PeopleCount = DeepPeople.Num();
	DeepAct.Look = CityActs::All[FMath::RandRange(0, CityActs::Count - 1)].Look;
	static const EHazard Order4[] = { EHazard::None, EHazard::Wind, EHazard::Dark, EHazard::Tide };
	DeepAct.Hazard = Order4[(Floor - 1) % 4];
	SeedForDay(2);
	Dare = Floor > 1 ? FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(DareInfo)) - 1) : -1;
	EndSeed();
	bDareTold = false;
	bDareLostTold = false;
	bSecondFind = false;

	DeepLevel = Levels[Save ? FMath::Clamp(Save->Difficulty, 0, 2) : 1];
	DeepLevel.Notice *= FMath::Min(1.f + 0.06f * (Floor - 1), 1.6f);
	DeepLevel.Chase *= FMath::Min(1.f + 0.01f * (Floor - 1), 1.1f);
	DeepLevel.Notice *= FMath::Pow(0.85f, static_cast<float>(CountFind(EFind::Cloth)));
	DeepLevel.Charges += CountFind(EFind::Cell);
}

/** Three different finds to choose from, out of those the player can still carry. */
bool ACityGameMode::IsDareKept() const
{
	switch (Dare)
	{
	case 0:        return ActChases == 0;
	case 1:        return ActWaste == 0;
	case 2:        return ActDeaths == 0;
	case 3:        return ActRests == 0;
	case RingDare: return ActBells >= BellsToRing;
	case LampDare: return ActLamps >= LampsToBreak;
	default:       return false;
	}
}

FString ACityGameMode::DescribeDare() const
{
	if (!IsDeep() || Dare < 0)
	{
		return FString();
	}
	const FString State = IsDareKept() ? FString(TEXT("Kept so far.")) : Dare == RingDare ? FString::Printf(TEXT("%d of %d."), ActBells, BellsToRing)
		: Dare == LampDare ? FString::Printf(TEXT("%d of %d."), ActLamps, LampsToBreak) : FString(TEXT("Lost."));
	return FString::Printf(TEXT("Dare: %s. %s"), DareInfo[Dare], *State);
}

void ACityGameMode::TickDare()
{
	if (!IsDeep() || Dare < 0 || !bToldIntro || LineTime > 0.f)
	{
		return;
	}
	if (!bDareTold)
	{
		bDareTold = true;
		Say(FString::Printf(TEXT("A dare: %s. Keep it and take two things down."), DareInfo[Dare]), 6.f);
	}
	else if (!bDareLostTold && Dare < RingDare && !IsDareKept())
	{
		bDareLostTold = true;
		Say(TEXT("The dare is lost."), 3.f);
	}
}

void ACityGameMode::OfferFinds(int32 Salt)
{
	Offered.Reset();
	for (int32 i = 0; i < static_cast<int32>(EFind::Count); ++i)
	{
		if (HeldFinds[i] < FindInfo[i].Most)
		{
			Offered.Add(i);
		}
	}
	SeedForDay(Salt);
	while (Offered.Num() > 3)
	{
		Offered.RemoveAt(FMath::RandRange(0, Offered.Num() - 1));
	}
	EndSeed();
	OpenPage(EMenuPage::Finds);
}

void ACityGameMode::TakeFind(int32 Find)
{
	++HeldFinds[Find];
	if (Find == static_cast<int32>(EFind::Heart))
	{
		Lives += 2;
	}
	CityAudio::Play2D(GetWorld(), ECitySound::Rest, 0.7f);
	if (bSecondFind)
	{
		bSecondFind = false;
		OfferFinds(3);
		return;
	}
	StartAct(ActIndex, -1);
}

FString ACityGameMode::ListFinds() const
{
	FString List;
	for (int32 i = 0; i < static_cast<int32>(EFind::Count); ++i)
	{
		const int32 Many = CountFind(static_cast<EFind>(i));
		if (Many > 0)
		{
			List += (List.IsEmpty() ? TEXT("") : TEXT(",  ")) + FString(FindInfo[i].Name) + (Many > 1 ? FString::Printf(TEXT(" x%d"), Many) : FString());
		}
	}
	return List;
}

void ACityGameMode::EndDescent()
{
	bDescentOver = true;
	DeepAct.Outro = TEXT("The City closes over you.");
	CityAudio::Speak(GetWorld(), DeepAct.Outro);
	Result = FString::Printf(TEXT("You reached floor %d.  Your deepest finished floor is %d."), Floor, Save->DeepestFloor);
	Phase = ECityPhase::ActDone;
	PhaseTime = 2.f;       // the screen is already black
}

FVector ACityGameMode::RestSpot(int32 Index) const
{
	return Rests.IsValidIndex(Index) ? Rests[Index] : StartSpot;
}

int32 ACityGameMode::NearestRest(const FVector& At) const
{
	int32 Best = -1;
	for (int32 i = 0; i < Rests.Num(); ++i)
	{
		if (Best < 0 || FVector::Dist2D(Rests[i], At) < FVector::Dist2D(Rests[Best], At))
		{
			Best = i;
		}
	}
	return Best;
}

float ACityGameMode::GetMercy() const
{
	if (IsDeep() || (Save && Save->Difficulty > 1))
	{
		return 1.f;
	}
	return 1.f - 0.12f * FMath::Clamp(CaughtHere - 1, 0, 4);
}

const FCityLevel& ACityGameMode::GetLevel() const
{
	if (IsDeep())
	{
		return DeepLevel;
	}
	return Levels[Save ? FMath::Clamp(Save->Difficulty, 0, 2) : 1];
}

/** Adds a line to Saved/playtest.txt, so testers can send back what happened. */
void ACityGameMode::LogPlaytest(const FString& Text) const
{
	const FString Path = FPaths::ProjectSavedDir() + TEXT("playtest.txt");
	const FString Entry = FString::Printf(TEXT("Act %d %s, %d s: %s\n"), ActIndex + 1, GetLevel().Name, FMath::RoundToInt(ActSeconds), *Text);
	FFileHelper::SaveStringToFile(Entry, *Path, FFileHelper::EEncodingOptions::AutoDetect, &IFileManager::Get(), FILEWRITE_Append);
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
	if (!Save->bHasProgress && Save->HighestAct == 5)
	{
		Save->HighestAct = 6;     // finished when the game had six acts
	}
	if (!City)
	{
		BuildAct(0);
	}
	Save->Records.SetNumZeroed(CityActs::Count);
	Save->BestSeconds.SetNumZeroed(CityActs::Count);
	Save->Marks.SetNumZeroed(CityActs::Count);
	Save->Keys.SetNum(CityKeys::Count);
	for (int32 i = 0; i < CityKeys::Count; ++i)
	{
		if (!Save->Keys[i].IsEmpty())
		{
			MapKey(i, CityKeys::All()[i].Default, false);
		}
	}
	for (int32 i = 0; i < CityKeys::Count; ++i)
	{
		if (!Save->Keys[i].IsEmpty())
		{
			MapKey(i, KeyFor(i), true);
		}
	}
	Super::StartPlay();
	Drone = CityAudio::StartDrone(GetWorld());
	ApplySettings(true);
}

void ACityGameMode::StartAct(int32 Index, int32 AtRest)
{
	BuildAct(Index);
	Phase = ECityPhase::Playing;
	PhaseTime = 0.f;
	CardTime = CardSeconds;
	RestIndex = Rests.IsValidIndex(AtRest) ? AtRest : -1;
	bToldIntro = RestIndex >= 0;
	if (RestIndex >= 0)
	{
		City->SetSwitchesAbove(RestSpot(RestIndex).X);
	}
	ActSeconds = 0.f;
	Lesson = RestIndex >= 0 ? 6 : 0;
	LessonTime = -1.f;
	ActShots = 0;
	ActDeaths = 0;
	CaughtHere = 0;
	ActWaste = 0;
	ActChases = 0;
	ActRests = 0;
	ActBells = 0;
	ActLamps = 0;
	ActThrows = 0;
	ActAsh = 0;
	bWholeAct = RestIndex < 0;
	bClosing = false;
	bPartnerSaved = GetAct().bPartnerFromStart || (RestIndex >= 0 && GetAct().Partner != EPartner::None);
	OpenPage(EMenuPage::None);
	Line.Reset();
	ReturnToCheckpoint();
	Fade = 1.f;

	if (!IsDeep())
	{
		Save->bHasProgress = true;
		Save->Act = ActIndex;
		Save->RestIndex = RestIndex;
		Save->HighestAct = FMath::Max(Save->HighestAct, ActIndex);
		WriteSave();
	}
	if (RestIndex < 0)
	{
		PlayScene(CityActs::EScene::Intro);
	}
}

void ACityGameMode::FinishAct()
{
	if (Phase != ECityPhase::Playing)
	{
		return;
	}
	LogPlaytest(FString::Printf(TEXT("finished, %d deaths, %d shots"), ActDeaths, ActShots));
	bClosing = true;
	if (!PlayScene(CityActs::EScene::End))
	{
		CloseAct();
	}
}

TArray<FString> ACityGameMode::ReadRecords(int32 Index) const
{
	TArray<FString> Lines;
	if (Save && Save->Records.IsValidIndex(Index))
	{
		for (int32 i = 0; i < CityActs::All[Index].RecordCount; ++i)
		{
			Lines.Add((Save->Records[Index] >> i & 1) ? FString(CityActs::All[Index].Records[i]) : FString(TEXT(". . .")));
		}
	}
	return Lines;
}

void ACityGameMode::CloseAct()
{
	bClosing = false;
	if (IsDeep())
	{
		Save->DeepestFloor = FMath::Max(Save->DeepestFloor, Floor);
		if (DescentDay > 0)
		{
			Save->DayFloor = Save->Day == DescentDay ? FMath::Max(Save->DayFloor, Floor) : Floor;
			Save->Day = DescentDay;
		}
		Lives = FMath::Min(Lives + 1, MostLives + (DescentDay > 0 ? 0 : ExtraLives()) + 2 * CountFind(EFind::Heart));
		Result = FString::Printf(TEXT("Floor %d in %s.  Lives %d."), Floor, *Clock(ActSeconds), Lives);
		bSecondFind = Dare >= 0 && IsDareKept();
		if (Dare >= 0)
		{
			Result += bSecondFind ? TEXT("  Dare kept: take two.") : TEXT("  Dare lost.");
		}
		++Floor;
		Phase = ECityPhase::ActDone;
		PhaseTime = 0.f;
		CityAudio::Play2D(GetWorld(), ECitySound::Rest, 0.7f);
		CityAudio::Speak(GetWorld(), GetAct().Outro);
		WriteSave();
		return;
	}
	Result = FString::Printf(TEXT("Caught or lost %d times.  Shots %d.  Records %d of %d."), ActDeaths, ActShots, CountRecords(ActIndex), GetAct().RecordCount);
	if (bWholeAct)
	{
		float& Best = Save->BestSeconds[ActIndex];
		const bool bFaster = Best <= 0.f || ActSeconds < Best;
		Best = bFaster ? ActSeconds : Best;
		const int32 Bits = (ActChases == 0 ? 1 : 0) | (ActWaste == 0 ? 2 : 0) | (ActDeaths == 0 ? 4 : 0);
		Save->Marks[ActIndex] |= Bits;
		if (Bits != 0)
		{
			Result += TEXT("  Marks: ") + ListMarks(Bits) + TEXT(".");
		}
		Result = Clock(ActSeconds) + (bFaster ? TEXT(", your best.  ") : TEXT(".  ")) + Result;
	}
	Phase = ActIndex + 1 < CityActs::Count ? ECityPhase::ActDone : ECityPhase::Ended;
	PhaseTime = 0.f;
	CityAudio::Play2D(GetWorld(), ECitySound::Rest, 0.7f);
	CityAudio::Speak(GetWorld(), GetAct().Outro);
	if (Phase == ECityPhase::Ended)
	{
		Save->bHasProgress = false;
	}
	else
	{
		Save->Act = ActIndex + 1;
		Save->RestIndex = -1;
		Save->HighestAct = FMath::Max(Save->HighestAct, Save->Act);
	}
	WriteSave();
}

// ---------------------------------------------------------------- the film

void ACityGameMode::PlayFilm(bool bThenStart)
{
	bFilmThenStart = bThenStart;
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Movies/TheLastLamp.mp4"));
	if (!FPaths::FileExists(Path))
	{
		EndFilm();
		return;
	}
	if (!FilmPlayer)
	{
		FilmPlayer = NewObject<UMediaPlayer>(this);
		FilmPlayer->PlayOnOpen = true;
		FilmPicture = NewObject<UMediaTexture>(this);
		FilmPicture->AutoClear = true;
		FilmPicture->SetMediaPlayer(FilmPlayer);
		FilmPicture->UpdateResource();
		FilmSound = NewObject<UMediaSoundComponent>(this);
		FilmSound->SetMediaPlayer(FilmPlayer);
		FilmSound->bAllowSpatialization = false;
		FilmSound->RegisterComponent();
	}
	FilmSound->SetVolumeMultiplier(Save->Volume / 10.f);
	FilmSound->Start();
	OpenPage(EMenuPage::None);
	Line.Reset();
	LineTime = 0.f;
	FilmTime = 0.f;
	PhaseTime = 0.f;
	Phase = ECityPhase::Film;
	if (!FilmPlayer->OpenFile(Path))
	{
		EndFilm();
	}
}

/** Goes on when the film ends, fails, or never starts. */
void ACityGameMode::TickFilm(float DeltaSeconds)
{
	Prompt = PhaseTime > 1.5f && PhaseTime < 7.f ? TEXT("Enter  skip") : TEXT("");
	if (FilmPlayer->IsReady())
	{
		FilmTime += DeltaSeconds;
		if (FilmTime >= FilmPlayer->GetDuration().GetTotalSeconds() - 0.1)
		{
			EndFilm();
		}
	}
	else if (FilmPlayer->HasError() || PhaseTime > 5.f)
	{
		EndFilm();
	}
}

void ACityGameMode::EndFilm()
{
	if (FilmPlayer)
	{
		FilmPlayer->Close();
		FilmSound->Stop();
	}
	Fade = 1.f;
	Phase = ECityPhase::Title;
	PhaseTime = 0.f;
	if (bFilmThenStart)
	{
		StartAct(0, -1);
	}
	else
	{
		OpenPage(EMenuPage::Main);
	}
}

UTexture* ACityGameMode::GetFilm() const
{
	return Phase == ECityPhase::Film && FilmPlayer && FilmPlayer->IsReady() ? FilmPicture.Get() : nullptr;
}

// ---------------------------------------------------------------- cutscenes

void ACityGameMode::MakeSceneCamera()
{
	if (!SceneCamera)
	{
		SceneCamera = GetWorld()->SpawnActor<ACameraActor>();
		SceneCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
		SceneCamera->GetCameraComponent()->SetFieldOfView(84.f);
	}
}

void ACityGameMode::StartPhoto()
{
	APlayerController* Viewer = UGameplayStatics::GetPlayerController(this, 0);
	const AWanderer* Player = GetWanderer();
	if (!Viewer || !Player || Phase != ECityPhase::Playing)
	{
		return;
	}
	MakeSceneCamera();
	// It starts where the game's own camera is, which is never inside a wall.
	FVector From;
	Viewer->GetPlayerViewPoint(From, PhotoTurn);
	PhotoTurn.Roll = 0.f;
	SceneCamera->SetActorLocationAndRotation(From, PhotoTurn);
	Viewer->bShouldPerformFullTickWhenPaused = true;      // or the camera would stand still too
	Viewer->SetViewTargetWithBlend(SceneCamera, 0.f);
	PhotoHush = 0;
	OpenPage(EMenuPage::Photo);
}

void ACityGameMode::EndPhoto()
{
	if (APlayerController* Viewer = UGameplayStatics::GetPlayerController(this, 0))
	{
		Viewer->bShouldPerformFullTickWhenPaused = false;
		Viewer->SetViewTargetWithBlend(GetWanderer(), 0.f);
	}
	OpenPage(EMenuPage::Pause);
}

bool ACityGameMode::TickPhoto()
{
	APlayerController* Viewer = UGameplayStatics::GetPlayerController(this, 0);
	const AWanderer* Player = GetWanderer();
	if (!Viewer || !Player || !SceneCamera)
	{
		return true;
	}
	if (PhotoHush > 0)
	{
		// The picture is taken in the middle of a few frames with an empty screen.
		if (--PhotoHush == 2)
		{
			Viewer->ConsoleCommand(TEXT("HighResShot 1"));
		}
		return false;
	}
	const float DeltaSeconds = FMath::Min(static_cast<float>(FApp::GetDeltaTime()), 0.05f);
	const float LookSpeed = 0.5f + 0.4f * Save->Sensitivity;
	float TurnX = 0.f;
	float TurnY = 0.f;
	Viewer->GetInputMouseDelta(TurnX, TurnY);
	PhotoTurn.Yaw += TurnX * LookSpeed;
	PhotoTurn.Pitch = FMath::Clamp(static_cast<float>(PhotoTurn.Pitch) + TurnY * LookSpeed * (Save->bInvertY ? -1.f : 1.f), -85.f, 85.f);

	const auto Held = [this, Viewer](int32 Control) { return Viewer->IsInputKeyDown(KeyFor(Control)) ? 1.f : 0.f; };
	const FVector Ahead = PhotoTurn.Vector();
	const FVector Side = FRotator(0.f, PhotoTurn.Yaw + 90.f, 0.f).Vector();
	const FVector Way = Ahead * (Held(CityKeys::Forward) - Held(CityKeys::Back)) + Side * (Held(CityKeys::Right) - Held(CityKeys::Left)) + FVector(0.f, 0.f, Held(CityKeys::Jump) - Held(CityKeys::Sneak));
	const FVector From = SceneCamera->GetActorLocation();
	FVector To = From + Way * (DeltaSeconds * (Held(CityKeys::Run) > 0.f ? 1800.f : 600.f));
	// It stays near the player and outside the walls.
	const FVector Middle = Player->GetActorLocation();
	To = Middle + (To - Middle).GetClampedToMaxSize(3000.f);
	To.Z = FMath::Max(To.Z, 15.0);
	FHitResult Hit;
	FCollisionQueryParams Query(FName(TEXT("Photo")), false, Player);
	if (GetWorld()->LineTraceSingleByChannel(Hit, From, To + (To - From).GetSafeNormal() * 20.f, ECC_Visibility, Query))
	{
		To = From;
	}
	SceneCamera->SetActorLocationAndRotation(To, PhotoTurn);
	if (Viewer->WasInputKeyJustPressed(EKeys::LeftMouseButton) || Viewer->WasInputKeyJustPressed(EKeys::Enter))
	{
		PhotoHush = 4;
	}
	return true;
}

bool ACityGameMode::PlayScene(CityActs::EScene Scene)
{
	SceneKind = Scene;
	ShotIndex = -1;
	Phase = ECityPhase::Scene;
	MakeSceneCamera();
	NextShot();
	if (Phase != ECityPhase::Scene)
	{
		return false;
	}
	if (APlayerController* Viewer = UGameplayStatics::GetPlayerController(this, 0))
	{
		Viewer->SetViewTargetWithBlend(SceneCamera, 0.f);
	}
	return true;
}

/** Moves to the next shot of this scene. Leaves the scene phase when there are none left. */
void ACityGameMode::NextShot()
{
	const CityActs::FAct& Act = GetAct();
	do
	{
		++ShotIndex;
	}
	while (ShotIndex < Act.ShotCount && Act.Shots[ShotIndex].Scene != SceneKind);

	ShotTime = 0.f;
	if (ShotIndex >= Act.ShotCount)
	{
		Phase = ECityPhase::Playing;
		return;
	}
	Fade = FMath::Max(Fade, 0.85f);
	Say(Act.Shots[ShotIndex].Line, Act.Shots[ShotIndex].Seconds);
	TickScene(0.f);
}

FVector ACityGameMode::ScenePoint(TCHAR Mark, const float (&Start)[3], const float (&End)[3], float Alpha) const
{
	const AWanderer* Player = GetWanderer();
	FVector Base = StartSpot;
	if (Mark == TEXT('p'))
	{
		Base = Partner ? Partner->GetActorLocation() : (Player ? Player->GetFeet() : StartSpot);
	}
	else if (Mark != TEXT('S'))
	{
		Base = FindPoint(Mark, StartSpot);
	}
	return FVector(Base.X, Base.Y, 0.f) + FVector(FMath::Lerp(Start[0], End[0], Alpha), FMath::Lerp(Start[1], End[1], Alpha), FMath::Lerp(Start[2], End[2], Alpha));
}

void ACityGameMode::TickScene(float DeltaSeconds)
{
	const CityActs::FShot& Shot = GetAct().Shots[ShotIndex];
	ShotTime += DeltaSeconds;
	const float Linear = FMath::Clamp(ShotTime / Shot.Seconds, 0.f, 1.f);
	const float Alpha = Linear * Linear * (3.f - 2.f * Linear);
	const FVector From = ScenePoint(Shot.From, Shot.FromStart, Shot.FromEnd, Alpha);
	const FVector To = ScenePoint(Shot.To, Shot.ToStart, Shot.ToEnd, Alpha);
	SceneCamera->SetActorLocationAndRotation(From, (To - From).Rotation());
	Prompt = TEXT("Enter  skip");
	if (Linear >= 1.f)
	{
		NextShot();
		if (Phase != ECityPhase::Scene)
		{
			EndScene();
		}
	}
}

void ACityGameMode::SkipScene()
{
	// Not in the first moment, when keys may still be held from before.
	if (Page != EMenuPage::None || PhaseTime < 0.5f)
	{
		return;
	}
	if (Phase == ECityPhase::Scene)
	{
		EndScene();
	}
	else if (Phase == ECityPhase::Film)
	{
		EndFilm();
	}
}

void ACityGameMode::EndScene()
{
	Phase = ECityPhase::Playing;
	PhaseTime = 0.f;
	Line.Reset();
	LineTime = 0.f;
	Fade = 0.8f;
	CityAudio::Speak(GetWorld(), FString());
	APlayerController* Viewer = UGameplayStatics::GetPlayerController(this, 0);
	if (Viewer && GetWanderer())
	{
		Viewer->SetViewTargetWithBlend(GetWanderer(), 0.f);
	}
	if (bClosing)
	{
		CloseAct();
	}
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
		for (int32 i = 0; i < FMath::Min(From.Num(), To.Num()); ++i)
		{
			SpawnUnit(EUnitKind::Safeguard, City->CellToWorld(From[i]), City->CellToWorld(To[i]));
		}
	}
	for (const FIntPoint& Cell : City->FindMarks(TEXT('w')))
	{
		SpawnUnit(EUnitKind::Sentry, City->CellToWorld(Cell), City->CellToWorld(Cell));
	}
	for (const FIntPoint& Cell : City->FindMarks(TEXT('s')))
	{
		SpawnUnit(EUnitKind::Silicon, City->CellToWorld(Cell), City->CellToWorld(Cell));
	}
	for (const FIntPoint& Cell : City->FindMarks(TEXT('e')))
	{
		SpawnUnit(EUnitKind::Listener, City->CellToWorld(Cell), City->CellToWorld(Cell));
	}
}

void ACityGameMode::PlacePartner()
{
	if (Partner)
	{
		// A saved partner starts beside the player. Otherwise it waits at its mark.
		const FVector Beside = RestSpot(RestIndex) + FVector(0.f, 130.f, 0.f);
		Partner->PlaceAt(bPartnerSaved ? Beside : FindPoint(TEXT('C'), StartSpot), bPartnerSaved);
	}
}

void ACityGameMode::ReturnToCheckpoint()
{
	City->Restore();
	SpawnUnits();
	for (AMoth* Moth : Moths)
	{
		Moth->Scatter();
	}
	for (ACityBell* Bell : Bells)
	{
		Bell->MakeReady();
	}
	for (ACityHorn* Horn : Horns)
	{
		Horn->MakeReady();
	}
	ListenTime = 0.f;
	ReinforceTime = 0.f;
	bHunterRevealed = false;
	PlacePartner();
	const TArray<FIntPoint>& Trigger = City->FindMarks(TEXT('R'));
	if (RestIndex >= 0 && Trigger.Num() > 0 && RestSpot(RestIndex).X > City->CellToWorld(Trigger[0]).X)
	{
		// The hunter is already out, a long way back. Its entrance is not played again.
		bHunterRevealed = true;
		const FVector Entrance = FindPoint(TEXT('X'), StartSpot);
		SpawnUnit(EUnitKind::Hunter, Entrance, StartSpot);
		if (GetAct().bPartnerDiesAtReveal && Partner)
		{
			Partner->PlaceAt(Entrance, true);
			Partner->Die();
		}
	}
	if (AWanderer* Player = GetWanderer())
	{
		Player->Revive(RestSpot(RestIndex), 0.f);
	}
}

void ACityGameMode::RevealHunter()
{
	bHunterRevealed = true;
	SpawnUnit(EUnitKind::Hunter, FindPoint(TEXT('X'), EdgeSpot), StartSpot);
	if (GetAct().bPartnerDiesAtReveal && Partner && Partner->HasJoined())
	{
		Partner->Die();
	}
	PhaseTime = 0.f;
	PlayScene(CityActs::EScene::Reveal);
	if (IsDeep())
	{
		Say(TEXT("It has your scent."), 4.f);
		CityAudio::Play2D(GetWorld(), ECitySound::UnitShriek, 0.6f);
	}
}

// ---------------------------------------------------------------- events

void ACityGameMode::Say(const FString& Text, float Seconds)
{
	Line = Text;
	LineTime = Seconds;
	CityAudio::Speak(GetWorld(), Text);
}

void ACityGameMode::MeetMoth()
{
	if (!bMetMoth)
	{
		bMetMoth = true;
		Say(TEXT("It likes company. The others will hear it."), 3.5f);
	}
}

void ACityGameMode::ReportNoise(const FVector& At, float Radius)
{
	// Quiet sounds stay inside a pocket. A GBE blast does not.
	if (City->IsPocket(At) && Radius < 3000.f)
	{
		return;
	}
	// Nobody hears a footstep beside a firing vent.
	if (Radius < 2500.f && City->IsRoaring(At))
	{
		Radius *= 0.35f;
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
	ActWaste += City->DidCutSeal() ? 0 : 1;
	FVector Head = FVector::ZeroVector;
	if (City->BreakLamp(Start, End, Head))
	{
		LampOut();
	}
	CityAudio::Play2D(GetWorld(), ECitySound::BeamBlast, 1.f);
	City->Splash(Start, 2.f);
	City->Puff(Start + Direction * 140.f);
	City->Puff(FVector(End.X, End.Y, FMath::Max(60.0, static_cast<double>(End.Z))));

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
	for (AMoth* Moth : Moths)
	{
		if (Moth->IsFollowing())
		{
			Moth->Scatter();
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
	if (!Player)
	{
		return;
	}
	int32 Close = 0;
	for (const ASafeguardUnit* Unit : Units)
	{
		Close += IsValid(Unit) && FVector::Dist2D(Unit->GetActorLocation(), Player->GetActorLocation()) < NearCity ? 1 : 0;
	}
	if (Close >= MaxUnits)
	{
		return;
	}
	TArray<FVector> Options;
	for (const TCHAR Mark : { TEXT('P'), TEXT('1'), TEXT('2'), TEXT('3'), TEXT('4'), TEXT('5'), TEXT('6'), TEXT('7'), TEXT('8') })
	{
		for (const FIntPoint& Cell : City->FindMarks(Mark))
		{
			const FVector At = City->CellToWorld(Cell);
			const float Distance = FVector::Dist2D(At, Player->GetActorLocation());
			if (Distance > 2000.f && Distance < NearCity)
			{
				Options.Add(At);
			}
		}
	}
	while (Options.Num() > 0)
	{
		const int32 Pick = FMath::RandRange(0, Options.Num() - 1);
		TArray<FVector> Route;
		if (City->FindPath(Options[Pick], LastBlast, Route))
		{
			SpawnUnit(EUnitKind::Safeguard, Options[Pick], LastBlast)->Investigate(LastBlast);
			return;
		}
		Options.RemoveAt(Pick);
	}
}

bool ACityGameMode::GuardianStrike(const FVector& From)
{
	for (int32 i = Units.Num() - 1; i >= 0; --i)
	{
		ASafeguardUnit* Unit = Units[i];
		if (IsValid(Unit) && Unit->GetKind() != EUnitKind::Hunter && Unit->GetKind() != EUnitKind::Sentry && Unit->GetState() == EUnitState::Chase && FVector::Dist2D(Unit->GetActorLocation(), From) < 1000.f)
		{
			Unit->Destruct();
			Units.RemoveAt(i);
			return true;
		}
	}
	return false;
}

bool ACityGameMode::KeeperLure(const FVector& From)
{
	const AWanderer* Player = GetWanderer();
	for (ASafeguardUnit* Unit : Units)
	{
		if (!Player || !IsValid(Unit) || (Unit->GetKind() != EUnitKind::Safeguard && Unit->GetKind() != EUnitKind::Listener) || Unit->GetState() != EUnitState::Chase || FVector::Dist2D(Unit->GetActorLocation(), From) > 1800.f)
		{
			continue;
		}
		const FVector Away = (Unit->GetActorLocation() - Player->GetActorLocation()).GetSafeNormal2D();
		const FVector Spot = City->CellToWorld(City->NearestWalkable(City->WorldToCell(Unit->GetActorLocation() + Away * 1600.f)));
		City->BurstDebris(Spot + FVector(0.f, 0.f, 60.f), 10, 260.f);
		CityAudio::PlayAt(GetWorld(), ECitySound::Switch, Spot, 1.f, 4000.f);
		Unit->Distract(Spot);
		return true;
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
	bLostToFall = Reason == ELoss::Fell;
	++ActDeaths;
	if (Reason != ELoss::Fell && Reason != ELoss::Burned)
	{
		++CaughtHere;
	}
	if (const AWanderer* Fallen = GetWanderer())
	{
		const FIntPoint Where = City->WorldToCell(Fallen->GetActorLocation());
		LogPlaytest(FString::Printf(TEXT("%s at row %d col %d"), Reason == ELoss::Fell ? TEXT("fell") : (Reason == ELoss::Burned ? TEXT("burned") : (Reason == ELoss::ChildTaken ? TEXT("child taken") : TEXT("caught"))), Where.X, Where.Y));
	}
	PhaseTime = 0.f;
	Say(Reason == ELoss::Fell ? TEXT("There is no bottom.") : (Reason == ELoss::Burned ? TEXT("The heat takes everything.") : (Reason == ELoss::ChildTaken ? TEXT("They took the child.") : TEXT("Unregistered human removed."))), 3.f);
	CityAudio::Play2D(GetWorld(), Reason == ELoss::Fell ? ECitySound::Impact : Reason == ELoss::Burned ? ECitySound::Steam : ECitySound::UnitShriek, 0.8f);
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

TArray<FVector> ACityGameMode::ListBells() const
{
	TArray<FVector> Spots;
	for (const ACityBell* Bell : Bells)
	{
		Spots.Add(Bell->GetActorLocation());
	}
	return Spots;
}

TArray<FVector> ACityGameMode::ListHorns() const
{
	TArray<FVector> Spots;
	for (const ACityHorn* Horn : Horns)
	{
		Spots.Add(Horn->GetActorLocation());
	}
	return Spots;
}

void ACityGameMode::LampOut()
{
	++ActLamps;
	if (!bMetDark)
	{
		bMetDark = true;
		Say(TEXT("It is dark here now. They see less in the dark."), 4.5f);
	}
}

ACityHorn* ACityGameMode::NearHorn(const FVector& At) const
{
	for (ACityHorn* Horn : Horns)
	{
		if (Horn->CanListen(At))
		{
			return Horn;
		}
	}
	return nullptr;
}

TArray<FVector> ACityGameMode::GetHeard() const
{
	TArray<FVector> Heard;
	if (ListenTime > 0.f)
	{
		for (ASafeguardUnit* Unit : Units)
		{
			// It hears what moves. Sentries and sleeping Silicon Life make no sound.
			if (IsValid(Unit) && Unit->GetKind() != EUnitKind::Sentry && !Unit->IsAsleep() && FVector::Dist2D(Unit->GetActorLocation(), ListenSpot) < ListenRadius)
			{
				Heard.Add(Unit->GetActorLocation());
			}
		}
	}
	return Heard;
}

ACityBell* ACityGameMode::NearBell(const FVector& At) const
{
	for (ACityBell* Bell : Bells)
	{
		if (Bell->CanWind(At))
		{
			return Bell;
		}
	}
	return nullptr;
}

void ACityGameMode::TryRest()
{
	AWanderer* Player = GetWanderer();
	bool bOpened = false;
	if (Player && City->ThrowSwitch(Player->GetActorLocation(), bOpened))
	{
		Player->PlayThrow(0.4f, 0.9f, 1.1f);
		const int32 Left = City->CountSwitches(false);
		if (bOpened)
		{
			Say(TEXT("Something opens, further on."), 4.f);
			CityAudio::Play2D(GetWorld(), ECitySound::Rumble, 0.8f);
		}
		else
		{
			Line = FString::Printf(TEXT("%d of %d."), City->CountSwitches(true), City->CountSwitches(true) + Left);
			LineTime = 3.f;
		}
		ReportNoise(Player->GetActorLocation(), 2600.f);
		return;
	}
	const int32 Nearest = Player ? NearestRest(Player->GetActorLocation()) : -1;
	if (Nearest >= 0 && FVector::Dist2D(Player->GetActorLocation(), Rests[Nearest]) < 350.f)
	{
		if (RestIndex != Nearest)
		{
			CaughtHere = 0;
		}
		RestIndex = Nearest;
		++ActRests;
		bPartnerSaved = Partner && Partner->HasJoined();
		Player->Refill();
		// A partner who has not joined yet still waits here after loading, so this is safe to save.
		if (!IsDeep())
		{
			Save->Act = ActIndex;
			Save->RestIndex = !GetAct().bPartnerFromStart && Partner && !bPartnerSaved ? -1 : RestIndex;
			WriteSave();
		}
		RestBlink = 2.5f;
		Say(TEXT("You sleep. The City keeps building."), 4.f);
		CityAudio::Play2D(GetWorld(), ECitySound::Rest, 0.6f);
		return;
	}
	if (ACityBell* Bell = Player ? NearBell(Player->GetActorLocation()) : nullptr)
	{
		Bell->Wind();
		++ActBells;
		Player->PlayThrow(0.4f, 0.9f, 1.1f);
		Say(TEXT("It rings soon. Be somewhere else."), 3.f);
	}
	else if (ACityHorn* Horn = Player ? NearHorn(Player->GetActorLocation()) : nullptr)
	{
		Horn->Listen();
		ListenSpot = Horn->GetActorLocation();
		ListenRadius = Horn->ListenDistance;
		ListenTime = Horn->ListenSeconds * (CountFind(EFind::Ear) > 0 ? 2.f : 1.f);
		CityAudio::PlayAt(GetWorld(), ECitySound::Scan, ListenSpot, 0.35f, 1500.f);
		Say(GetHeard().Num() > 0 ? TEXT("You hear them through the walls.") : TEXT("Nothing moves near here."), 3.f);
	}
}

int32 ACityGameMode::CountRecords(int32 Index) const
{
	return Save && Save->Records.IsValidIndex(Index) ? FMath::CountBits(static_cast<uint64>(static_cast<uint32>(Save->Records[Index]))) : 0;
}

/** Charge cells are taken only when there is room for them. Records are read by walking up to them. */
void ACityGameMode::TakeFinds(AWanderer* Player)
{
	const FVector At = Player->GetActorLocation();
	if (Player->NeedsCharge() && City->TakeFind(At, TEXT('g')) >= 0)
	{
		Player->AddCharge();
		Player->Gesture(CityMoves::EMove::Look, 0.02f, 0.5f, 1.6f, 0.25f);
		CityAudio::Play2D(GetWorld(), ECitySound::Rest, 0.5f);
		if (LineTime <= 0.f)
		{
			Line = TEXT("One more charge.");
			LineTime = 2.5f;
		}
	}
	const int32 Record = LineTime <= 0.f ? City->TakeFind(At, TEXT('i')) : -1;
	if (Record >= 0 && Record < GetAct().RecordCount)
	{
		Player->Gesture(CityMoves::EMove::Look, 0.05f, 0.75f, 1.f, 0.3f);
		Say(GetAct().Records[Record], 6.f);
		Save->Records[ActIndex] |= 1 << Record;
		WriteSave();
		StartEcho(At);
	}
}

void ACityGameMode::ReleaseEcho()
{
	if (Echo)
	{
		Echo->Destroy();
		Echo = nullptr;
	}
}

/** Whoever left the record walks on, to a place to rest or to the end of the act. */
void ACityGameMode::StartEcho(const FVector& From)
{
	ReleaseEcho();
	// The next place to rest comes first, then the end of the act. If a sealed door is in the way, it goes back to the nearest one.
	TArray<FVector> Goals = Rests;
	Goals.Add(EdgeSpot);
	const auto Cost = [&From](const FVector& Spot) { return Spot.X > From.X + 800.f ? Spot.X - From.X : 1000000.0 + FMath::Abs(Spot.X - From.X); };
	Goals.Sort([&Cost](const FVector& A, const FVector& B) { return Cost(A) < Cost(B); });
	Echo = GetWorld()->SpawnActor<AEcho>();
	bool bFound = false;
	for (int32 i = 0; i < Goals.Num() && !bFound; ++i)
	{
		bFound = FVector::Dist2D(Goals[i], From) > 800.f && Echo->Setup(From, Goals[i]);
	}
	if (!bFound)
	{
		ReleaseEcho();
		return;
	}
	CityAudio::PlayAt(GetWorld(), ECitySound::Scan, From, 0.4f, 2500.f);
}

/** Teaches the controls in act 1. Each lesson waits for its place, then stays until the player has done it. */
void ACityGameMode::Teach(const AWanderer* Player, float DeltaSeconds)
{
	static const int32 Places[] = { 0, 3, 5, 13, 15, 16, 29, 33, 38 };
	if (ActIndex != 0 || Lesson >= static_cast<int32>(UE_ARRAY_COUNT(Places)) || City->IsPocket(Player->GetActorLocation()))
	{
		return;
	}
	const FVector At = Player->GetActorLocation();
	const float Yaw = Player->GetControlRotation().Yaw;
	if (LessonTime < 0.f)
	{
		if (At.X >= Places[Lesson] * ACityGenerator::TileSize && CardTime <= 0.f)
		{
			LessonTime = 0.f;
			LessonYaw = Yaw;
		}
		return;
	}

	FString Text;
	bool bDone = false;
	switch (Lesson)
	{
	case 0:
		Text = FString::Printf(TEXT("%s %s %s %s  walk"), *KeyName(CityKeys::Forward), *KeyName(CityKeys::Left), *KeyName(CityKeys::Back), *KeyName(CityKeys::Right));
		bDone = FVector::Dist2D(At, StartSpot) > 260.f;
		break;
	case 1:
		Text = TEXT("Move the mouse to look");
		bDone = FMath::Abs(FRotator::NormalizeAxis(Yaw - LessonYaw)) > 25.f;
		break;
	case 2:
		Text = FString::Printf(TEXT("Hold %s to run. Running is loud"), *KeyName(CityKeys::Run));
		bDone = Player->GetVelocity().Size2D() > 450.f;
		break;
	case 3:
		Text = FString::Printf(TEXT("%s  sneak. Hide behind low blocks"), *KeyName(CityKeys::Sneak));
		bDone = Player->IsSneaking();
		break;
	case 4:
		Text = TEXT("Listen. Faster clicking means it is hunting you");
		bDone = LessonTime > 6.f;
		break;
	case 5:
		Text = FString::Printf(TEXT("Hold %s for your map"), *KeyName(CityKeys::Map));
		bDone = Player->IsMapHeld();
		break;
	case 6:
		Text = FString::Printf(TEXT("%s  throw a bolt. They go to the sound, not to you"), *KeyName(CityKeys::Throw));
		bDone = ActThrows > 0;
		break;
	case 7:
		Text = FString::Printf(TEXT("%s  throw a flask of ash. Eyes cannot see through it"), *KeyName(CityKeys::Ash));
		bDone = ActAsh > 0;
		break;
	default:
		Text = FString::Printf(TEXT("Hold %s to cut through the sealed wall. Then run"), *KeyName(CityKeys::Fire));
		bDone = ActShots > 0;
		break;
	}
	LessonTime += DeltaSeconds;
	if (Prompt.IsEmpty())
	{
		Prompt = Text;
	}
	if ((LessonTime > 1.f && bDone) || LessonTime > 25.f)
	{
		++Lesson;
		LessonTime = -1.f;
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
			return;
		}
	}
	if (!bToldIntro && CardTime <= 0.f)
	{
		bToldIntro = true;
		Say(GetAct().Intro, 5.f);
	}
	TickDare();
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

	const FIntPoint Under = City->WorldToCell(At);
	if (City->SecondsToFire(Under) <= 0.f && At.Z < 300.f && FVector::Dist2D(At, City->CellToWorld(Under)) < 180.f)
	{
		PlayerCaught(ELoss::Burned);
		return;
	}

	const float ToEdge = FVector::Dist2D(At, EdgeSpot);
	if (City->IsNearSwitch(At))
	{
		Prompt = KeyName(CityKeys::Rest) + TEXT("  throw the switch");
	}
	else if (Rests.Num() > 0 && FVector::Dist2D(At, RestSpot(NearestRest(At))) < 350.f)
	{
		Prompt = KeyName(CityKeys::Rest) + TEXT("  rest and save");
	}
	else if (GetAct().bScanToFinish && ToEdge < 900.f)
	{
		Prompt = KeyName(CityKeys::Scan) + TEXT("  scan");
	}
	else if (!GetAct().bScanToFinish && ToEdge < 300.f)
	{
		// Partners who are alive must arrive too.
		const bool bAlone = Partner && !Partner->IsDead() && (!Partner->HasJoined() || FVector::Dist2D(Partner->GetActorLocation(), At) > PartnerRange);
		if (City->CountSwitches(false) > 0)
		{
			Prompt = FString::Printf(TEXT("Shut. Switches left behind: %d"), City->CountSwitches(false));
		}
		else if (bAlone)
		{
			Prompt = TEXT("Not alone.");
		}
		else
		{
			FinishAct();
		}
	}

	if (Prompt.IsEmpty() && NearBell(At))
	{
		Prompt = KeyName(CityKeys::Rest) + TEXT("  wind the bell");
	}
	if (Prompt.IsEmpty() && NearHorn(At))
	{
		Prompt = KeyName(CityKeys::Rest) + TEXT("  listen");
	}
	ListenTime = FMath::Max(0.f, ListenTime - DeltaSeconds);
	if (Echo && Echo->IsOver())
	{
		ReleaseEcho();
	}
	if (Echo && !bMetEcho && LineTime <= 0.f)
	{
		bMetEcho = true;
		Say(TEXT("An echo. It still walks to where it was safe."), 4.5f);
	}
	if (!bToldLamp && ActIndex > 0 && ActSeconds > 50.f)
	{
		bToldLamp = true;
		if (!bMetDark)
		{
			Say(TEXT("A bolt can put out a lamp. They see less in the dark."), 5.f);
		}
	}
	if (!bMetDrop && City->IsPowerLow())
	{
		bMetDrop = true;
		Say(TEXT("The power drops. They see less until it returns."), 4.5f);
	}
	if (Prompt.IsEmpty() && City->IsHazardComing() && City->GetHazardCount() < 3)
	{
		static const TCHAR* const Hints[] = { TEXT(""), TEXT("Wind. Get behind a wall, or sneak to hold on"), TEXT("The water is rising. Slow and loud, but sneak and it hides you"), TEXT("The lamps are failing. They will see less and hear more") };
		Prompt = Hints[static_cast<int32>(City->GetHazardKind())];
	}
	TakeFinds(Player);
	Teach(Player, DeltaSeconds);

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
	case ECityPhase::Film:
		TickFilm(DeltaSeconds);
		break;
	case ECityPhase::Scene:
		TickScene(DeltaSeconds);
		break;
	case ECityPhase::Playing:
		CardTime -= DeltaSeconds;
		ActSeconds += DeltaSeconds;
		TickPlaying(DeltaSeconds);
		WantFade = (RestBlink > 0.8f || (Player && Player->IsBlackedOut())) ? 1.f : 0.f;
		break;
	case ECityPhase::Lost:
		WantFade = 1.f;
		if (PhaseTime > 2.6f && IsDeep() && --Lives <= 0)
		{
			EndDescent();
		}
		else if (PhaseTime > 2.6f)
		{
			ReturnToCheckpoint();
			if (AWanderer* Risen = GetWanderer(); Risen && !bLostToFall)
			{
				Risen->Gesture(CityMoves::EMove::GetUp, 0.f, 1.f, 1.5f, 0.01f);
			}
			Phase = ECityPhase::Playing;
			PhaseTime = 0.f;
			if (IsDeep())
			{
				Line = FString::Printf(TEXT("Lives left: %d"), Lives);
				LineTime = 4.f;
			}
		}
		break;
	case ECityPhase::ActDone:
		WantFade = PhaseTime > 2.f ? 1.f : 0.f;
		if (PhaseTime > 7.f && Page == EMenuPage::None)
		{
			if (bDescentOver)
			{
				Phase = ECityPhase::Title;
				Line.Reset();
				LineTime = 0.f;
				OpenPage(EMenuPage::Main);
			}
			else if (IsDeep())
			{
				OfferFinds();
			}
			else
			{
				StartAct(ActIndex + 1, -1);
			}
		}
		break;
	case ECityPhase::Ended:
		WantFade = PhaseTime > 4.f ? 1.f : 0.f;
		break;
	default:
		break;
	}
	Fade = FMath::FInterpConstantTo(Fade, WantFade, DeltaSeconds, 1.1f);

	// Music is rare: the title, a chase, the ending, and the places where people live.
	FString Music;
	if (Phase == ECityPhase::Title)
	{
		Music = TEXT("title");
	}
	else if (Phase == ECityPhase::Ended || (Phase == ECityPhase::Scene && SceneKind == CityActs::EScene::End))
	{
		Music = TEXT("ending");
	}
	else if (Phase == ECityPhase::Playing && Player)
	{
		if (City->IsPocket(Player->GetActorLocation()))
		{
			Music = TEXT("shelter");
		}
		for (const ASafeguardUnit* Unit : Units)
		{
			if (IsValid(Unit) && Unit->GetState() == EUnitState::Chase && FVector::Dist2D(Unit->GetActorLocation(), Player->GetActorLocation()) < 5000.f)
			{
				Music = TEXT("chase");
			}
		}
	}
	CityAudio::PlayMusic(GetWorld(), Music);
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
		Put(EMenuItem::Film, TEXT("Watch the film"));
		Put(EMenuItem::Acts, TEXT("Acts"));
		Put(EMenuItem::Records, TEXT("Records"));
		if (Save && Save->HighestAct > 0)
		{
			Put(EMenuItem::Descend, Save->DeepestFloor > 0 ? FString::Printf(TEXT("Endless descent  (deepest floor %d)"), Save->DeepestFloor) : FString(TEXT("Endless descent")));
			Put(EMenuItem::Daily, Save->Day == Today() ? FString::Printf(TEXT("Descent of the day  (floor %d)"), Save->DayFloor) : FString(TEXT("Descent of the day")));
		}
		Put(EMenuItem::Difficulty, FString::Printf(TEXT("Difficulty  <  %s  >"), Levels[FMath::Clamp(Save->Difficulty, 0, 2)].Name));
		Put(EMenuItem::Settings, TEXT("Settings"));
		Put(EMenuItem::Controls, TEXT("Controls"));
		Put(EMenuItem::Credits, TEXT("Credits"));
		Put(EMenuItem::Quit, TEXT("Quit"));
		break;
	case EMenuPage::Pause:
		Put(EMenuItem::Resume, TEXT("Resume"));
		if (!IsDeep())
		{
			Put(EMenuItem::Retry, TEXT("Return to checkpoint"));     // in the descent it would save a life
		}
		if (Phase == ECityPhase::Playing)
		{
			Put(EMenuItem::Photo, TEXT("Photo mode"));
		}
		Put(EMenuItem::Settings, TEXT("Settings"));
		Put(EMenuItem::Controls, TEXT("Controls"));
		Put(EMenuItem::ToTitle, TEXT("Title screen"));
		break;
	case EMenuPage::Finds:
		for (const int32 Find : Offered)
		{
			Put(EMenuItem::Find, FString::Printf(TEXT("%s.  %s"), FindInfo[Find].Name, FindInfo[Find].Text), Find);
		}
		break;
	case EMenuPage::Settings:
		Put(EMenuItem::Volume, FString::Printf(TEXT("Volume  <  %d  >"), Save->Volume));
		Put(EMenuItem::Voices, Save->bVoices ? TEXT("Voices  <  On  >") : TEXT("Voices  <  Off  >"));
		Put(EMenuItem::Music, Save->bMusic ? TEXT("Music  <  On  >") : TEXT("Music  <  Off  >"));
		Put(EMenuItem::Difficulty, FString::Printf(TEXT("Difficulty  <  %s  >"), Levels[FMath::Clamp(Save->Difficulty, 0, 2)].Name));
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
			Put(EMenuItem::PlayAct, FString::Printf(TEXT("%d  %s   records %d / %d"), i + 1, CityActs::All[i].Name, CountRecords(i), CityActs::All[i].RecordCount) + (Save->Marks[i] ? FString::Printf(TEXT("   marks %d / %d"), CountMarks(i), MarkKinds) : FString()) + (Save->BestSeconds[i] > 0.f ? TEXT("   best ") + Clock(Save->BestSeconds[i]) : FString()), i);
		}
		Put(EMenuItem::Back, TEXT("Back"));
		break;
	case EMenuPage::Records:
		for (int32 i = 0; i <= Save->HighestAct; ++i)
		{
			Put(EMenuItem::Records, FString::Printf(TEXT("%d  %s"), i + 1, CityActs::All[i].Name), i);
		}
		Put(EMenuItem::Back, TEXT("Back"));
		break;
	case EMenuPage::Credits:
		Put(EMenuItem::Back, TEXT("Back"));
		break;
	case EMenuPage::Controls:
		for (int32 i = 0; i < CityKeys::Count; ++i)
		{
			Put(EMenuItem::Rebind, FString::Printf(TEXT("%s:  %s"), CityKeys::All()[i].Label, Waiting == i ? TEXT("press a key") : *KeyName(i)), i);
		}
		Put(EMenuItem::ResetKeys, TEXT("Reset keys"));
		Put(EMenuItem::Back, TEXT("Back"));
		break;
	default:
		break;
	}
	return Menu;
}

FKey ACityGameMode::KeyFor(int32 Control) const
{
	const bool bChanged = Save && Save->Keys.IsValidIndex(Control) && !Save->Keys[Control].IsEmpty();
	return bChanged ? FKey(FName(*Save->Keys[Control])) : CityKeys::All()[Control].Default;
}

FString ACityGameMode::KeyName(int32 Control) const
{
	return KeyFor(Control).GetDisplayName().ToString();
}

/** Adds or removes one key in the engine's input mappings. */
void ACityGameMode::MapKey(int32 Control, const FKey& Key, bool bAdd) const
{
	UInputSettings* Input = UInputSettings::GetInputSettings();
	const CityKeys::FControl& Item = CityKeys::All()[Control];
	if (Item.AxisScale != 0.f)
	{
		const FInputAxisKeyMapping Axis(FName(Item.Mapping), Key, Item.AxisScale);
		bAdd ? Input->AddAxisMapping(Axis) : Input->RemoveAxisMapping(Axis);
	}
	else
	{
		const FInputActionKeyMapping Action(FName(Item.Mapping), Key);
		bAdd ? Input->AddActionMapping(Action) : Input->RemoveActionMapping(Action);
	}
}

void ACityGameMode::ChangeKey(int32 Control, const FKey& Key)
{
	const FKey Old = KeyFor(Control);
	MapKey(Control, Old, false);
	for (int32 i = 0; i < CityKeys::Count; ++i)
	{
		if (i != Control && KeyFor(i) == Key)
		{
			// Two controls never share a key: the other one takes the old key.
			MapKey(i, Key, false);
			Save->Keys[i] = Old.GetFName().ToString();
			MapKey(i, Old, true);
		}
	}
	Save->Keys[Control] = Key == CityKeys::All()[Control].Default ? FString() : Key.GetFName().ToString();
	MapKey(Control, Key, true);
}

void ACityGameMode::PollRebind()
{
	const APlayerController* Viewer = UGameplayStatics::GetPlayerController(this, 0);
	if (Waiting < 0 || !Viewer || GFrameCounter <= WaitingFrom + 1)
	{
		return;
	}
	TArray<FKey> Keys;
	EKeys::GetAllKeys(Keys);
	for (const FKey& Key : Keys)
	{
		if (Key.IsDigital() && !Key.IsGamepadKey() && !Key.IsTouch() && Key != EKeys::AnyKey && Viewer->WasInputKeyJustPressed(Key))
		{
			if (Key != EKeys::Escape)
			{
				ChangeKey(Waiting, Key);
				WriteSave();
			}
			Waiting = -1;
			WaitingFrom = GFrameCounter;
			return;
		}
	}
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
	if (Waiting >= 0 || GFrameCounter <= WaitingFrom + 1)
	{
		return;
	}
	switch (Page)
	{
	case EMenuPage::None:
		if (Phase == ECityPhase::Playing || Phase == ECityPhase::Scene)
		{
			OpenPage(EMenuPage::Pause);
			SetFrozen(true);
		}
		else if (Phase == ECityPhase::Film || (Phase == ECityPhase::Ended && PhaseTime > 14.f))
		{
			MenuAccept();
		}
		break;
	case EMenuPage::Pause:
		OpenPage(EMenuPage::None);
		SetFrozen(false);
		break;
	case EMenuPage::Main:
	case EMenuPage::Finds:      // one has to be chosen
		break;
	case EMenuPage::Photo:
		EndPhoto();
		break;
	default:
		OpenPage(ParentPage);
		break;
	}
}

void ACityGameMode::MenuMove(int32 Step)
{
	if (Waiting >= 0 || GFrameCounter <= WaitingFrom + 1)
	{
		return;
	}
	const int32 Count = GetMenu().Num();
	if (Count > 0)
	{
		MenuIndex = (MenuIndex + Step + Count) % Count;
	}
}

void ACityGameMode::MenuAdjust(int32 Step)
{
	const TArray<FMenuEntry> Menu = GetMenu();
	if (Waiting >= 0 || (Page != EMenuPage::Settings && Page != EMenuPage::Main) || !Menu.IsValidIndex(MenuIndex))
	{
		return;
	}
	bool bVideo = false;
	switch (Menu[MenuIndex].Item)
	{
	case EMenuItem::Volume:      Save->Volume = FMath::Clamp(Save->Volume + Step, 0, 10); break;
	case EMenuItem::Sensitivity: Save->Sensitivity = FMath::Clamp(Save->Sensitivity + Step, 0, 10); break;
	case EMenuItem::Brightness:  Save->Brightness = FMath::Clamp(Save->Brightness + Step, 0, 10); break;
	case EMenuItem::Voices:      Save->bVoices = !Save->bVoices; break;
	case EMenuItem::Music:       Save->bMusic = !Save->bMusic; break;
	case EMenuItem::Difficulty:  Save->Difficulty = FMath::Clamp(Save->Difficulty + Step, 0, 2); break;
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
	if (Waiting >= 0 || GFrameCounter <= WaitingFrom + 1)
	{
		return;
	}
	if (Page == EMenuPage::None)
	{
		SkipScene();
		if (Phase == ECityPhase::Ended && PhaseTime > 14.f)
		{
			Phase = ECityPhase::Title;
			BuildAct(0);
			RestIndex = -1;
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
	case EMenuItem::Continue: StartAct(Save->Act, Save->RestIndex); break;
	case EMenuItem::NewGame:  PlayFilm(true); break;
	case EMenuItem::Film:     PlayFilm(false); break;
	case EMenuItem::Photo:    StartPhoto(); break;
	case EMenuItem::Find:     TakeFind(Entry.Value); break;
	case EMenuItem::PlayAct:
		SetFrozen(false);
		StartAct(Entry.Value, -1);
		break;
	case EMenuItem::Acts:     OpenPage(EMenuPage::Acts); break;
	case EMenuItem::Descend:
		BeginDescent(false);
		break;
	case EMenuItem::Daily:
		BeginDescent(true);
		break;
	case EMenuItem::Records:
		if (Page == EMenuPage::Main)
		{
			OpenPage(EMenuPage::Records);
		}
		break;
	case EMenuItem::Settings: OpenPage(EMenuPage::Settings); break;
	case EMenuItem::Controls: OpenPage(EMenuPage::Controls); break;
	case EMenuItem::Credits:  OpenPage(EMenuPage::Credits); break;
	case EMenuItem::Back:     OpenPage(ParentPage); break;
	case EMenuItem::Resume:   TogglePause(); break;
	case EMenuItem::Rebind:
		Waiting = Entry.Value;
		WaitingFrom = GFrameCounter;
		break;
	case EMenuItem::ResetKeys:
		for (int32 i = 0; i < CityKeys::Count; ++i)
		{
			MapKey(i, KeyFor(i), false);
		}
		for (int32 i = 0; i < CityKeys::Count; ++i)
		{
			Save->Keys[i].Reset();
			MapKey(i, KeyFor(i), true);
		}
		WriteSave();
		break;
	case EMenuItem::Retry:
		TogglePause();
		if (Phase == ECityPhase::Scene)
		{
			bClosing = false;
			EndScene();
		}
		ReturnToCheckpoint();
		Fade = 1.f;
		break;
	case EMenuItem::ToTitle:
		SetFrozen(false);
		if (Phase == ECityPhase::Scene)
		{
			bClosing = false;
			EndScene();
		}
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
	CityAudio::SetVoices(Save->bVoices);
	CityAudio::SetMusic(Save->bMusic);
	City->SetBrightness(Save->Brightness);
	City->SetQuality(Save->Quality);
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
