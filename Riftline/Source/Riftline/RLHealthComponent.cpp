#include "RLHealthComponent.h"

#include "Net/UnrealNetwork.h"

URLHealthComponent::URLHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void URLHealthComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		ResetToFull();
	}
}

FRLDamageResult URLHealthComponent::ApplyDamage(float Amount, AController* Instigator)
{
	FRLDamageResult Result;
	if (Amount <= 0.f || IsDead() || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return Result;
	}

	const bool bHadShield = Shield > 0.f;
	Result.ShieldDamage = FMath::Min(Shield, Amount);
	Shield -= Result.ShieldDamage;
	Result.bShieldBroken = bHadShield && Shield <= 0.f;

	const float Remaining = Amount - Result.ShieldDamage;
	Result.HealthDamage = FMath::Min(Health, Remaining);
	Health -= Result.HealthDamage;

	if (Health <= 0.f)
	{
		Health = 0.f;
		Result.bKilled = true;
		OnDeath.Broadcast(Instigator);
	}
	return Result;
}

void URLHealthComponent::ResetToFull()
{
	Health = MaxHealth;
	Shield = MaxShield;
}

void URLHealthComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(URLHealthComponent, Health);
	DOREPLIFETIME(URLHealthComponent, Shield);
}
