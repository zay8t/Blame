// Runs the game: acts, checkpoints, noise, partners, menus, settings and saving.
#pragma once
#include "CoreMinimal.h"
#include "CityActs.h"
#include "CityKeys.h"
#include "GameFramework/GameModeBase.h"
#include "CityGameMode.generated.h"

class ACameraActor;
class UMediaPlayer;
class UMediaSoundComponent;
class UMediaTexture;
class UTexture;
class ACityGenerator;
class APartner;
class ASafeguardUnit;
class ASurvivor;
class ACityBell;
class ACityHorn;
class AMoth;
class AEcho;
class AMason;
class APorter;
class ATram;
class AWanderer;
class UCitySave;
class USoundWaveProcedural;
enum class EUnitKind : uint8;

enum class ECityPhase : uint8 { Title, Film, Scene, Playing, Lost, ActDone, Ended };
enum class ELoss : uint8 { Caught, Fell, ChildTaken, Burned };
enum class EMenuPage : uint8 { None, Main, Pause, Settings, Acts, Controls, Credits, Records, Photo, Finds };
enum class EMenuItem : uint8
{
	Continue, NewGame, Acts, Settings, Controls, Quit,
	Resume, Retry, ToTitle,
	Volume, Sensitivity, InvertY, Brightness, Quality, Fullscreen,
	Voices, Music, Credits, Records, Descend, Daily, Difficulty, Rebind, ResetKeys,
	PlayAct, Film, Photo, Find, Back
};

/** What the player can carry down the endless descent. One is chosen after each floor. The order and numbers match FINDS in Web/game.js. */
enum class EFind : uint8 { Boots, Satchel, Cell, Coil, Sink, Braces, Cloth, Heart, Ear, Soot, Count };

/** What the difficulty setting changes. */
struct FCityLevel
{
	const TCHAR* Name;
	float Notice;           // how fast enemies notice the player
	float Chase;            // how fast they run
	int32 Charges;
	float TrickleSeconds;   // an empty emitter regains one charge after this long, so nobody gets stuck
};

struct FMenuEntry
{
	EMenuItem Item = EMenuItem::Back;
	FString Text;
	int32 Value = 0;
};

UCLASS()
class BLAME_API ACityGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACityGameMode();
	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

	bool IsPlaying() const { return Phase == ECityPhase::Playing && Page == EMenuPage::None; }
	ECityPhase GetPhase() const { return Phase; }
	ACityGenerator* GetCity() const { return City; }
	APartner* GetPartner() const { return Partner; }
	const CityActs::FAct& GetAct() const { return IsDeep() ? DeepAct : CityActs::All[ActIndex]; }
	/** In the endless descent, where floors are joined from stretches of the City at random. */
	bool IsDeep() const { return ActIndex >= CityActs::Count; }
	int32 GetActNumber() const { return ActIndex + 1; }
	/** 1 while the act's title card is showing, fading to 0. */
	float GetCardAlpha() const;
	float GetTremor() const;
	float GetPhaseTime() const { return PhaseTime; }
	float GetFade() const { return Fade; }
	const FString& GetLine() const { return Line; }
	const FString& GetPrompt() const { return Prompt; }

	/** The film's picture while it plays, or null. */
	UTexture* GetFilm() const;

	const FCityLevel& GetLevel() const;
	/** Caught again and again from the same place to rest, the player is noticed a little more slowly each time. Not on Hard or in the descent. */
	float GetMercy() const;
	/** How many of this find the player carries. Always 0 outside the descent. */
	int32 CountFind(EFind Find) const { return IsDeep() ? HeldFinds[static_cast<int32>(Find)] : 0; }
	/** The names of everything carried, for the pause menu. */
	FString ListFinds() const;
	/** The dare of this floor and how it stands, or nothing. */
	FString DescribeDare() const;
	/** True while a kept dare still gives a second find. */
	bool HasSecondFind() const { return bSecondFind; }
	void SkipScene();
	bool IsLostToFall() const { return bLostToFall; }
	bool IsScene(CityActs::EScene Kind) const { return Phase == ECityPhase::Scene && SceneKind == Kind; }
	void CountShot() { ++ActShots; }
	/** Something other than the hunter, which always knows the way, began to chase the player. */
	void CountChase() { ++ActChases; }
	/** The marks of an act as words, or an empty text. */
	FString ListMarks(int32 Bits) const;
	int32 CountMarks(int32 Index) const;
	int32 ExtraLives() const;
	void CountThrow() { ++ActThrows; }
	void CountAsh() { ++ActAsh; }
	/** The first moth of an act to follow the player explains itself. */
	void MeetMoth();
	/** How the act went, for the end card. */
	const FString& GetResult() const { return Result; }
	/** The records read so far in an act. Unread ones are dots. */
	TArray<FString> ReadRecords(int32 Index) const;
	FString KeyName(int32 Control) const;
	/** Called every frame by the HUD, which also runs while the game is paused. */
	void PollRebind();
	/** Photo mode: the game stands still and the camera flies. Also called by the HUD. Returns false while a picture is being taken, when nothing may be drawn. */
	bool TickPhoto();

	void Say(const FString& Text, float Seconds);
	void ReportNoise(const FVector& At, float Radius);
	FVector FireBeam(const FVector& Start, const FVector& Direction, float Length);
	void PlayerCaught(ELoss Reason);
	void ScanFrom(const FVector& At);
	void TryRest();
	/** Where the bells and the listening horns are, for the sketch map. */
	TArray<FVector> ListBells() const;
	TArray<FVector> ListHorns() const;
	/** Counts a lamp the player put out, and tells them once what it is good for. */
	void LampOut();
	/** Where the machines are that a listening horn hears now. Empty when none is in use. */
	TArray<FVector> GetHeard() const;
	/** 1 while a horn is in use, and falls to 0 in its last second. */
	float GetListenAlpha() const { return FMath::Clamp(ListenTime, 0.f, 1.f); }
	/** A horn within reach that can be used now, or null. */
	ACityHorn* NearHorn(const FVector& At) const;
	/** A bell within reach that can be wound now, or null. */
	ACityBell* NearBell(const FVector& At) const;
	/** The guardian destroys one unit that is chasing the player nearby. */
	bool GuardianStrike(const FVector& From);
	/** The keeper throws a lamp, and one unit nearby goes to look at it instead. */
	bool KeeperLure(const FVector& From);

	EMenuPage GetPage() const { return Page; }
	int32 GetMenuIndex() const { return MenuIndex; }
	TArray<FMenuEntry> GetMenu() const;
	void TogglePause();
	void MenuMove(int32 Step);
	void MenuAdjust(int32 Step);
	void MenuAccept();

