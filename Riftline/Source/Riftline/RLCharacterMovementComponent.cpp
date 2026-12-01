#include "RLCharacterMovementComponent.h"

#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/RootMotionSource.h"
#include "Engine/World.h"

URLCharacterMovementComponent::URLCharacterMovementComponent()
{
	MaxWalkSpeed = 420.f;
	MaxWalkSpeedCrouched = 230.f;
	MaxAcceleration = 2600.f;
	GroundFriction = 8.f;
	BrakingDecelerationWalking = 1800.f;
	JumpZVelocity = 560.f;
	AirControl = 0.3f;
	GravityScale = 1.35f;
	MaxStepHeight = 40.f;
	SetCrouchedHalfHeight(52.f);

	NavAgentProps.bCanCrouch = true;
	NavAgentProps.bCanJump = true;
	bCanWalkOffLedgesWhenCrouching = true;
	bOrientRotationToMovement = false;
}

// ---------------------------------------------------------------------------
// Consultas
// ---------------------------------------------------------------------------

bool URLCharacterMovementComponent::CanSprintInDirection() const
{
	if (!CharacterOwner || Acceleration.SizeSquared2D() < KINDA_SMALL_NUMBER)
	{
		return false;
	}
	const FVector MoveDir = Acceleration.GetSafeNormal2D();
	const FVector Facing = CharacterOwner->GetActorForwardVector().GetSafeNormal2D();
	return FVector::DotProduct(MoveDir, Facing) >= FMath::Cos(FMath::DegreesToRadians(SprintMaxAngle));
}

bool URLCharacterMovementComponent::IsSprinting() const
{
	return bWantsToSprint && IsMovingOnGround() && !IsCrouching() && !bIsSliding && CanSprintInDirection();
}

bool URLCharacterMovementComponent::IsMantling() const
{
	return MantleRootMotionId != 0 && HasRootMotionSources();
}

float URLCharacterMovementComponent::GetMaxSpeed() const
{
	if (bIsSliding)
	{
		return SlideMaxSpeed;
	}
	if (MovementMode == MOVE_Walking && bWantsToSprint && !IsCrouching() && CanSprintInDirection())
	{
		return SprintSpeed;
	}
	return Super::GetMaxSpeed();
}

float URLCharacterMovementComponent::GetMaxBrakingDeceleration() const
{
	return bIsSliding ? SlideBraking : Super::GetMaxBrakingDeceleration();
}

// ---------------------------------------------------------------------------
// Simulacion
// ---------------------------------------------------------------------------

void URLCharacterMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	if (bIsSliding && IsMovingOnGround())
	{
		// Durante el deslizamiento no hay aceleracion del jugador: solo inercia, friccion baja y pendiente.
		const FVector SavedAcceleration = Acceleration;
		Acceleration = FVector::ZeroVector;

		if (CurrentFloor.IsWalkableFloor())
		{
			const FVector Gravity(0.f, 0.f, GetGravityZ());
			Velocity += FVector::VectorPlaneProject(Gravity, CurrentFloor.HitResult.ImpactNormal) * DeltaTime;
		}

		Super::CalcVelocity(DeltaTime, SlideFriction, bFluid, SlideBraking);
		Acceleration = SavedAcceleration;
		return;
	}

	Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
}

void URLCharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	if (!CharacterOwner)
	{
		return;
	}

	SlideBoostCooldownLeft = FMath::Max(0.f, SlideBoostCooldownLeft - DeltaSeconds);

	if (MantleRootMotionId != 0 && !HasRootMotionSources())
	{
		MantleRootMotionId = 0;
	}

	UpdateSlide(DeltaSeconds);

	if (!IsMantling())
	{
		if (!TryMantle())
		{
			UpdateClimb(DeltaSeconds);
		}
	}
}

