#include "RLCharacter.h"

#include "Riftline.h"
#include "RLCharacterMovementComponent.h"
#include "RLGameMode.h"
#include "RLHealthComponent.h"
#include "RLVisuals.h"
#include "RLWeapon.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float StandingHalfHeight = 88.f;
	constexpr float StandingEyeZ = 68.f;
	constexpr float CrouchedEyeZ = 34.f;
	const FVector HipViewmodel(40.f, 14.f, -14.f);
	const FVector AdsViewmodel(32.f, 0.f, -3.8f);
	const FVector SprintViewmodel(36.f, 10.f, -18.f);

	void MakeHitboxOnly(UStaticMeshComponent* Mesh)
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetOwnerNoSee(true);
	}
}

ARLCharacter::ARLCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<URLCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(34.f, StandingHalfHeight);
	// Las balas impactan contra las mallas (cuerpo y cabeza), no contra la capsula.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
	BaseEyeHeight = StandingEyeZ;
	CrouchedEyeHeight = CrouchedEyeZ;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.f, 0.f, StandingEyeZ));
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(HipFov);

	ViewmodelRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ViewmodelRoot"));
	ViewmodelRoot->SetupAttachment(Camera);
	ViewmodelRoot->SetRelativeLocation(HipViewmodel);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	BodyMesh->SetupAttachment(GetCapsuleComponent());
	if (Cylinder.Succeeded())
	{
		BodyMesh->SetStaticMesh(Cylinder.Object);
	}
	MakeHitboxOnly(BodyMesh);

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	HeadMesh->SetupAttachment(GetCapsuleComponent());
	if (Sphere.Succeeded())
	{
		HeadMesh->SetStaticMesh(Sphere.Object);
	}
	MakeHitboxOnly(HeadMesh);
	HeadMesh->ComponentTags.Add(TEXT("Head"));

	USkeletalMeshComponent* CharacterMesh = GetMesh();
	CharacterMesh->SetOwnerNoSee(true);
	CharacterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CharacterMesh->SetGenerateOverlapEvents(false);
	CharacterMesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -StandingHalfHeight), FRotator(0.f, -90.f, 0.f));
	// El modelo de Tripo mide ~98 uu; escalado a ~176 uu (altura de la capsula).
	CharacterMesh->SetRelativeScale3D(FVector(1.8f));

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Recruit(TEXT("/Game/Models/SK_RecruitAnimated/SK_RecruitAnimated.SK_RecruitAnimated"));
	if (Recruit.Succeeded())
	{
		CharacterMesh->SetSkeletalMesh(Recruit.Object);
		BodyMesh->SetHiddenInGame(true);
		HeadMesh->SetHiddenInGame(true);
	}

	Health = CreateDefaultSubobject<URLHealthComponent>(TEXT("Health"));

	SetBodyLayout(false);
}

void ARLCharacter::SetBodyLayout(bool bCrouched)
{
	// Cilindro basico: 100 uu de alto y 50 de radio. Esfera basica: 50 de radio.
	if (bCrouched)
	{
		BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, -16.f));
		BodyMesh->SetRelativeScale3D(FVector(0.62f, 0.62f, 0.72f));
		HeadMesh->SetRelativeLocation(FVector(0.f, 0.f, 32.f));
	}
	else
	{
		BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, -16.f));
		BodyMesh->SetRelativeScale3D(FVector(0.62f, 0.62f, 1.44f));
		HeadMesh->SetRelativeLocation(FVector(0.f, 0.f, 66.f));
	}
	HeadMesh->SetRelativeScale3D(FVector(0.4f));
}

void ARLCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (GetNetMode() != NM_DedicatedServer)
	{
		CharacterAnimator = UGameInstance::GetSubsystem<URLCharacterAnimator>(GetGameInstance());
	}

	RLVisuals::Paint(BodyMesh, FLinearColor(0.85f, 0.32f, 0.12f));
	RLVisuals::Paint(HeadMesh, FLinearColor(0.9f, 0.75f, 0.6f));

	if (HasAuthority())
	{
		Health->OnDeath.AddUObject(this, &ARLCharacter::HandleDeath);

		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.Instigator = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		for (int32 Index : StartingWeapons)
		{
			if (ARLWeapon* Weapon = GetWorld()->SpawnActor<ARLWeapon>(ARLWeapon::StaticClass(), GetActorTransform(), Params))
			{
				Weapon->InitWeapon(Index);
				Weapons.Add(Weapon);
			}
		}
		CurrentWeaponSlot = 0;
		UpdateWeaponVisibility();
	}
}