private:
	void BuildAct(int32 Index);
	void StartAct(int32 Index, int32 AtRest);
	void FinishAct();
	void CloseAct();
	/** Plays the short film in Content/Movies. Goes on to act 1 or back to the title afterwards. */
	void PlayFilm(bool bThenStart);
	void TickFilm(float DeltaSeconds);
	void EndFilm();
	bool PlayScene(CityActs::EScene Scene);
	void NextShot();
	void EndScene();
	void TickScene(float DeltaSeconds);
	FVector ScenePoint(TCHAR Mark, const float (&Start)[3], const float (&End)[3], float Alpha) const;
	FVector RestSpot(int32 Index) const;
	int32 NearestRest(const FVector& At) const;
	FKey KeyFor(int32 Control) const;
	void MapKey(int32 Control, const FKey& Key, bool bAdd) const;
	void ChangeKey(int32 Control, const FKey& Key);
	void Teach(const AWanderer* Player, float DeltaSeconds);
	void LogPlaytest(const FString& Text) const;
	void SpawnUnits();
	ASafeguardUnit* SpawnUnit(EUnitKind Kind, const FVector& From, const FVector& To);
	void SendReinforcement();
	int32 CountRecords(int32 Index) const;
	void TakeFinds(AWanderer* Player);
	void RevealHunter();
	void ReturnToCheckpoint();
	void PlacePartner();
	void TickPlaying(float DeltaSeconds);
	void OpenPage(EMenuPage NewPage);
	void SetFrozen(bool bFrozen);
	void ApplySettings(bool bVideo);
	void WriteSave();
	FVector FindPoint(TCHAR Mark, const FVector& Otherwise) const;
	AWanderer* GetWanderer() const;

	UPROPERTY() TObjectPtr<ACityGenerator> City;
	UPROPERTY() TObjectPtr<APartner> Partner;
	UPROPERTY() TObjectPtr<AActor> StartPoint;
	UPROPERTY() TArray<TObjectPtr<ASafeguardUnit>> Units;
	UPROPERTY() TArray<TObjectPtr<ASurvivor>> Survivors;
	UPROPERTY() TArray<TObjectPtr<AMoth>> Moths;
	UPROPERTY() TArray<TObjectPtr<ACityBell>> Bells;
	UPROPERTY() TArray<TObjectPtr<ACityHorn>> Horns;
	FVector ListenSpot = FVector::ZeroVector;
	float ListenRadius = 0.f;
	float ListenTime = 0.f;
	bool bMetMoth = false;
	UPROPERTY() TObjectPtr<AMason> Mason;
	UPROPERTY() TObjectPtr<AEcho> Echo;
	UPROPERTY() TObjectPtr<APorter> Porter;
	UPROPERTY() TArray<TObjectPtr<ATram>> Trams;
	UPROPERTY() TObjectPtr<USoundWaveProcedural> Drone;
	UPROPERTY() TObjectPtr<UCitySave> Save;
	UPROPERTY() TObjectPtr<ACameraActor> SceneCamera;
	void StartPhoto();
	void EndPhoto();
	void MakeSceneCamera();
	FRotator PhotoTurn = FRotator::ZeroRotator;
	int32 PhotoHush = 0;       // frames left with nothing drawn on the screen
	UPROPERTY() TObjectPtr<UMediaPlayer> FilmPlayer;
	UPROPERTY() TObjectPtr<UMediaTexture> FilmPicture;
	UPROPERTY() TObjectPtr<UMediaSoundComponent> FilmSound;
	float FilmTime = 0.f;
	bool bFilmThenStart = false;
	bool bLostToFall = false;

	ECityPhase Phase = ECityPhase::Title;
	EMenuPage Page = EMenuPage::Main;
	EMenuPage ParentPage = EMenuPage::Main;
	int32 MenuIndex = 0;
	int32 ActIndex = 0;

	// The endless descent. DeepAct points into the arrays below it.
	void MakeFloor();
	void BeginDescent(bool bOfTheDay);
	/** In the descent of the day, makes the next random choices the same for everyone on that day. Salt keeps the uses apart. */
	void SeedForDay(int32 Salt) const;
	void EndSeed() const;
	static int32 Today();
	void EndDescent();
	void OfferFinds(int32 Salt = 1);
	bool IsDareKept() const;
	void TickDare();
	int32 Dare = -1;           // from the second floor on. Keep it and choose two finds
	bool bDareTold = false;
	bool bDareLostTold = false;
	bool bSecondFind = false;
	void TakeFind(int32 Find);
	int32 HeldFinds[static_cast<int32>(EFind::Count)] = {};
	TArray<int32> Offered;
	CityActs::FAct DeepAct = CityActs::All[0];
	FCityLevel DeepLevel;
	FString DeepName;
	TArray<const TCHAR*> DeepLines;
	TArray<CityActs::FPerson> DeepPeople;
	int32 Floor = 1;
	int32 DescentDay = 0;      // 0 in the ordinary endless descent
	bool bMetDrop = false;
	bool bMetDark = false;
	bool bToldLamp = false;
	bool bMetEcho = false;
	void ReleaseEcho();
	void StartEcho(const FVector& From);
	int32 Lives = 0;
	bool bDescentOver = false;

	FVector StartSpot = FVector::ZeroVector;
	TArray<FVector> Rests;
	FVector EdgeSpot = FVector::ZeroVector;
	FVector LastBlast = FVector::ZeroVector;
	FString Line;
	FString Prompt;
	float LineTime = 0.f;
	float PhaseTime = 0.f;
	float CardTime = 0.f;
	float Fade = 1.f;
	float RestBlink = 0.f;
	float ImpactTime = 12.f;
	float ReinforceTime = 0.f;
	float ShotTime = 0.f;
	float ActSeconds = 0.f;
	int32 RestIndex = -1;
	int32 ShotIndex = -1;
	int32 ActShots = 0;
	int32 ActDeaths = 0;
	int32 CaughtHere = 0;    // since the last new place to rest
	int32 ActWaste = 0;      // shots that opened no sealed wall
	int32 ActChases = 0;
	int32 ActRests = 0;
	int32 ActBells = 0;
	int32 ActLamps = 0;
	int32 ActThrows = 0;
	int32 ActAsh = 0;
	bool bWholeAct = false;      // played from the start, so its time counts
	FString Result;
	int32 Waiting = -1;          // the control waiting for a new key
	uint64 WaitingFrom = 0;
	CityActs::EScene SceneKind = CityActs::EScene::Intro;
	bool bClosing = false;
	int32 Lesson = 0;            // first steps, act 1 only
	float LessonTime = -1.f;     // below zero while waiting for its place
	float LessonYaw = 0.f;
	bool bPartnerSaved = false;
	bool bHunterRevealed = false;
	bool bToldIntro = false;
};