void URLCharacterMovementComponent::UpdateSlide(float DeltaSeconds)
{
	const float Speed2D = Velocity.Size2D();

	if (!bIsSliding)
	{
		if (bWantsToCrouch && IsMovingOnGround() && Speed2D >= SlideMinEntrySpeed)
		{
			bIsSliding = true;
			if (SlideBoostCooldownLeft <= 0.f)
			{
				Velocity += Velocity.GetSafeNormal2D() * SlideEntryImpulse;
				SlideBoostCooldownLeft = SlideBoostCooldown;
			}
		}
		return;
	}

	if (!bWantsToCrouch || !IsMovingOnGround() || Speed2D < SlideExitSpeed)
	{
		bIsSliding = false;
	}
}

bool URLCharacterMovementComponent::FindWallInFront(float Reach, FHitResult& OutHit) const
{
	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const FVector Forward = CharacterOwner->GetActorForwardVector().GetSafeNormal2D();
	const FVector Start = UpdatedComponent->GetComponentLocation();
	const FVector End = Start + Forward * (Capsule->GetScaledCapsuleRadius() + Reach);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(RLWallTrace), false, CharacterOwner);
	if (!GetWorld()->LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, Params))
	{
		return false;
	}
	// Solo superficies casi verticales cuentan como pared.
	return FMath::Abs(OutHit.ImpactNormal.Z) < 0.3f;
}

void URLCharacterMovementComponent::UpdateClimb(float DeltaSeconds)
{
	if (IsMovingOnGround())
	{
		ClimbTimeLeft = ClimbMaxTime;
		bIsClimbing = false;
		return;
	}

	bIsClimbing = false;
	if (!IsFalling() || !bWantsToClimb || ClimbTimeLeft <= 0.f)
	{
		return;
	}

	FHitResult Wall;
	if (!FindWallInFront(ClimbReach, Wall))
	{
		return;
	}

	const FVector IntoWall = -Wall.ImpactNormal.GetSafeNormal2D();
	if (FVector::DotProduct(Acceleration.GetSafeNormal2D(), IntoWall) < 0.6f)
	{
		return;
	}

	bIsClimbing = true;
	ClimbTimeLeft -= DeltaSeconds;
	Velocity = IntoWall * 60.f + FVector(0.f, 0.f, ClimbSpeed);
}

bool URLCharacterMovementComponent::TryMantle()
{
	// Durante la repeticion de movimientos del cliente no se crean nuevas fuentes de root motion:
	// el servidor ya replica la suya.
	if (CharacterOwner->bClientUpdating || !IsFalling())
	{
		return false;
	}

	const FVector Forward = CharacterOwner->GetActorForwardVector().GetSafeNormal2D();
	if (FVector::DotProduct(Acceleration.GetSafeNormal2D(), Forward) < 0.5f)
	{
		return false;
	}

	FHitResult Wall;
	if (!FindWallInFront(MantleReach, Wall))
	{
		return false;
	}

	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const FVector Location = UpdatedComponent->GetComponentLocation();
	const float FeetZ = Location.Z - HalfHeight;
	const FVector IntoWall = -Wall.ImpactNormal.GetSafeNormal2D();

	// Buscar la parte superior del saliente justo detras de la pared.
	const FVector LedgeProbe = Wall.ImpactPoint + IntoWall * (Radius * 0.75f);
	const FVector DownStart(LedgeProbe.X, LedgeProbe.Y, FeetZ + MantleMaxHeight + 5.f);
	const FVector DownEnd(LedgeProbe.X, LedgeProbe.Y, FeetZ + MaxStepHeight);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(RLMantleTrace), false, CharacterOwner);
	FHitResult Ledge;
	if (!GetWorld()->LineTraceSingleByChannel(Ledge, DownStart, DownEnd, ECC_Visibility, Params) || Ledge.bStartPenetrating)
	{
		return false;
	}
	if (Ledge.ImpactNormal.Z < GetWalkableFloorZ())
	{
		return false;
	}

	const float LedgeHeight = Ledge.ImpactPoint.Z - FeetZ;
	if (LedgeHeight < MaxStepHeight || LedgeHeight > MantleMaxHeight)
	{
		return false;
	}

	// Primero subimos en vertical hasta quedar por encima del borde; la velocidad final nos empuja encima.
	const FVector UpTarget(Location.X, Location.Y, Ledge.ImpactPoint.Z + HalfHeight + 4.f);
	const FVector OnLedge(LedgeProbe.X, LedgeProbe.Y, Ledge.ImpactPoint.Z + HalfHeight + 4.f);
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	const ECollisionChannel Channel = UpdatedComponent->GetCollisionObjectType();
	if (GetWorld()->OverlapBlockingTestByChannel(UpTarget, FQuat::Identity, Channel, Shape, Params) ||
		GetWorld()->OverlapBlockingTestByChannel(OnLedge, FQuat::Identity, Channel, Shape, Params))
	{
		return false;
	}

	TSharedPtr<FRootMotionSource_MoveToForce> Move = MakeShared<FRootMotionSource_MoveToForce>();
	Move->InstanceName = TEXT("RLMantle");
	Move->AccumulateMode = ERootMotionAccumulateMode::Override;
	Move->Priority = 500;
	Move->Duration = FMath::Lerp(MantleDuration * 0.6f, MantleDuration, LedgeHeight / MantleMaxHeight);
	Move->StartLocation = Location;
	Move->TargetLocation = UpTarget;
	Move->bRestrictSpeedToExpected = true;
	Move->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
	Move->FinishVelocityParams.SetVelocity = Forward * 380.f + FVector(0.f, 0.f, 120.f);

	MantleRootMotionId = ApplyRootMotionSource(Move);
	bIsClimbing = false;
	ClimbTimeLeft = 0.f;
	return true;
}

