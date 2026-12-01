#include "RLGameMode.h"

#include "Riftline.h"
#include "RLCharacter.h"
#include "RLHUD.h"
#include "RLPlayerController.h"

#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"

ARLGameMode::ARLGameMode()
{
	DefaultPawnClass = ARLCharacter::StaticClass();
	PlayerControllerClass = ARLPlayerController::StaticClass();
	HUDClass = ARLHUD::StaticClass();
}

void ARLGameMode::OnPlayerKilled(AController* Victim, AController* Killer)
{
	const FString VictimName = Victim && Victim->PlayerState ? Victim->PlayerState->GetPlayerName() : TEXT("?");
	const FString KillerName = Killer && Killer->PlayerState ? Killer->PlayerState->GetPlayerName() : TEXT("?");
	UE_LOG(LogRiftline, Log, TEXT("%s eliminado por %s"), *VictimName, *KillerName);

	if (!Victim)
	{
		return;
	}

	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateUObject(this, &ARLGameMode::RespawnPlayer, TWeakObjectPtr<AController>(Victim)), RespawnDelay, false);
}

void ARLGameMode::RespawnPlayer(TWeakObjectPtr<AController> Controller)
{
	AController* C = Controller.Get();
	if (!C)
	{
		return;
	}
	if (APawn* OldPawn = C->GetPawn())
	{
		C->UnPossess();
		OldPawn->Destroy();
	}
	RestartPlayer(C);
}
