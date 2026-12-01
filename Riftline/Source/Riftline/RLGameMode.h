#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "RLGameMode.generated.h"

/**
 * Modo de juego de la etapa 1 (campo de practica): reaparicion automatica.
 * El battle royale con escuadras configurables (1, 2 o 3 jugadores) llega en la etapa 3.
 */
UCLASS()
class RIFTLINE_API ARLGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARLGameMode();

	UPROPERTY(EditAnywhere, Category = "Riftline") float RespawnDelay = 3.f;

	void OnPlayerKilled(AController* Victim, AController* Killer);

private:
	void RespawnPlayer(TWeakObjectPtr<AController> Controller);
};