void URLCharacterMovementComponent::ProcessLanded(const FHitResult& Hit, float remainingTime, int32 Iterations)
{
	bIsClimbing = false;
	ClimbTimeLeft = ClimbMaxTime;
	Super::ProcessLanded(Hit, remainingTime, Iterations);
}

// ---------------------------------------------------------------------------
// Red
// ---------------------------------------------------------------------------

void URLCharacterMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bWantsToClimb = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
}

FNetworkPredictionData_Client* URLCharacterMovementComponent::GetPredictionData_Client() const
{
	if (ClientPredictionData == nullptr)
	{
		URLCharacterMovementComponent* Mutable = const_cast<URLCharacterMovementComponent*>(this);
		Mutable->ClientPredictionData = new FNetworkPredictionData_Client_RL(*this);
		Mutable->ClientPredictionData->MaxSmoothNetUpdateDist = 92.f;
		Mutable->ClientPredictionData->NoSmoothNetUpdateDist = 140.f;
	}
	return ClientPredictionData;
}

void FSavedMove_RL::Clear()
{
	Super::Clear();
	bSavedWantsToSprint = 0;
	bSavedWantsToClimb = 0;
}

uint8 FSavedMove_RL::GetCompressedFlags() const
{
	uint8 Result = Super::GetCompressedFlags();
	if (bSavedWantsToSprint)
	{
		Result |= FLAG_Custom_0;
	}
	if (bSavedWantsToClimb)
	{
		Result |= FLAG_Custom_1;
	}
	return Result;
}

bool FSavedMove_RL::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FSavedMove_RL* Other = static_cast<const FSavedMove_RL*>(NewMove.Get());
	if (Other->bSavedWantsToSprint != bSavedWantsToSprint || Other->bSavedWantsToClimb != bSavedWantsToClimb)
	{
		return false;
	}
	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

void FSavedMove_RL::SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);
	if (const URLCharacterMovementComponent* Move = Cast<URLCharacterMovementComponent>(C->GetCharacterMovement()))
	{
		bSavedWantsToSprint = Move->bWantsToSprint;
		bSavedWantsToClimb = Move->bWantsToClimb;
	}
}

void FSavedMove_RL::PrepMoveFor(ACharacter* C)
{
	Super::PrepMoveFor(C);
	if (URLCharacterMovementComponent* Move = Cast<URLCharacterMovementComponent>(C->GetCharacterMovement()))
	{
		Move->bWantsToSprint = bSavedWantsToSprint;
		Move->bWantsToClimb = bSavedWantsToClimb;
	}
}

FSavedMovePtr FNetworkPredictionData_Client_RL::AllocateNewMove()
{
	return FSavedMovePtr(new FSavedMove_RL());
}
