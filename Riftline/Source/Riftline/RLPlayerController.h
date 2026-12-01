#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "RLPlayerController.generated.h"

class ARLCharacter;

UENUM()
enum class ERLTouchButton : uint8
{
	None,
	Fire,
	FireLeft,
	Jump,
	Crouch,
	Reload,
	Aim,
	Swap,
};

struct FRLTouchButtonLayout
{
	ERLTouchButton Id = ERLTouchButton::None;
	FVector2D Center = FVector2D::ZeroVector;
	float Radius = 0.f;
	FString Label;
};

/**
 * Controlador del jugador con controles tactiles propios (sin assets):
 * joystick dinamico a la izquierda, arrastre para mirar a la derecha y botones de accion.
 * En Android/iOS se activan solos; en PC se fuerzan con la consola: rl.TouchUI 1
 */
UCLASS()
class RIFTLINE_API ARLPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ARLPlayerController();

	bool IsTouchUIEnabled() const;
	float GetUIScale() const;
	TArray<FRLTouchButtonLayout> GetTouchLayout() const;
	bool IsButtonHeld(ERLTouchButton Button) const;
	/** Devuelve true si el joystick esta activo, con su centro, la posicion del pomo y el radio (pixeles). */
	bool GetJoystick(FVector2D& OutOrigin, FVector2D& OutKnob, float& OutRadius) const;

	UPROPERTY(EditAnywhere, Category = "Riftline") float TouchLookSensitivity = 0.16f;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

private:
	enum class ETouchRole : uint8 { Move, Look, Button };

	struct FActiveTouch
	{
		ETouchRole Role = ETouchRole::Look;
		ERLTouchButton Button = ERLTouchButton::None;
		FVector2D Origin = FVector2D::ZeroVector;
		FVector2D Last = FVector2D::ZeroVector;
	};

	TMap<int32, FActiveTouch> Touches;
	FVector2D MoveVector = FVector2D::ZeroVector;
	bool bTouchSprinting = false;

	ARLCharacter* GetRLCharacter() const;
	FVector2D GetViewSize() const;
	float GetJoystickRadius() const { return 130.f * GetUIScale(); }

	void OnTouchPressed(ETouchIndex::Type FingerIndex, FVector Location);
	void OnTouchMoved(ETouchIndex::Type FingerIndex, FVector Location);
	void OnTouchReleased(ETouchIndex::Type FingerIndex, FVector Location);

	void PressButton(ERLTouchButton Button);
	void ReleaseButton(ERLTouchButton Button);
	void UpdateJoystick(const FActiveTouch& Touch);
};
