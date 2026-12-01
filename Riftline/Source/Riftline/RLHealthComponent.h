#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RLHealthComponent.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FRLOnDeath, AController* /*Killer*/);

/** Resultado de aplicar dano, usado para marcadores de impacto y numeros flotantes. */
USTRUCT()
struct FRLDamageResult
{
	GENERATED_BODY()

	UPROPERTY() float ShieldDamage = 0.f;
	UPROPERTY() float HealthDamage = 0.f;
	UPROPERTY() bool bShieldBroken = false;
	UPROPERTY() bool bKilled = false;

	float Total() const { return ShieldDamage + HealthDamage; }
};

/** Vida + escudo replicados. El escudo absorbe dano primero. Solo el servidor modifica valores. */
UCLASS(ClassGroup = (Riftline), meta = (BlueprintSpawnableComponent))
class RIFTLINE_API URLHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URLHealthComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Riftline") float MaxHealth = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Riftline") float MaxShield = 75.f;

	UFUNCTION(BlueprintPure, Category = "Riftline") float GetHealth() const { return Health; }
	UFUNCTION(BlueprintPure, Category = "Riftline") float GetShield() const { return Shield; }
	UFUNCTION(BlueprintPure, Category = "Riftline") bool IsDead() const { return Health <= 0.f; }

	/** Solo servidor. */
	FRLDamageResult ApplyDamage(float Amount, AController* Instigator);
	/** Solo servidor. */
	void ResetToFull();

	FRLOnDeath OnDeath;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(Replicated) float Health = 100.f;
	UPROPERTY(Replicated) float Shield = 75.f;
};
