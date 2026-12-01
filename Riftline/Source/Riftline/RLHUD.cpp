#include "RLHUD.h"

#include "RLCharacter.h"
#include "RLCharacterMovementComponent.h"
#include "RLHealthComponent.h"
#include "RLPlayerController.h"
#include "RLWeapon.h"

#include "Camera/PlayerCameraManager.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "TextureResource.h"

namespace
{
	const FLinearColor White(1.f, 1.f, 1.f, 0.95f);
	const FLinearColor Dim(0.f, 0.f, 0.f, 0.45f);
	const FLinearColor ShieldColor(0.35f, 0.75f, 1.f, 0.95f);
	const FLinearColor HealthColor(0.95f, 0.95f, 0.92f, 0.95f);
	const FLinearColor HeadColor(1.f, 0.82f, 0.15f, 1.f);
	const FLinearColor KillColor(1.f, 0.25f, 0.2f, 1.f);
	const FLinearColor Accent(0.95f, 0.45f, 0.1f, 1.f);
}

void ARLHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}
	Scale = Canvas->ClipY / 1080.f;

	const ARLPlayerController* PC = Cast<ARLPlayerController>(PlayerOwner);
	const ARLCharacter* Char = PC ? Cast<ARLCharacter>(PC->GetPawn()) : nullptr;

	if (Char && Char->IsAlive())
	{
		DrawCrosshair(Char);
		DrawHitFeedback(Char);
		DrawVitals(Char);
		DrawWeaponInfo(Char);
		DrawMovementState(Char);
	}
	else
	{
		DrawDeathScreen();
	}

	if (PC && PC->IsTouchUIEnabled())
	{
		DrawTouchControls(PC);
	}
}

// ---------------------------------------------------------------------------
// Primitivas
// ---------------------------------------------------------------------------

void ARLHUD::DrawCircle(const FVector2D& Center, float Radius, const FLinearColor& Color, bool bFilled, float Thickness)
{
	constexpr int32 Segments = 32;
	FVector2D Prev = Center + FVector2D(Radius, 0.f);
	for (int32 i = 1; i <= Segments; ++i)
	{
		const float Angle = 2.f * PI * i / Segments;
		const FVector2D Next = Center + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius;
		if (bFilled)
		{
			FCanvasTriangleItem Tri(Center, Prev, Next, GWhiteTexture);
			Tri.SetColor(Color);
			Tri.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Tri);
		}
		else
		{
			DrawLine(Prev.X, Prev.Y, Next.X, Next.Y, Color, Thickness);
		}
		Prev = Next;
	}
}

void ARLHUD::DrawCenteredText(const FString& Text, const FVector2D& Center, const FLinearColor& Color, float TextScale)
{
	UFont* Font = GEngine->GetMediumFont();
	float W = 0.f;
	float H = 0.f;
	GetTextSize(Text, W, H, Font, TextScale);
	DrawText(Text, Color, Center.X - W * 0.5f, Center.Y - H * 0.5f, Font, TextScale);
}

void ARLHUD::DrawBar(float X, float Y, float W, float H, float Fraction, const FLinearColor& Fill, const FLinearColor& Back)
{
	DrawRect(Back, X, Y, W, H);
	DrawRect(Fill, X, Y, W * FMath::Clamp(Fraction, 0.f, 1.f), H);
}

// ---------------------------------------------------------------------------
// Elementos
// ---------------------------------------------------------------------------

void ARLHUD::DrawCrosshair(const ARLCharacter* Char)
{
	const ARLWeapon* Weapon = Char->GetCurrentWeapon();
	const URLCharacterMovementComponent* Move = Char->GetRLMovement();
	if (!Weapon || (Move && Move->IsSprinting()))
	{
		return;
	}

	const FVector2D C(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);

	// Proyectar un punto desviado por la dispersion: correcto con cualquier FOV y relacion de aspecto.
	float Gap = 4.f * Scale;
	if (const APlayerCameraManager* Cam = PlayerOwner ? PlayerOwner->PlayerCameraManager : nullptr)
	{
		const FRotator CamRot = Cam->GetCameraRotation();
		const FVector Offset = CamRot.RotateVector(FRotator(0.f, Weapon->GetCurrentSpread(), 0.f).Vector());
		const FVector Projected = Project(Cam->GetCameraLocation() + Offset * 1000.f, false);
		Gap = FMath::Max(Gap, FMath::Abs(Projected.X - C.X));
	}
	const float Len = 9.f * Scale;
	const float T = 2.f * Scale;

	if (Char->IsAiming() && Weapon->GetStats().Pellets <= 1)
	{
		DrawCircle(C, 2.5f * Scale, White, true);
		return;
	}

	DrawLine(C.X - Gap - Len, C.Y, C.X - Gap, C.Y, White, T);
	DrawLine(C.X + Gap, C.Y, C.X + Gap + Len, C.Y, White, T);
	DrawLine(C.X, C.Y - Gap - Len, C.X, C.Y - Gap, White, T);
	DrawLine(C.X, C.Y + Gap, C.X, C.Y + Gap + Len, White, T);
	DrawRect(White, C.X - 1.f * Scale, C.Y - 1.f * Scale, 2.f * Scale, 2.f * Scale);
}

