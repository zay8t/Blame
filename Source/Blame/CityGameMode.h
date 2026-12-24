// Runs the game: acts, checkpoints, noise, partners, menus, settings and saving.
#pragma once
#include "CoreMinimal.h"
#include "CityActs.h"
#include "GameFramework/GameModeBase.h"
#include "CityGameMode.generated.h"

class ACityGenerator;
class APartner;
class ASafeguardUnit;
class ASurvivor;
class AWanderer;
class UCitySave;
class USoundWaveProcedural;
enum class EUnitKind : uint8;

enum class ECityPhase : uint8 { Title, Playing, Lost, ActDone, Ended };
enum class ELoss : uint8 { Caught, Fell, ChildTaken };
enum class EMenuPage : uint8 { None, Main, Pause, Settings, Acts, Controls };
enum class EMenuItem : uint8
{
	Continue, NewGame, Acts, Settings, Controls, Quit,
	Resume, Retry, ToTitle,
	Volume, Sensitivity, InvertY, Brightness, Quality, Fullscreen,
	PlayAct, Back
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
	const CityActs::FAct& GetAct() const { return CityActs::All[ActIndex]; }
	int32 GetActNumber() const { return ActIndex + 1; }
	/** 1 while the act's title card is showing, fading to 0. */
	float GetCardAlpha() const;
	float GetTremor() const;
	float GetFade() const { return Fade; }
	const FString& GetLine() const { return Line; }
	const FString& GetPrompt() const { return Prompt; }

	void Say(const FString& Text, float Seconds);
	void ReportNoise(const FVector& At, float Radius);
	FVector FireBeam(const FVector& Start, const FVector& Direction, float Length);
	void PlayerCaught(ELoss Reason);
	void ScanFrom(const FVector& At);
	void TryRest();
	/** The guardian destroys one unit that is chasing the player nearby. */
	bool GuardianStrike(const FVector& From);

	EMenuPage GetPage() const { return Page; }
	int32 GetMenuIndex() const { return MenuIndex; }
	TArray<FMenuEntry> GetMenu() const;
	void TogglePause();
	void MenuMove(int32 Step);
	void MenuAdjust(int32 Step);
	void MenuAccept();

private:
	void BuildAct(int32 Index);
	void StartAct(int32 Index, bool bAtRest);
	void FinishAct();
	void SpawnUnits();
	ASafeguardUnit* SpawnUnit(EUnitKind Kind, const FVector& From, const FVector& To);
	void SendReinforcement();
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
	UPROPERTY() TObjectPtr<USoundWaveProcedural> Drone;
	UPROPERTY() TObjectPtr<UCitySave> Save;

	ECityPhase Phase = ECityPhase::Title;
	EMenuPage Page = EMenuPage::Main;
	EMenuPage ParentPage = EMenuPage::Main;
	int32 MenuIndex = 0;
	int32 ActIndex = 0;
	FVector StartSpot = FVector::ZeroVector;
	FVector RestSpot = FVector::ZeroVector;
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
	float FallenTime = 0.f;
	bool bAtRestPoint = false;
	bool bPartnerSaved = false;
	bool bHunterRevealed = false;
	bool bToldIntro = false;
};
