// Almost no UI: menus, a line of text, a fade, and a rough map that must be held open.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "CityHUD.generated.h"

class ACityGameMode;
class ACityGenerator;

UCLASS()
class BLAME_API ACityHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawCentred(const FString& Text, float Y, float Scale, float Alpha);
	void DrawCredits(float Top);
	void DrawMenu(const ACityGameMode* Mode);
	void DrawSketchMap(const ACityGenerator* City);
	void Stroke(const FVector2D& A, const FVector2D& B, int32 Seed);
};
