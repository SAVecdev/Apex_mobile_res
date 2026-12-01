#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RLTargetDummy.generated.h"

class UCapsuleComponent;
class UStaticMeshComponent;
class URLHealthComponent;

/** Muneco de practica con escudo y vida. Puede moverse de lado a lado y se regenera al morir. */
UCLASS()
class RIFTLINE_API ARLTargetDummy : public AActor
{
	GENERATED_BODY()

public:
	ARLTargetDummy();

	/** Distancia (uu) del vaiven lateral. 0 = quieto. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Riftline") float StrafeDistance = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Riftline") float StrafeSpeed = 260.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Riftline") float RespawnDelay = 2.5f;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere) TObjectPtr<UCapsuleComponent> Capsule;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> BodyMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> HeadMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<URLHealthComponent> Health;

	UPROPERTY(ReplicatedUsing = OnRep_Down) bool bDown = false;
	UFUNCTION() void OnRep_Down();

private:
	FVector Origin = FVector::ZeroVector;
	float StrafeTime = 0.f;
	FTimerHandle RespawnTimer;

	void HandleDeath(AController* Killer);
	void Revive();
	void ApplyDownState();
};
