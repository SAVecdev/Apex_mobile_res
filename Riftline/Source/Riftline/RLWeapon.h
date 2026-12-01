#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RLWeaponData.h"
#include "RLWeapon.generated.h"

class ARLCharacter;
class UStaticMeshComponent;
class USceneComponent;

/**
 * Arma hitscan replicada. El cliente propietario predice disparo, efectos y retroceso;
 * el servidor valida cadencia, municion y angulo, y aplica el dano.
 */
UCLASS(NotPlaceable)
class RIFTLINE_API ARLWeapon : public AActor
{
	GENERATED_BODY()

public:
	ARLWeapon();

	/** Solo servidor, justo despues de crear el arma. */
	void InitWeapon(int32 InWeaponIndex);

	const FRLWeaponStats& GetStats() const { return RLWeapons::Get(WeaponIndex); }
	int32 GetWeaponIndex() const { return WeaponIndex; }
	int32 GetAmmo() const { return Ammo; }
	int32 GetReserve() const { return Reserve; }
	bool IsReloading() const { return bReloading; }
	/** Dispersion actual en grados (cliente propietario). */
	float GetCurrentSpread() const;

	void StartFire();
	void StopFire();
	void StartReload();
	void SetEquipped(bool bInEquipped);
	bool IsEquipped() const { return bEquipped; }

	/** Solo servidor: rellena cargador y reserva. */
	void RefillAll();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnRep_Owner() override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> BodyMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> BarrelMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> MagMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> SightMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Muzzle;

	UPROPERTY(ReplicatedUsing = OnRep_WeaponIndex) int32 WeaponIndex = 0;
	UPROPERTY(Replicated) int32 Ammo = 0;
	UPROPERTY(Replicated) int32 Reserve = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Reloading) bool bReloading = false;

	UFUNCTION() void OnRep_WeaponIndex();
	UFUNCTION() void OnRep_Reloading();

	UFUNCTION(Server, Reliable)
	void ServerFire(FVector_NetQuantize Start, const TArray<FVector_NetQuantizeNormal>& Directions);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastShotFx(FVector_NetQuantize Start, const TArray<FVector_NetQuantize>& Ends, const TArray<bool>& Impacts);

	UFUNCTION(Server, Reliable)
	void ServerStartReload();

private:
	bool bEquipped = true;
	bool bTriggerHeld = false;
	float LastFireTime = -100.f;
	float LastServerFireTime = -100.f;
	float Bloom = 0.f;
	FTimerHandle AutoFireTimer;
	FTimerHandle ReloadTimer;
	FTimerHandle ClientReloadSafetyTimer;

	ARLCharacter* GetOwnerCharacter() const;
	void AttachToOwner();
	void ApplyVisuals();
	void FireOnce();
	void FinishReload();
	bool TraceShot(const FVector& Start, const FVector& Dir, FHitResult& OutHit) const;
	float GetFireInterval() const { return 60.f / FMath::Max(1.f, GetStats().RoundsPerMinute); }
};
