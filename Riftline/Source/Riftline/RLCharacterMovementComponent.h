#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "RLCharacterMovementComponent.generated.h"

/**
 * Movimiento de Riftline: sprint, deslizamiento, trepado de pared y subida a salientes.
 * Todo se decide dentro del CMC a partir de estados replicados (flags comprimidos,
 * aceleracion y bPressedJump), asi cliente y servidor predicen lo mismo.
 */
UCLASS()
class RIFTLINE_API URLCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	URLCharacterMovementComponent();

	// --- Ajustes ---
	UPROPERTY(EditAnywhere, Category = "Riftline|Sprint") float SprintSpeed = 640.f;
	/** Angulo maximo (grados) entre la direccion de movimiento y la mirada para poder correr. */
	UPROPERTY(EditAnywhere, Category = "Riftline|Sprint") float SprintMaxAngle = 50.f;

	UPROPERTY(EditAnywhere, Category = "Riftline|Slide") float SlideMinEntrySpeed = 480.f;
	UPROPERTY(EditAnywhere, Category = "Riftline|Slide") float SlideEntryImpulse = 320.f;
	UPROPERTY(EditAnywhere, Category = "Riftline|Slide") float SlideExitSpeed = 230.f;
	UPROPERTY(EditAnywhere, Category = "Riftline|Slide") float SlideFriction = 0.35f;
	UPROPERTY(EditAnywhere, Category = "Riftline|Slide") float SlideBraking = 420.f;
	UPROPERTY(EditAnywhere, Category = "Riftline|Slide") float SlideMaxSpeed = 1300.f;
	/** Tiempo minimo entre dos impulsos de deslizamiento (evita encadenar deslizamientos infinitos). */
	UPROPERTY(EditAnywhere, Category = "Riftline|Slide") float SlideBoostCooldown = 1.2f;

	UPROPERTY(EditAnywhere, Category = "Riftline|Climb") float ClimbSpeed = 430.f;
	UPROPERTY(EditAnywhere, Category = "Riftline|Climb") float ClimbMaxTime = 0.85f;
	UPROPERTY(EditAnywhere, Category = "Riftline|Climb") float ClimbReach = 55.f;

	UPROPERTY(EditAnywhere, Category = "Riftline|Mantle") float MantleMaxHeight = 210.f;
	UPROPERTY(EditAnywhere, Category = "Riftline|Mantle") float MantleReach = 70.f;
	UPROPERTY(EditAnywhere, Category = "Riftline|Mantle") float MantleDuration = 0.32f;

	// --- Estado de intencion (lo fija el personaje; viaja en los flags del movimiento) ---
	bool bWantsToSprint = false;
	/** Salto mantenido. No usamos bPressedJump porque ACharacter lo limpia tras el primer movimiento. */
	bool bWantsToClimb = false;

	// --- Consultas ---
	UFUNCTION(BlueprintPure, Category = "Riftline") bool IsSliding() const { return bIsSliding; }
	UFUNCTION(BlueprintPure, Category = "Riftline") bool IsClimbing() const { return bIsClimbing; }
	UFUNCTION(BlueprintPure, Category = "Riftline") bool IsMantling() const;
	UFUNCTION(BlueprintPure, Category = "Riftline") bool IsSprinting() const;

	// --- UCharacterMovementComponent ---
	virtual float GetMaxSpeed() const override;
	virtual float GetMaxBrakingDeceleration() const override;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual class FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual void ProcessLanded(const FHitResult& Hit, float remainingTime, int32 Iterations) override;

private:
	bool bIsSliding = false;
	bool bIsClimbing = false;
	float ClimbTimeLeft = 0.f;
	float SlideBoostCooldownLeft = 0.f;
	uint16 MantleRootMotionId = 0;

	bool CanSprintInDirection() const;
	void UpdateSlide(float DeltaSeconds);
	void UpdateClimb(float DeltaSeconds);
	bool TryMantle();
	bool FindWallInFront(float Reach, FHitResult& OutHit) const;
};

/** Movimiento guardado con los flags de sprint (FLAG_Custom_0) y trepar (FLAG_Custom_1). */
class FSavedMove_RL : public FSavedMove_Character
{
public:
	typedef FSavedMove_Character Super;

	uint8 bSavedWantsToSprint : 1;
	uint8 bSavedWantsToClimb : 1;

	FSavedMove_RL() : bSavedWantsToSprint(0), bSavedWantsToClimb(0) {}

	virtual void Clear() override;
	virtual uint8 GetCompressedFlags() const override;
	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;
	virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, class FNetworkPredictionData_Client_Character& ClientData) override;
	virtual void PrepMoveFor(ACharacter* C) override;
};

class FNetworkPredictionData_Client_RL : public FNetworkPredictionData_Client_Character
{
public:
	typedef FNetworkPredictionData_Client_Character Super;

	explicit FNetworkPredictionData_Client_RL(const UCharacterMovementComponent& ClientMovement) : Super(ClientMovement) {}

	virtual FSavedMovePtr AllocateNewMove() override;
};