void ARLHUD::DrawHitFeedback(const ARLCharacter* Char)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector2D C(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);

	double LastHit = -100.0;
	bool bLastKill = false;
	bool bLastHead = false;

	for (const FRLHitConfirm& Hit : Char->GetRecentHits())
	{
		const float Age = static_cast<float>(Now - Hit.Time);
		if (Age > 0.9f)
		{
			continue;
		}
		if (Hit.Time > LastHit)
		{
			LastHit = Hit.Time;
			bLastKill = Hit.bKill;
			bLastHead = Hit.bHead;
		}

		// Numero de dano flotante sobre el punto de impacto.
		const FVector Screen = Project(Hit.Location + FVector(0.f, 0.f, 30.f + Age * 60.f), false);
		if (Screen.Z <= 0.f)
		{
			continue;
		}
		const float Alpha = 1.f - FMath::Clamp((Age - 0.5f) / 0.4f, 0.f, 1.f);
		FLinearColor Color = Hit.bHead ? HeadColor : (Hit.bShield ? ShieldColor : HealthColor);
		Color.A = Alpha;
		DrawCenteredText(FString::Printf(TEXT("%d"), FMath::RoundToInt(Hit.Damage)), FVector2D(Screen.X, Screen.Y), Color, 1.6f * Scale);
		if (Hit.bShieldBroken)
		{
			DrawCenteredText(TEXT("ESCUDO ROTO"), FVector2D(Screen.X, Screen.Y + 28.f * Scale), Color, 1.f * Scale);
		}
	}

	// Marcador de impacto (X) en la mira.
	const float SinceHit = static_cast<float>(Now - LastHit);
	if (SinceHit < 0.18f)
	{
		const FLinearColor Color = bLastKill ? KillColor : (bLastHead ? HeadColor : White);
		const float In = 6.f * Scale;
		const float Out = 15.f * Scale;
		const float T = 2.5f * Scale;
		DrawLine(C.X - Out, C.Y - Out, C.X - In, C.Y - In, Color, T);
		DrawLine(C.X + In, C.Y - In, C.X + Out, C.Y - Out, Color, T);
		DrawLine(C.X - Out, C.Y + Out, C.X - In, C.Y + In, Color, T);
		DrawLine(C.X + In, C.Y + In, C.X + Out, C.Y + Out, Color, T);
	}
}

void ARLHUD::DrawVitals(const ARLCharacter* Char)
{
	const URLHealthComponent* Health = Char->GetHealth();
	if (!Health)
	{
		return;
	}

	const float X = 40.f * Scale;
	const float W = 360.f * Scale;
	const float Y = Canvas->ClipY - 110.f * Scale;

	DrawBar(X, Y, W, 14.f * Scale, Health->GetShield() / FMath::Max(1.f, Health->MaxShield), ShieldColor, Dim);
	DrawBar(X, Y + 22.f * Scale, W, 18.f * Scale, Health->GetHealth() / FMath::Max(1.f, Health->MaxHealth), HealthColor, Dim);

	const FString Text = FString::Printf(TEXT("ESCUDO %d   VIDA %d"), FMath::RoundToInt(Health->GetShield()), FMath::RoundToInt(Health->GetHealth()));
	DrawText(Text, White, X, Y - 30.f * Scale, GEngine->GetMediumFont(), 1.f * Scale);
}