void ARLCharacter::Destroyed()
{
	if (HasAuthority())
	{
		for (ARLWeapon* Weapon : Weapons)
		{
			if (Weapon)
			{
				Weapon->Destroy();
			}
		}
		Weapons.Reset();
	}
	Super::Destroyed();
}

// ---------------------------------------------------------------------------
// Entrada
// ---------------------------------------------------------------------------

void ARLCharacter::BuildInputContext()
{
	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this, FName(Name));
		Action->ValueType = Type;
		return Action;
	};

	MoveAction = MakeAction(TEXT("IA_Move"), EInputActionValueType::Axis2D);
	LookAction = MakeAction(TEXT("IA_Look"), EInputActionValueType::Axis2D);
	JumpAction = MakeAction(TEXT("IA_Jump"), EInputActionValueType::Boolean);
	CrouchAction = MakeAction(TEXT("IA_Crouch"), EInputActionValueType::Boolean);
	SprintAction = MakeAction(TEXT("IA_Sprint"), EInputActionValueType::Boolean);
	FireAction = MakeAction(TEXT("IA_Fire"), EInputActionValueType::Boolean);
	AimAction = MakeAction(TEXT("IA_Aim"), EInputActionValueType::Boolean);
	ReloadAction = MakeAction(TEXT("IA_Reload"), EInputActionValueType::Boolean);
	Weapon1Action = MakeAction(TEXT("IA_Weapon1"), EInputActionValueType::Boolean);
	Weapon2Action = MakeAction(TEXT("IA_Weapon2"), EInputActionValueType::Boolean);
	Weapon3Action = MakeAction(TEXT("IA_Weapon3"), EInputActionValueType::Boolean);
	Weapon4Action = MakeAction(TEXT("IA_Weapon4"), EInputActionValueType::Boolean);
	CycleAction = MakeAction(TEXT("IA_CycleWeapon"), EInputActionValueType::Boolean);

	InputContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Riftline"));

	{
		FEnhancedActionKeyMapping& M = InputContext->MapKey(MoveAction, EKeys::W);
		M.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(InputContext));
	}
	{
		FEnhancedActionKeyMapping& M = InputContext->MapKey(MoveAction, EKeys::S);
		M.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(InputContext));
		M.Modifiers.Add(NewObject<UInputModifierNegate>(InputContext));
	}
	{
		FEnhancedActionKeyMapping& M = InputContext->MapKey(MoveAction, EKeys::A);
		M.Modifiers.Add(NewObject<UInputModifierNegate>(InputContext));
	}
	InputContext->MapKey(MoveAction, EKeys::D);
	{
		FEnhancedActionKeyMapping& M = InputContext->MapKey(MoveAction, EKeys::Gamepad_Left2D);
		M.Modifiers.Add(NewObject<UInputModifierDeadZone>(InputContext));
	}

	InputContext->MapKey(LookAction, EKeys::Mouse2D);

	InputContext->MapKey(JumpAction, EKeys::SpaceBar);
	InputContext->MapKey(JumpAction, EKeys::Gamepad_FaceButton_Bottom);
	InputContext->MapKey(CrouchAction, EKeys::LeftControl);
	InputContext->MapKey(CrouchAction, EKeys::C);
	InputContext->MapKey(CrouchAction, EKeys::Gamepad_FaceButton_Right);
	InputContext->MapKey(SprintAction, EKeys::LeftShift);
	InputContext->MapKey(SprintAction, EKeys::Gamepad_LeftThumbstick);
	InputContext->MapKey(FireAction, EKeys::LeftMouseButton);
	InputContext->MapKey(FireAction, EKeys::Gamepad_RightTriggerAxis);
	InputContext->MapKey(AimAction, EKeys::RightMouseButton);
	InputContext->MapKey(AimAction, EKeys::Gamepad_LeftTriggerAxis);
	InputContext->MapKey(ReloadAction, EKeys::R);
	InputContext->MapKey(ReloadAction, EKeys::Gamepad_FaceButton_Left);
	InputContext->MapKey(Weapon1Action, EKeys::One);
	InputContext->MapKey(Weapon2Action, EKeys::Two);
	InputContext->MapKey(Weapon3Action, EKeys::Three);
	InputContext->MapKey(Weapon4Action, EKeys::Four);
	InputContext->MapKey(CycleAction, EKeys::MouseScrollUp);
	InputContext->MapKey(CycleAction, EKeys::MouseScrollDown);
	InputContext->MapKey(CycleAction, EKeys::Gamepad_FaceButton_Top);
}

