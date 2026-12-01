#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "RLCharacterAnimator.h"
#include "RLCharacter.generated.h"

class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UStaticMeshComponent;
class URLCharacterMovementComponent;
class URLHealthComponent;
class ARLWeapon;
struct FInputActionValue;

/** Impacto confirmado por el servidor (para marcador y numeros de dano en el HUD). */
struct FRLHitConfirm
{
	FVector Location = FVector::ZeroVector;
	float Damage = 0.f;
	bool bHead = false;
	bool bShield = false;
	bool bShieldBroken = false;
	bool bKill = false;
	double Time = 0.0;
};

UCLASS()
class RIFTLINE_API ARLCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ARLCharacter(const FObjectInitializer& ObjectInitializer);

	// --- Comandos de entrada (teclado/raton y controles tactiles) ---
	void MoveInput(const FVector2D& Axis);
	/** Delta de camara en grados (X = yaw, Y = pitch hacia arriba). */
	void LookInput(const FVector2D& DeltaDegrees);
	void SetSprintHeld(bool bHeld);
	void ToggleSprint();
	void SetCrouchHeld(bool bHeld);
	void ToggleCrouch();
	void StartFire();
	void StopFire();
	void Reload();
	void SetAiming(bool bAim);
	void ToggleAiming() { SetAiming(!bIsAiming); }
	void EquipWeapon(int32 Slot);
	void CycleWeapon();

	virtual void Jump() override;
	virtual void StopJumping() override;

	/** Solo servidor: equipa esta arma si pertenece al personaje (corrige RPC llegadas en desorden). */
	void EquipWeaponAuthority(const ARLWeapon* Weapon);

	// --- Consultas ---
	URLCharacterMovementComponent* GetRLMovement() const;
	URLHealthComponent* GetHealth() const { return Health; }
	USceneComponent* GetViewmodelRoot() const { return ViewmodelRoot; }
	ARLWeapon* GetCurrentWeapon() const;
	int32 GetCurrentWeaponSlot() const { return CurrentWeaponSlot; }
	bool IsAiming() const { return bIsAiming; }
	bool IsAlive() const;
	bool IsSliding() const;
	bool IsAirborne() const;
	void GetAimPoint(FVector& OutLocation, FRotator& OutRotation) const;

	// --- Llamadas desde el arma ---
	/** Devuelve el delta de camara aplicado (X = yaw, Y = pitch). */
	FVector2D AddRecoil(double PitchDegrees, double YawDegrees);
	void OnWeaponFired();

	UFUNCTION(Client, Unreliable)
	void ClientConfirmHit(FVector_NetQuantize Location, float Damage, bool bHead, bool bShield, bool bShieldBroken, bool bKill);

	/** Impactos recientes confirmados (solo cliente local). El HUD los lee. */
	const TArray<FRLHitConfirm>& GetRecentHits() const { return RecentHits; }
	double GetLastShotTime() const { return LastShotTime; }

	// --- ACharacter / AActor ---
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void Destroyed() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual bool CanJumpInternal_Implementation() const override;

	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> ViewmodelRoot;
	// Hitboxes de disparo y respaldo visual cuando falta la malla del personaje.
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> BodyMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> HeadMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<URLHealthComponent> Health;

	UPROPERTY(EditAnywhere, Category = "Riftline") float MouseSensitivity = 0.07f;
	UPROPERTY(EditAnywhere, Category = "Riftline") float HipFov = 90.f;
	/** Armas iniciales (indices de la tabla RLWeapons). */
	UPROPERTY(EditAnywhere, Category = "Riftline") TArray<int32> StartingWeapons = { 0, 1, 2, 3 };

	UPROPERTY(ReplicatedUsing = OnRep_Weapons) TArray<TObjectPtr<ARLWeapon>> Weapons;
	UPROPERTY(ReplicatedUsing = OnRep_CurrentWeaponSlot) int32 CurrentWeaponSlot = 0;
	UPROPERTY(Replicated) bool bIsAiming = false;
	UPROPERTY(ReplicatedUsing = OnRep_IsDead) bool bIsDead = false;

	UFUNCTION() void OnRep_Weapons();
	UFUNCTION() void OnRep_CurrentWeaponSlot();
	UFUNCTION() void OnRep_IsDead();

	UFUNCTION(Server, Reliable) void ServerEquipWeapon(int32 Slot);
	UFUNCTION(Server, Reliable) void ServerSetAiming(bool bAim);

private:
	UPROPERTY(Transient) TObjectPtr<URLCharacterAnimator> CharacterAnimator;
	ERLCharacterAnimation ActiveAnimation = ERLCharacterAnimation::None;

	// Entrada mejorada creada en tiempo de ejecucion (sin assets).
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> InputContext;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> JumpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> CrouchAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SprintAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> FireAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> AimAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ReloadAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> Weapon1Action;
	UPROPERTY(Transient) TObjectPtr<UInputAction> Weapon2Action;
	UPROPERTY(Transient) TObjectPtr<UInputAction> Weapon3Action;
	UPROPERTY(Transient) TObjectPtr<UInputAction> Weapon4Action;
	UPROPERTY(Transient) TObjectPtr<UInputAction> CycleAction;

	TArray<FRLHitConfirm> RecentHits;
	double LastShotTime = -100.0;
	FVector2D ViewmodelSway = FVector2D::ZeroVector;
	float BobTime = 0.f;
	float StandingCameraZ = 0.f;
	bool bToggleSprint = false;

	void BuildInputContext();
	void AddInputContextToPlayer();
	void UpdateWeaponVisibility();
	void UpdateCameraAndViewmodel(float DeltaSeconds);
	FVector2D ApplyLookDelta(const FVector2D& DeltaDegrees);
	void HandleDeath(AController* Killer);
	void ApplyDeadState();

	void SetBodyLayout(bool bCrouched);

	void OnMoveAction(const FInputActionValue& Value);
	void OnLookAction(const FInputActionValue& Value);
	void OnCrouchPressed() { SetCrouchHeld(true); }
	void OnCrouchReleased() { SetCrouchHeld(false); }
	void OnSprintPressed() { SetSprintHeld(true); }
	void OnSprintReleased() { SetSprintHeld(false); }
	void OnAimPressed() { SetAiming(true); }
	void OnAimReleased() { SetAiming(false); }
	void OnWeapon1() { EquipWeapon(0); }
	void OnWeapon2() { EquipWeapon(1); }
	void OnWeapon3() { EquipWeapon(2); }
	void OnWeapon4() { EquipWeapon(3); }
};
