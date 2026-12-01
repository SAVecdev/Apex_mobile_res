#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RLShotFx.generated.h"

class UStaticMeshComponent;

/** Trazador o chispa de impacto de vida muy corta, hecho con una forma basica (sin assets externos). */
UCLASS(NotPlaceable)
class RIFTLINE_API ARLShotFx : public AActor
{
	GENERATED_BODY()

public:
	ARLShotFx();

	/** Crea un trazador entre Start y End, mas una chispa en End si bImpact. Solo efecto local. */
	static void SpawnShot(UWorld* World, const FVector& Start, const FVector& End, bool bImpact, const FLinearColor& Color);

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;

	void SetupVisual(const FVector& Scale, const FLinearColor& Color);
};