void ARLCharacter::AddInputContextToPlayer()
{
	const APlayerController* PC = Cast<APlayerController>(Controller);
	const ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	if (!LocalPlayer)
	{
		return;
	}
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
	{
		if (!InputContext)
		{
			BuildInputContext();
		}
		// Al reaparecer, el contexto del personaje anterior seguiria registrado y consumiria las teclas.
		Subsystem->ClearAllMappings();
		Subsystem->AddMappingContext(InputContext, 0);
	}
}

void ARLCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	AddInputContextToPlayer();
}

void ARLCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (!InputContext)
	{
		BuildInputContext();
	}

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		UE_LOG(LogRiftline, Error, TEXT("Se esperaba UEnhancedInputComponent; revisa DefaultInput.ini"));
		return;
	}

	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ARLCharacter::OnMoveAction);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &ARLCharacter::OnLookAction);
	Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ARLCharacter::Jump);
	Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ARLCharacter::StopJumping);
	Input->BindAction(CrouchAction, ETriggerEvent::Started, this, &ARLCharacter::OnCrouchPressed);
	Input->BindAction(CrouchAction, ETriggerEvent::Completed, this, &ARLCharacter::OnCrouchReleased);
	Input->BindAction(SprintAction, ETriggerEvent::Started, this, &ARLCharacter::OnSprintPressed);
	Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &ARLCharacter::OnSprintReleased);
	Input->BindAction(FireAction, ETriggerEvent::Started, this, &ARLCharacter::StartFire);
	Input->BindAction(FireAction, ETriggerEvent::Completed, this, &ARLCharacter::StopFire);
	Input->BindAction(AimAction, ETriggerEvent::Started, this, &ARLCharacter::OnAimPressed);
	Input->BindAction(AimAction, ETriggerEvent::Completed, this, &ARLCharacter::OnAimReleased);
	Input->BindAction(ReloadAction, ETriggerEvent::Started, this, &ARLCharacter::Reload);
	Input->BindAction(Weapon1Action, ETriggerEvent::Started, this, &ARLCharacter::OnWeapon1);
	Input->BindAction(Weapon2Action, ETriggerEvent::Started, this, &ARLCharacter::OnWeapon2);
	Input->BindAction(Weapon3Action, ETriggerEvent::Started, this, &ARLCharacter::OnWeapon3);
	Input->BindAction(Weapon4Action, ETriggerEvent::Started, this, &ARLCharacter::OnWeapon4);
	Input->BindAction(CycleAction, ETriggerEvent::Started, this, &ARLCharacter::CycleWeapon);
}

void ARLCharacter::OnMoveAction(const FInputActionValue& Value)
{
	MoveInput(Value.Get<FVector2D>());
}

void ARLCharacter::OnLookAction(const FInputActionValue& Value)
{
	LookInput(Value.Get<FVector2D>() * MouseSensitivity);
}

