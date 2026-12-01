#include "RLPlayerController.h"

#include "RLCharacter.h"
#include "RLCharacterMovementComponent.h"

#include "Components/InputComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarRLTouchUI(
	TEXT("rl.TouchUI"),
	-1,
	TEXT("Controles tactiles de Riftline: -1 = automatico (solo movil), 0 = desactivados, 1 = forzados."),
	ECVF_Default);

ARLPlayerController::ARLPlayerController()
{
	bShowMouseCursor = false;
}

void ARLPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController())
	{
		SetInputMode(FInputModeGameOnly());
	}
}

bool ARLPlayerController::IsTouchUIEnabled() const
{
	const int32 Mode = CVarRLTouchUI.GetValueOnGameThread();
	if (Mode >= 0)
	{
		return Mode == 1;
	}
	return PLATFORM_ANDROID || PLATFORM_IOS;
}

FVector2D ARLPlayerController::GetViewSize() const
{
	int32 X = 0;
	int32 Y = 0;
	GetViewportSize(X, Y);
	return FVector2D(FMath::Max(X, 1), FMath::Max(Y, 1));
}

float ARLPlayerController::GetUIScale() const
{
	return GetViewSize().Y / 1080.f;
}

TArray<FRLTouchButtonLayout> ARLPlayerController::GetTouchLayout() const
{
	const FVector2D View = GetViewSize();
	const float S = GetUIScale();
	const float W = View.X;
	const float H = View.Y;

	auto Make = [S](ERLTouchButton Id, float X, float Y, float R, const TCHAR* Label)
	{
		FRLTouchButtonLayout B;
		B.Id = Id;
		B.Center = FVector2D(X, Y);
		B.Radius = R * S;
		B.Label = Label;
		return B;
	};

	return {
		Make(ERLTouchButton::Fire,     W - 300.f * S, H - 330.f * S, 100.f, TEXT("FUEGO")),
		Make(ERLTouchButton::Jump,     W - 130.f * S, H - 160.f * S,  72.f, TEXT("SALTAR")),
		Make(ERLTouchButton::Crouch,   W - 320.f * S, H - 120.f * S,  60.f, TEXT("AGACHAR")),
		Make(ERLTouchButton::Reload,   W - 470.f * S, H - 200.f * S,  52.f, TEXT("RECARGAR")),
		Make(ERLTouchButton::Aim,      W - 130.f * S, H - 400.f * S,  60.f, TEXT("APUNTAR")),
		Make(ERLTouchButton::Swap,     W * 0.5f,      H - 90.f * S,   58.f, TEXT("ARMA")),
		Make(ERLTouchButton::FireLeft, 240.f * S,     H - 560.f * S,  68.f, TEXT("FUEGO")),
	};
}

bool ARLPlayerController::IsButtonHeld(ERLTouchButton Button) const
{
	for (const TPair<int32, FActiveTouch>& Pair : Touches)
	{
		if (Pair.Value.Role == ETouchRole::Button && Pair.Value.Button == Button)
		{
			return true;
		}
	}
	return false;
}

bool ARLPlayerController::GetJoystick(FVector2D& OutOrigin, FVector2D& OutKnob, float& OutRadius) const
{
	OutRadius = GetJoystickRadius();
	for (const TPair<int32, FActiveTouch>& Pair : Touches)
	{
		if (Pair.Value.Role == ETouchRole::Move)
		{
			OutOrigin = Pair.Value.Origin;
			const FVector2D Offset = Pair.Value.Last - Pair.Value.Origin;
			OutKnob = OutOrigin + Offset.GetClampedToMaxSize(OutRadius);
			return true;
		}
	}
	// Posicion de reposo para dibujar el joystick inactivo.
	const FVector2D View = GetViewSize();
	OutOrigin = FVector2D(260.f * GetUIScale(), View.Y - 260.f * GetUIScale());
	OutKnob = OutOrigin;
	return false;
}

ARLCharacter* ARLPlayerController::GetRLCharacter() const
{
	return Cast<ARLCharacter>(GetPawn());
}

void ARLPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindTouch(IE_Pressed, this, &ARLPlayerController::OnTouchPressed);
	InputComponent->BindTouch(IE_Repeat, this, &ARLPlayerController::OnTouchMoved);
	InputComponent->BindTouch(IE_Released, this, &ARLPlayerController::OnTouchReleased);
}

void ARLPlayerController::OnTouchPressed(ETouchIndex::Type FingerIndex, FVector Location)
{
	if (!IsTouchUIEnabled())
	{
		return;
	}

	const FVector2D Point(Location.X, Location.Y);
	FActiveTouch Touch;
	Touch.Origin = Point;
	Touch.Last = Point;

	for (const FRLTouchButtonLayout& Button : GetTouchLayout())
	{
		if (FVector2D::Distance(Point, Button.Center) <= Button.Radius * 1.15f)
		{
			Touch.Role = ETouchRole::Button;
			Touch.Button = Button.Id;
			break;
		}
	}

	if (Touch.Role != ETouchRole::Button)
	{
		const bool bLeftSide = Point.X < GetViewSize().X * 0.45f;
		bool bJoystickInUse = false;
		for (const TPair<int32, FActiveTouch>& Pair : Touches)
		{
			bJoystickInUse |= Pair.Value.Role == ETouchRole::Move;
		}
		Touch.Role = (bLeftSide && !bJoystickInUse) ? ETouchRole::Move : ETouchRole::Look;
	}

	Touches.Add(static_cast<int32>(FingerIndex), Touch);

	if (Touch.Role == ETouchRole::Button)
	{
		PressButton(Touch.Button);
	}
}

