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
	/** Radio angular en grados del anillo de perdigones. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float PelletSpreadDeg = 0.f;
	/** Retroceso por disparo en grados: X = yaw, Y = pitch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FVector2D> RecoilPattern;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RecoilRecoverySpeed = 12.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AdsRecoilMultiplier = 0.8f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AdsFov = 70.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor BodyColor = FLinearColor(0.08f, 0.09f, 0.1f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor AccentColor = FLinearColor(0.95f, 0.45f, 0.1f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString MeshPath;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector MeshScale = FVector::OneVector;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FRotator MeshRotation = FRotator::ZeroRotator;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector MeshOffset = FVector::ZeroVector;
	/** Posicion de la boca en el espacio del arma, con la escala de la malla ya aplicada. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector MuzzleOffset = FVector::ZeroVector;
};

namespace RLWeapons
{
	/** Tabla de armas disponibles. El indice se replica en lugar de toda la estructura. */
	RIFTLINE_API const TArray<FRLWeaponStats>& GetTable();
	RIFTLINE_API const FRLWeaponStats& Get(int32 Index);
}