void ARLCharacter::MoveInput(const FVector2D& Axis)
{
	if (!Controller || !IsAlive())
	{
		return;
	}
	const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FRotationMatrix Matrix(YawRotation);
	AddMovementInput(Matrix.GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(Matrix.GetUnitAxis(EAxis::Y), Axis.X);
}

void ARLCharacter::LookInput(const FVector2D& DeltaDegrees)
{
	const FVector2D AppliedDelta = ApplyLookDelta(DeltaDegrees);
	if (IsLocallyControlled() && !DeltaDegrees.IsNearlyZero())
	{
		if (ARLWeapon* Weapon = GetCurrentWeapon())
		{
			Weapon->OnOwnerLookInput(AppliedDelta);
		}
	}
}

FVector2D ARLCharacter::ApplyLookDelta(const FVector2D& DeltaDegrees)
{
	if (!Controller)
	{
		return FVector2D::ZeroVector;
	}
	const FRotator Previous = Controller->GetControlRotation().GetNormalized();
	const FRotator Rotation(
		FMath::Clamp(Previous.Pitch + DeltaDegrees.Y, -88.0, 88.0),
		FRotator::NormalizeAxis(Previous.Yaw + DeltaDegrees.X),
		0.0);
	Controller->SetControlRotation(Rotation);
	return FVector2D(FRotator::NormalizeAxis(Rotation.Yaw - Previous.Yaw), Rotation.Pitch - Previous.Pitch);
}

void ARLCharacter::SetSprintHeld(bool bHeld)
{
	bToggleSprint = false;
	if (URLCharacterMovementComponent* Move = GetRLMovement())
	{
		Move->bWantsToSprint = bHeld;
	}
	if (bHeld)
	{
		SetAiming(false);
	}
}

void ARLCharacter::ToggleSprint()
{
	if (URLCharacterMovementComponent* Move = GetRLMovement())
	{
		Move->bWantsToSprint = !Move->bWantsToSprint;
		bToggleSprint = Move->bWantsToSprint;
		if (Move->bWantsToSprint)
		{
			SetAiming(false);
		}
	}
}

void ARLCharacter::SetCrouchHeld(bool bHeld)
{
	if (bHeld)
	{
		Crouch();
	}
	else
	{
		UnCrouch();
	}
}

void ARLCharacter::ToggleCrouch()
{
	const URLCharacterMovementComponent* Move = GetRLMovement();
	if (bIsCrouched || (Move && Move->bWantsToCrouch))
	{
		UnCrouch();
	}
	else
	{
		Crouch();
	}
}

void ARLCharacter::Jump()
{
	if (!IsAlive())
	{
		return;
	}
	// Saltar desde un deslizamiento o agachado: nos levantamos en el mismo movimiento.
	if (bIsCrouched || (GetRLMovement() && GetRLMovement()->bWantsToCrouch))
	{
		UnCrouch();
	}
	if (URLCharacterMovementComponent* Move = GetRLMovement())
	{
		Move->bWantsToClimb = true;
	}
	Super::Jump();
}

void ARLCharacter::StopJumping()
{
	if (URLCharacterMovementComponent* Move = GetRLMovement())
	{
		Move->bWantsToClimb = false;
	}
	Super::StopJumping();
}

void ARLCharacter::EquipWeaponAuthority(const ARLWeapon* Weapon)
{
	if (!HasAuthority() || !IsAlive())
	{
		return;
	}
	const int32 Slot = Weapons.IndexOfByKey(Weapon);
	if (Slot != INDEX_NONE && Slot != CurrentWeaponSlot)
	{
		CurrentWeaponSlot = Slot;
		bIsAiming = false;
		UpdateWeaponVisibility();
	}
}

bool ARLCharacter::CanJumpInternal_Implementation() const
{
	// A diferencia de ACharacter, permitimos saltar agachado (salto desde deslizamiento).
	return IsAlive() && JumpIsAllowedInternal();
}

void ARLCharacter::StartFire()
{
	if (!IsAlive())
	{
		return;
	}
	if (URLCharacterMovementComponent* Move = GetRLMovement())
	{
		Move->bWantsToSprint = false;
		bToggleSprint = false;
	}
	if (ARLWeapon* Weapon = GetCurrentWeapon())
	{
		Weapon->StartFire();
	}
}

void ARLCharacter::StopFire()
{
	if (ARLWeapon* Weapon = GetCurrentWeapon())
	{
		Weapon->StopFire();
	}
}

void ARLCharacter::Reload()
{
	if (ARLWeapon* Weapon = GetCurrentWeapon())
	{
		if (IsAlive())
		{
			Weapon->StartReload();
		}
	}
}

void ARLCharacter::SetAiming(bool bAim)
{
	bAim = bAim && IsAlive();
	if (bIsAiming == bAim)
	{
		return;
	}
	bIsAiming = bAim;
	if (bAim)
	{
		if (URLCharacterMovementComponent* Move = GetRLMovement())
		{
			Move->bWantsToSprint = false;
			bToggleSprint = false;
		}
	}
	if (!HasAuthority())
	{
		ServerSetAiming(bAim);
	}
}

void ARLCharacter::ServerSetAiming_Implementation(bool bAim)
{
	bIsAiming = bAim && IsAlive();
}

void ARLCharacter::EquipWeapon(int32 Slot)
{
	if (!Weapons.IsValidIndex(Slot) || Slot == CurrentWeaponSlot || !IsAlive())
	{
		return;
	}
	if (ARLWeapon* Old = GetCurrentWeapon())
	{
		Old->StopFire();
	}
	CurrentWeaponSlot = Slot;
	SetAiming(false);
	UpdateWeaponVisibility();
	if (!HasAuthority())
	{
		ServerEquipWeapon(Slot);
	}
}

void ARLCharacter::CycleWeapon()
{
	if (Weapons.Num() > 1)
	{
		EquipWeapon((CurrentWeaponSlot + 1) % Weapons.Num());
	}
}

void ARLCharacter::ServerEquipWeapon_Implementation(int32 Slot)
{
	if (Weapons.IsValidIndex(Slot) && IsAlive())
	{
		CurrentWeaponSlot = Slot;
		bIsAiming = false;
		UpdateWeaponVisibility();
	}
}

void ARLCharacter::UpdateWeaponVisibility()
{
	for (int32 i = 0; i < Weapons.Num(); ++i)
	{
		if (Weapons[i])
		{
			Weapons[i]->SetEquipped(i == CurrentWeaponSlot && !bIsDead);
		}
	}
}

void ARLCharacter::OnRep_Weapons()
{
	UpdateWeaponVisibility();
}

void ARLCharacter::OnRep_CurrentWeaponSlot()
{
	UpdateWeaponVisibility();
}

// ---------------------------------------------------------------------------
// Consultas
// ---------------------------------------------------------------------------

URLCharacterMovementComponent* ARLCharacter::GetRLMovement() const
{
	return Cast<URLCharacterMovementComponent>(GetCharacterMovement());
}

ARLWeapon* ARLCharacter::GetCurrentWeapon() const
{
	return Weapons.IsValidIndex(CurrentWeaponSlot) ? Weapons[CurrentWeaponSlot].Get() : nullptr;
}

bool ARLCharacter::IsAlive() const
{
	return !bIsDead && Health && !Health->IsDead();
}

bool ARLCharacter::IsSliding() const
{
	const URLCharacterMovementComponent* Move = GetRLMovement();
	return Move && Move->IsSliding();
}

bool ARLCharacter::IsAirborne() const
{
	const URLCharacterMovementComponent* Move = GetRLMovement();
	return Move && Move->IsFalling();
}

void ARLCharacter::GetAimPoint(FVector& OutLocation, FRotator& OutRotation) const
{
	// El jugador local dispara desde su camara (interpolada). En el servidor la camara de un
	// jugador remoto no se interpola, asi que el ojo se calcula desde la capsula y la postura.
	if (IsLocallyControlled())
	{
		OutLocation = Camera->GetComponentLocation();
		OutRotation = GetViewRotation();
		return;
	}
	OutLocation = GetActorLocation() + FVector(0.f, 0.f, bIsCrouched ? CrouchedEyeZ : StandingEyeZ);
	OutRotation = GetBaseAimRotation();
}

// ---------------------------------------------------------------------------
// Combate
// ---------------------------------------------------------------------------

FVector2D ARLCharacter::AddRecoil(double PitchDegrees, double YawDegrees)
{
	return IsLocallyControlled() ? ApplyLookDelta(FVector2D(YawDegrees, PitchDegrees)) : FVector2D::ZeroVector;
}

void ARLCharacter::OnWeaponFired()
{
	LastShotTime = GetWorld()->GetTimeSeconds();
}

void ARLCharacter::ClientConfirmHit_Implementation(FVector_NetQuantize Location, float Damage, bool bHead, bool bShield, bool bShieldBroken, bool bKill)
{
	const double Now = GetWorld()->GetTimeSeconds();
	RecentHits.RemoveAll([Now](const FRLHitConfirm& Hit) { return Now - Hit.Time > 1.5; });

	FRLHitConfirm& Hit = RecentHits.AddDefaulted_GetRef();
	Hit.Location = Location;
	Hit.Damage = Damage;
	Hit.bHead = bHead;
	Hit.bShield = bShield;
	Hit.bShieldBroken = bShieldBroken;
	Hit.bKill = bKill;
	Hit.Time = Now;
}

float ARLCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Base = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (!HasAuthority() || !Health)
	{
		return 0.f;
	}
	return Health->ApplyDamage(Base, EventInstigator).Total();
}

