#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RLHUD.generated.h"

class ARLCharacter;
class ARLPlayerController;

/** HUD dibujado con Canvas: mira, vida/escudo, municion, marcadores de impacto y controles tactiles. */
UCLASS()
class RIFTLINE_API ARLHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	float Scale = 1.f;

	void DrawCrosshair(const ARLCharacter* Char);
	void DrawHitFeedback(const ARLCharacter* Char);
	void DrawVitals(const ARLCharacter* Char);
	void DrawWeaponInfo(const ARLCharacter* Char);
	void DrawMovementState(const ARLCharacter* Char);
	void DrawTouchControls(const ARLPlayerController* PC);
	void DrawDeathScreen();

	void DrawCircle(const FVector2D& Center, float Radius, const FLinearColor& Color, bool bFilled, float Thickness = 2.f);
	void DrawCenteredText(const FString& Text, const FVector2D& Center, const FLinearColor& Color, float TextScale);
	void DrawBar(float X, float Y, float W, float H, float Fraction, const FLinearColor& Fill, const FLinearColor& Back);
};
