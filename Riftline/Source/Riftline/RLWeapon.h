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
	/** Radio angular del patron de perdigones para la mira del HUD. */
	float GetCurrentSpread() const;
	void OnOwnerLookInput(const FVector2D& AppliedDelta);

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
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> ModelMesh;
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
	void ServerFire(FVector_NetQuantize Start, FVector_NetQuantizeNormal AimDirection);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastShotFx(FVector_NetQuantize Start, const TArray<FVector_NetQuantize>& Ends, const TArray<bool>& Impacts);

	UFUNCTION(Server, Reliable)
	void ServerStartReload();

	/** El servidor rechazo un disparo: el cliente corrige la municion que habia predicho. */
	UFUNCTION(Client, Reliable)
	void ClientSyncAmmo(int32 InAmmo, int32 InReserve);

private:
	bool bEquipped = true;
	bool bTriggerHeld = false;
	bool bManualLookSinceTick = false;
	float LastFireTime = -100.f;
	int32 ShotIndex = 0;
	FVector2D AccumulatedRecoil = FVector2D::ZeroVector;
	/** Credito de disparos del servidor: se recarga a la cadencia del arma y admite rafagas cortas por jitter. */
	float ServerShotBudget = 2.f;
	float LastBudgetTime = -100.f;

	bool ConsumeServerShot(float Now);
	void RejectShot();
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