void ARLCharacter::HandleDeath(AController* Killer)
{
	if (bIsDead)
	{
		return;
	}
	bIsDead = true;
	ApplyDeadState();

	if (ARLGameMode* GameMode = GetWorld()->GetAuthGameMode<ARLGameMode>())
	{
		GameMode->OnPlayerKilled(GetController(), Killer);
	}
}

void ARLCharacter::OnRep_IsDead()
{
	if (bIsDead)
	{
		ApplyDeadState();
	}
}

void ARLCharacter::ApplyDeadState()
{
	StopFire();
	bIsAiming = false;
	UpdateWeaponVisibility();
	GetMesh()->SetHiddenInGame(true);
	BodyMesh->SetHiddenInGame(true);
	HeadMesh->SetHiddenInGame(true);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
}

// ---------------------------------------------------------------------------
// Camara y modelo en primera persona
// ---------------------------------------------------------------------------

void ARLCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	// La capsula baja de golpe; compensamos la camara para que el descenso sea suave.
	Camera->AddRelativeLocation(FVector(0.f, 0.f, ScaledHalfHeightAdjust));
	SetBodyLayout(true);
}

void ARLCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	Camera->AddRelativeLocation(FVector(0.f, 0.f, -ScaledHalfHeightAdjust));
	SetBodyLayout(false);
}

void ARLCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (CharacterAnimator && IsAlive())
	{
		CharacterAnimator->Update(*this, ActiveAnimation);
	}

	if (IsLocallyControlled())
	{
		UpdateCameraAndViewmodel(DeltaSeconds);

		URLCharacterMovementComponent* Move = GetRLMovement();
		if (bToggleSprint && Move && Move->GetCurrentAcceleration().IsNearlyZero())
		{
			Move->bWantsToSprint = false;
			bToggleSprint = false;
		}
	}
}

void ARLCharacter::UpdateCameraAndViewmodel(float DeltaSeconds)
{
	const URLCharacterMovementComponent* Move = GetRLMovement();
	const ARLWeapon* Weapon = GetCurrentWeapon();
	const bool bSprinting = Move && Move->IsSprinting();
	const bool bSliding = Move && Move->IsSliding();

	// Campo de vision.
	float TargetFov = HipFov;
	if (bIsAiming && Weapon)
	{
		TargetFov = Weapon->GetStats().AdsFov;
	}
	else if (bSprinting || bSliding)
	{
		TargetFov = HipFov + 6.f;
	}
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, TargetFov, DeltaSeconds, 12.f));

	// Altura de ojos suave al agacharse/levantarse.
	FVector CameraLocation = Camera->GetRelativeLocation();
	const float TargetEyeZ = bIsCrouched ? CrouchedEyeZ : StandingEyeZ;
	CameraLocation.Z = FMath::FInterpTo(CameraLocation.Z, TargetEyeZ, DeltaSeconds, 12.f);
	Camera->SetRelativeLocation(CameraLocation);

	// Posicion del arma: cadera, apuntado o carrera, con balanceo al caminar.
	FVector TargetLocation = bIsAiming ? AdsViewmodel : (bSprinting ? SprintViewmodel : HipViewmodel);
	FRotator TargetRotation = bSprinting ? FRotator(-12.f, 28.f, -8.f) : FRotator::ZeroRotator;
	if (bSliding)
	{
		TargetRotation.Roll = -14.f;
	}

	const float Speed = GetVelocity().Size2D();
	if (Move && Move->IsMovingOnGround() && Speed > 20.f && !bSliding)
	{
		BobTime += DeltaSeconds * (Speed / 100.f) * 1.6f;
		const float Amount = FMath::Clamp(Speed / 600.f, 0.f, 1.f) * (bIsAiming ? 0.2f : 1.f);
		TargetLocation += FVector(0.f, FMath::Sin(BobTime) * 0.8f, -FMath::Abs(FMath::Cos(BobTime)) * 0.7f) * Amount;
	}

	const float SinceShot = GetWorld()->GetTimeSeconds() - LastShotTime;
	TargetLocation.X -= 3.f * FMath::Clamp(1.f - SinceShot / 0.08f, 0.f, 1.f);

	const float Speed2 = bIsAiming ? 18.f : 10.f;
	ViewmodelRoot->SetRelativeLocation(FMath::VInterpTo(ViewmodelRoot->GetRelativeLocation(), TargetLocation, DeltaSeconds, Speed2));
	ViewmodelRoot->SetRelativeRotation(FMath::RInterpTo(ViewmodelRoot->GetRelativeRotation(), TargetRotation, DeltaSeconds, 10.f));
}

void ARLCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARLCharacter, Weapons);
	DOREPLIFETIME_CONDITION(ARLCharacter, CurrentWeaponSlot, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ARLCharacter, bIsAiming, COND_SkipOwner);
	DOREPLIFETIME(ARLCharacter, bIsDead);
}