void ARLPlayerController::OnTouchMoved(ETouchIndex::Type FingerIndex, FVector Location)
{
	FActiveTouch* Touch = Touches.Find(static_cast<int32>(FingerIndex));
	if (!Touch)
	{
		return;
	}

	const FVector2D Point(Location.X, Location.Y);
	const FVector2D Delta = Point - Touch->Last;
	Touch->Last = Point;

	switch (Touch->Role)
	{
	case ETouchRole::Move:
		UpdateJoystick(*Touch);
		break;

	case ETouchRole::Button:
		// Los botones de disparo tambien sirven para apuntar arrastrando (como en muchos shooters moviles).
		if (Touch->Button != ERLTouchButton::Fire && Touch->Button != ERLTouchButton::FireLeft)
		{
			break;
		}
		[[fallthrough]];
	case ETouchRole::Look:
		if (ARLCharacter* Char = GetRLCharacter())
		{
			const float K = TouchLookSensitivity / FMath::Max(GetUIScale(), 0.1f);
			Char->LookInput(FVector2D(Delta.X, -Delta.Y) * K);
		}
		break;
	}
}

void ARLPlayerController::OnTouchReleased(ETouchIndex::Type FingerIndex, FVector Location)
{
	FActiveTouch Touch;
	if (!Touches.RemoveAndCopyValue(static_cast<int32>(FingerIndex), Touch))
	{
		return;
	}

	if (Touch.Role == ETouchRole::Move)
	{
		MoveVector = FVector2D::ZeroVector;
		if (bTouchSprinting)
		{
			bTouchSprinting = false;
			if (ARLCharacter* Char = GetRLCharacter())
			{
				Char->SetSprintHeld(false);
			}
		}
	}
	else if (Touch.Role == ETouchRole::Button)
	{
		ReleaseButton(Touch.Button);
	}
}

void ARLPlayerController::UpdateJoystick(const FActiveTouch& Touch)
{
	const float Radius = GetJoystickRadius();
	const FVector2D Offset = Touch.Last - Touch.Origin;
	const FVector2D Clamped = Offset.GetClampedToMaxSize(Radius) / Radius;
	MoveVector = FVector2D(Clamped.X, -Clamped.Y);
	if (MoveVector.Size() < 0.12f)
	{
		MoveVector = FVector2D::ZeroVector;
	}

	// Empujar el joystick hasta arriba activa el sprint automatico.
	const bool bWantSprint = Offset.Size() >= Radius * 0.95f && MoveVector.Y > 0.8f;
	if (bWantSprint != bTouchSprinting)
	{
		bTouchSprinting = bWantSprint;
		if (ARLCharacter* Char = GetRLCharacter())
		{
			Char->SetSprintHeld(bWantSprint);
		}
	}
}

void ARLPlayerController::PressButton(ERLTouchButton Button)
{
	ARLCharacter* Char = GetRLCharacter();
	if (!Char)
	{
		return;
	}
	switch (Button)
	{
	case ERLTouchButton::Fire:
	case ERLTouchButton::FireLeft:
		Char->StartFire();
		break;
	case ERLTouchButton::Jump:
		Char->Jump();
		break;
	case ERLTouchButton::Crouch:
		Char->ToggleCrouch();
		break;
	case ERLTouchButton::Reload:
		Char->Reload();
		break;
	case ERLTouchButton::Aim:
		Char->ToggleAiming();
		break;
	case ERLTouchButton::Swap:
		Char->CycleWeapon();
		break;
	default:
		break;
	}
}

void ARLPlayerController::ReleaseButton(ERLTouchButton Button)
{
	ARLCharacter* Char = GetRLCharacter();
	if (!Char)
	{
		return;
	}
	switch (Button)
	{
	case ERLTouchButton::Fire:
	case ERLTouchButton::FireLeft:
		if (!IsButtonHeld(ERLTouchButton::Fire) && !IsButtonHeld(ERLTouchButton::FireLeft))
		{
			Char->StopFire();
		}
		break;
	case ERLTouchButton::Jump:
		Char->StopJumping();
		break;
	default:
		break;
	}
}

void ARLPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	ARLCharacter* Char = GetRLCharacter();
	if (!Char)
	{
		return;
	}

	if (!MoveVector.IsNearlyZero())
	{
		Char->MoveInput(MoveVector);
	}

	// Disparar o apuntar cancela el sprint; si el joystick sigue en la zona de sprint, se reanuda al terminar.
	if (bTouchSprinting)
	{
		const URLCharacterMovementComponent* Move = Char->GetRLMovement();
		const bool bFiring = IsButtonHeld(ERLTouchButton::Fire) || IsButtonHeld(ERLTouchButton::FireLeft);
		if (Move && !Move->bWantsToSprint && !bFiring && !Char->IsAiming())
		{
			Char->SetSprintHeld(true);
		}
	}
}