void ARLHUD::DrawWeaponInfo(const ARLCharacter* Char)
{
	const ARLWeapon* Weapon = Char->GetCurrentWeapon();
	if (!Weapon)
	{
		return;
	}
	UFont* Font = GEngine->GetLargeFont();
	const float Right = Canvas->ClipX - 40.f * Scale;
	// Con controles tactiles la esquina inferior derecha esta ocupada por los botones.
	const ARLPlayerController* PC = Cast<ARLPlayerController>(PlayerOwner);
	const bool bTouch = PC && PC->IsTouchUIEnabled();
	const float Y = bTouch ? 40.f * Scale : Canvas->ClipY - 150.f * Scale;

	const FString Ammo = FString::Printf(TEXT("%d / %d"), Weapon->GetAmmo(), Weapon->GetReserve());
	float W = 0.f;
	float H = 0.f;
	GetTextSize(Ammo, W, H, Font, 1.3f * Scale);
	const FLinearColor AmmoColor = Weapon->GetAmmo() == 0 ? KillColor : White;
	DrawText(Ammo, AmmoColor, Right - W, Y, Font, 1.3f * Scale);

	const FString Name = Weapon->GetStats().DisplayName.ToString();
	GetTextSize(Name, W, H, GEngine->GetMediumFont(), 1.1f * Scale);
	DrawText(Name, Accent, Right - W, Y + 46.f * Scale, GEngine->GetMediumFont(), 1.1f * Scale);

	if (Weapon->IsReloading())
	{
		DrawCenteredText(TEXT("RECARGANDO..."), FVector2D(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f + 60.f * Scale), White, 1.2f * Scale);
	}
	else if (Weapon->GetAmmo() == 0 && Weapon->GetReserve() > 0)
	{
		DrawCenteredText(TEXT("RECARGA"), FVector2D(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f + 60.f * Scale), KillColor, 1.2f * Scale);
	}
}

void ARLHUD::DrawMovementState(const ARLCharacter* Char)
{
	const URLCharacterMovementComponent* Move = Char->GetRLMovement();
	if (!Move)
	{
		return;
	}
	FString State = TEXT("");
	if (Move->IsMantling()) State = TEXT("ESCALANDO BORDE");
	else if (Move->IsClimbing()) State = TEXT("TREPANDO");
	else if (Move->IsSliding()) State = TEXT("DESLIZANDO");
	else if (Move->IsSprinting()) State = TEXT("CORRIENDO");
	else if (Move->IsFalling()) State = TEXT("EN EL AIRE");
	else if (Move->IsCrouching()) State = TEXT("AGACHADO");

	const FString Text = FString::Printf(TEXT("%s  %d u/s"), *State, FMath::RoundToInt(Char->GetVelocity().Size2D()));
	DrawText(Text, FLinearColor(1.f, 1.f, 1.f, 0.6f), 40.f * Scale, 40.f * Scale, GEngine->GetMediumFont(), 1.f * Scale);
}

void ARLHUD::DrawTouchControls(const ARLPlayerController* PC)
{
	FVector2D Origin;
	FVector2D Knob;
	float Radius = 0.f;
	const bool bActive = PC->GetJoystick(Origin, Knob, Radius);
	DrawCircle(Origin, Radius, FLinearColor(1.f, 1.f, 1.f, bActive ? 0.12f : 0.06f), true);
	DrawCircle(Origin, Radius, FLinearColor(1.f, 1.f, 1.f, 0.35f), false, 2.f * Scale);
	DrawCircle(Knob, Radius * 0.38f, FLinearColor(1.f, 1.f, 1.f, bActive ? 0.55f : 0.3f), true);

	for (const FRLTouchButtonLayout& Button : PC->GetTouchLayout())
	{
		const bool bHeld = PC->IsButtonHeld(Button.Id);
		const bool bFire = Button.Id == ERLTouchButton::Fire || Button.Id == ERLTouchButton::FireLeft;
		FLinearColor Fill = bFire ? FLinearColor(0.95f, 0.45f, 0.1f, 0.35f) : FLinearColor(1.f, 1.f, 1.f, 0.14f);
		if (bHeld)
		{
			Fill.A = 0.6f;
		}
		DrawCircle(Button.Center, Button.Radius, Fill, true);
		DrawCircle(Button.Center, Button.Radius, FLinearColor(1.f, 1.f, 1.f, 0.5f), false, 2.f * Scale);
		DrawCenteredText(Button.Label, Button.Center, White, 0.9f * Scale);
	}
}

void ARLHUD::DrawDeathScreen()
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
	const FVector2D C(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
	DrawCenteredText(TEXT("ELIMINADO"), C, KillColor, 2.5f * Scale);
	DrawCenteredText(TEXT("Reapareciendo..."), C + FVector2D(0.f, 60.f * Scale), White, 1.2f * Scale);
}
