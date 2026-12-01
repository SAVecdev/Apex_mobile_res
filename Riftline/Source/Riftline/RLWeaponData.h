#pragma once

#include "CoreMinimal.h"
#include "RLWeaponData.generated.h"

/** Estadisticas de un arma. La tabla vive en codigo para que sea facil de revisar y versionar. */
USTRUCT(BlueprintType)
struct FRLWeaponStats
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Damage = 15.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float HeadshotMultiplier = 1.75f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RoundsPerMinute = 600.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Pellets = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bAutomatic = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 MagazineSize = 24;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 StartingReserve = 120;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ReloadTime = 2.2f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Range = 8000.f;
	/** Dispersion en grados (semiangulo del cono). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float HipSpread = 2.4f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AdsSpread = 0.35f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MovingSpreadBonus = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AirSpreadBonus = 3.f;
	/** Dispersion extra acumulada por disparo y velocidad de recuperacion (grados/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float BloomPerShot = 0.25f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float BloomMax = 2.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float BloomRecovery = 6.f;
	/** Retroceso en grados por disparo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RecoilPitch = 0.45f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RecoilYaw = 0.18f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AdsFov = 70.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor BodyColor = FLinearColor(0.08f, 0.09f, 0.1f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor AccentColor = FLinearColor(0.95f, 0.45f, 0.1f);
};

namespace RLWeapons
{
	/** Tabla de armas disponibles. El indice se replica en lugar de toda la estructura. */
	RIFTLINE_API const TArray<FRLWeaponStats>& GetTable();
	RIFTLINE_API const FRLWeaponStats& Get(int32 Index);
}
