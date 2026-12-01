#include "RLWeapon.h"

#include "Riftline.h"
#include "RLCharacter.h"
#include "RLHealthComponent.h"
#include "RLShotFx.h"
#include "RLVisuals.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RotationMatrix.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	constexpr float RecoilResetDelay = 0.25f;

	TArray<FVector> BuildShotDirections(const FVector& Aim, const FRLWeaponStats& Stats)
	{
		const int32 PelletCount = FMath::Max(1, Stats.Pellets);
		TArray<FVector> Directions;
		Directions.Reserve(PelletCount);
		Directions.Add(Aim);
		if (PelletCount == 1)
		{
			return Directions;
		}

		const int32 RingCount = PelletCount - 1;
		const FRotationMatrix AimBasis(Aim.Rotation());
		const FVector Right = AimBasis.GetUnitAxis(EAxis::Y);
		const FVector Up = AimBasis.GetUnitAxis(EAxis::Z);
		const double Radius = FMath::DegreesToRadians(static_cast<double>(Stats.PelletSpreadDeg));
		const FVector Forward = Aim * FMath::Cos(Radius);
		const double RingRadius = FMath::Sin(Radius);
		const double AngleStep = FMath::DegreesToRadians(360.0) / RingCount;
		for (int32 Pellet = 0; Pellet < RingCount; ++Pellet)
		{
			const double Angle = Pellet * AngleStep;
			const FVector Radial = Right * FMath::Cos(Angle) + Up * FMath::Sin(Angle);
			Directions.Add(Forward + Radial * RingRadius);
		}
		return Directions;
	}

	UStaticMeshComponent* MakeWeaponPart(AActor* Owner, USceneComponent* Parent, const TCHAR* Name, UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Part = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);
		Part->SetGenerateOverlapEvents(false);
		return Part;
	}
}

ARLWeapon::ARLWeapon()
{
	PrimaryActorTick.bCanEverTick = true;
	// La recuperacion se ejecuta despues de procesar la entrada de camara.
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	bReplicates = true;
	SetReplicatingMovement(false);
	bOnlyRelevantToOwner = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* CubeMesh = Cube.Succeeded() ? Cube.Object : nullptr;

	ModelMesh = MakeWeaponPart(this, Root, TEXT("ModelMesh"), nullptr);
	BodyMesh = MakeWeaponPart(this, Root, TEXT("Body"), CubeMesh);
	BarrelMesh = MakeWeaponPart(this, Root, TEXT("Barrel"), CubeMesh);
	MagMesh = MakeWeaponPart(this, Root, TEXT("Mag"), CubeMesh);
	SightMesh = MakeWeaponPart(this, Root, TEXT("Sight"), CubeMesh);

	Muzzle = CreateDefaultSubobject<USceneComponent>(TEXT("Muzzle"));
	Muzzle->SetupAttachment(Root);
}

void ARLWeapon::BeginPlay()
{
	Super::BeginPlay();
	ApplyVisuals();
	AttachToOwner();
}

void ARLWeapon::InitWeapon(int32 InWeaponIndex)
{
	WeaponIndex = FMath::Clamp(InWeaponIndex, 0, RLWeapons::GetTable().Num() - 1);
	RefillAll();
	ApplyVisuals();
	AttachToOwner();
}

void ARLWeapon::RefillAll()
{
	if (!HasAuthority())
	{
		return;
	}
	Ammo = GetStats().MagazineSize;
	Reserve = GetStats().StartingReserve;
	bReloading = false;
}

ARLCharacter* ARLWeapon::GetOwnerCharacter() const
{
	return Cast<ARLCharacter>(GetOwner());
}

void ARLWeapon::OnRep_Owner()
{
	Super::OnRep_Owner();
	AttachToOwner();
}

void ARLWeapon::AttachToOwner()
{
	if (ARLCharacter* Char = GetOwnerCharacter())
	{
		if (USceneComponent* Anchor = Char->GetViewmodelRoot())
		{
			AttachToComponent(Anchor, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			// La malla importada usa su propia escala. Las piezas de respaldo se compactan juntas.
			Root->SetRelativeScale3D(FVector(ModelMesh->GetStaticMesh() ? 1.f : 0.45f));
		}
	}
}

void ARLWeapon::ApplyVisuals()
{
	const FRLWeaponStats& Stats = GetStats();
	UStaticMesh* Mesh = Stats.MeshPath.IsEmpty() ? nullptr : LoadObject<UStaticMesh>(nullptr, *Stats.MeshPath);
	ModelMesh->SetStaticMesh(Mesh);
	const bool bUseModelMesh = Mesh != nullptr;
	BodyMesh->SetHiddenInGame(bUseModelMesh);
	BarrelMesh->SetHiddenInGame(bUseModelMesh);
	MagMesh->SetHiddenInGame(bUseModelMesh);
	SightMesh->SetHiddenInGame(bUseModelMesh);

	if (bUseModelMesh)
	{
		ModelMesh->SetRelativeLocationAndRotation(Stats.MeshOffset, Stats.MeshRotation);
		ModelMesh->SetRelativeScale3D(Stats.MeshScale);
		Muzzle->SetRelativeLocation(Stats.MuzzleOffset);
		return;
	}

	// Proporciones distintas por arma para distinguirlas a simple vista.
	const bool bShotgun = Stats.Pellets > 1;
	const bool bSmg = WeaponIndex == 2;
	const float BodyLength = bShotgun ? 0.55f : (bSmg ? 0.34f : 0.46f);
	const float BarrelLength = bShotgun ? 0.32f : (bSmg ? 0.14f : 0.26f);
	const float BarrelThick = bShotgun ? 0.05f : 0.03f;

	BodyMesh->SetRelativeLocation(FVector::ZeroVector);
	BodyMesh->SetRelativeScale3D(FVector(BodyLength, 0.07f, 0.11f));

	const float BodyFront = BodyLength * 50.f;
	const float BarrelHalf = BarrelLength * 50.f;
	BarrelMesh->SetRelativeLocation(FVector(BodyFront + BarrelHalf, 0.f, 2.f));
	BarrelMesh->SetRelativeScale3D(FVector(BarrelLength, BarrelThick, BarrelThick));

	MagMesh->SetRelativeLocation(FVector(bShotgun ? BodyFront * 0.4f : 4.f, 0.f, -10.f));
	MagMesh->SetRelativeScale3D(bShotgun ? FVector(0.3f, 0.06f, 0.05f) : FVector(0.08f, 0.05f, 0.15f));

	SightMesh->SetRelativeLocation(FVector(-4.f, 0.f, 7.5f));
	SightMesh->SetRelativeScale3D(FVector(0.1f, 0.03f, 0.04f));

	Muzzle->SetRelativeLocation(FVector(BodyFront + BarrelHalf * 2.f, 0.f, 2.f));

	RLVisuals::Paint(BodyMesh, Stats.BodyColor);
	RLVisuals::Paint(BarrelMesh, Stats.BodyColor * 0.6f);
	RLVisuals::Paint(MagMesh, Stats.AccentColor);
	RLVisuals::Paint(SightMesh, Stats.AccentColor);
}

void ARLWeapon::OnRep_WeaponIndex()
{
	ApplyVisuals();
	AttachToOwner();
}

void ARLWeapon::OnRep_Reloading()
{
	if (!bReloading)
	{
		GetWorldTimerManager().ClearTimer(ClientReloadSafetyTimer);
	}
}

void ARLWeapon::SetEquipped(bool bInEquipped)
{
	bEquipped = bInEquipped;
	SetActorHiddenInGame(!bEquipped);
	if (!bEquipped)
	{
		StopFire();
		AccumulatedRecoil = FVector2D::ZeroVector;
		bManualLookSinceTick = false;
		GetWorldTimerManager().ClearTimer(ReloadTimer);
		GetWorldTimerManager().ClearTimer(ClientReloadSafetyTimer);
		bReloading = false;
	}
}

// ---------------------------------------------------------------------------
// Disparo
// ---------------------------------------------------------------------------

float ARLWeapon::GetCurrentSpread() const
{
	const FRLWeaponStats& Stats = GetStats();
	return Stats.Pellets > 1 ? Stats.PelletSpreadDeg : 0.f;
}

void ARLWeapon::OnOwnerLookInput(const FVector2D& AppliedDelta)
{
	bManualLookSinceTick = true;
	// Solo el movimiento contrario al retroceso compensa el acumulado.
	const auto Compensate = [](double Recoil, double Look)
	{
		return FMath::Clamp(Recoil + Look, FMath::Min(Recoil, 0.0), FMath::Max(Recoil, 0.0));
	};

	AccumulatedRecoil.X = Compensate(AccumulatedRecoil.X, AppliedDelta.X);
	AccumulatedRecoil.Y = Compensate(AccumulatedRecoil.Y, AppliedDelta.Y);
}

void ARLWeapon::StartFire()
{
	if (!bEquipped)
	{
		return;
	}
	bTriggerHeld = true;
	FireOnce();

	if (GetStats().bAutomatic)
	{
		GetWorldTimerManager().SetTimer(AutoFireTimer, this, &ARLWeapon::FireOnce, GetFireInterval(), true);
	}
}

void ARLWeapon::StopFire()
{
	bTriggerHeld = false;
	GetWorldTimerManager().ClearTimer(AutoFireTimer);
}

bool ARLWeapon::TraceShot(const FVector& Start, const FVector& Dir, FHitResult& OutHit) const
{
	const FVector End = Start + Dir * GetStats().Range;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RLWeaponTrace), true);
	Params.AddIgnoredActor(this);
	if (const ARLCharacter* Char = GetOwnerCharacter())
	{
		Params.AddIgnoredActor(Char);
	}
	const bool bHit = GetWorld()->LineTraceSingleByChannel(OutHit, Start, End, RL_TRACE_WEAPON, Params);
	if (!bHit)
	{
		OutHit.TraceEnd = End;
		OutHit.ImpactPoint = End;
	}
	return bHit;
}

void ARLWeapon::FireOnce()
{
	ARLCharacter* Char = GetOwnerCharacter();
	if (!Char || !Char->IsLocallyControlled() || !Char->IsAlive() || !bEquipped)
	{
		StopFire();
		return;
	}
	if (bReloading)
	{
		return;
	}
	if (Ammo <= 0)
	{
		GetWorldTimerManager().ClearTimer(AutoFireTimer);
		StartReload();
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	const float TimeSinceLastShot = Now - LastFireTime;
	if (TimeSinceLastShot < GetFireInterval() - 0.005f)
	{
		return;
	}
	if (TimeSinceLastShot > RecoilResetDelay)
	{
		ShotIndex = 0;
	}
	LastFireTime = Now;

	const FRLWeaponStats& Stats = GetStats();
	FVector EyeLocation;
	FRotator EyeRotation;
	Char->GetAimPoint(EyeLocation, EyeRotation);

	const FVector Aim = EyeRotation.Vector();
	const FVector MuzzleLocation = Muzzle->GetComponentLocation();

	for (const FVector& Dir : BuildShotDirections(Aim, Stats))
	{
		FHitResult Hit;
		const bool bHit = TraceShot(EyeLocation, Dir, Hit);
		ARLShotFx::SpawnShot(GetWorld(), MuzzleLocation, Hit.ImpactPoint, bHit, Stats.AccentColor);
	}

	if (!HasAuthority())
	{
		Ammo = FMath::Max(0, Ammo - 1);
	}
	Char->OnWeaponFired();
	// En el host, validar la direccion antes de aplicar el retroceso local.
	ServerFire(EyeLocation, Aim);

	if (!Stats.RecoilPattern.IsEmpty())
	{
		const FVector2D& Pattern = Stats.RecoilPattern[FMath::Min(ShotIndex, Stats.RecoilPattern.Num() - 1)];
		const float Mult = Char->IsAiming() ? Stats.AdsRecoilMultiplier : 1.f;
		AccumulatedRecoil += Char->AddRecoil(Pattern.Y * Mult, Pattern.X * Mult);
	}
	++ShotIndex;
}

void ARLWeapon::ServerFire_Implementation(FVector_NetQuantize Start, FVector_NetQuantizeNormal AimDirection)
{
	ARLCharacter* Char = GetOwnerCharacter();
	if (!Char || !Char->IsAlive())
	{
		return;
	}

	// El cambio de arma viaja por el personaje y el disparo por el arma: pueden llegar en desorden.
	if (!bEquipped)
	{
		Char->EquipWeaponAuthority(this);
	}
	if (bReloading || Ammo <= 0 || !bEquipped)
	{
		RejectShot();
		return;
	}

	FVector ServerEye;
	FRotator ServerAim;
	Char->GetAimPoint(ServerEye, ServerAim);

	// El cliente envia el eje central. El servidor genera el anillo a partir de ese eje.
	const FVector Aim = FVector(AimDirection).GetSafeNormal();
	const double MinAimDot = FMath::Cos(FMath::DegreesToRadians(10.0));
	if (AimDirection.ContainsNaN() || Aim.IsNearlyZero() || FVector::DotProduct(Aim, ServerAim.Vector()) < MinAimDot)
	{
		RejectShot();
		return;
	}
	if (!ConsumeServerShot(GetWorld()->GetTimeSeconds()))
	{
		RejectShot();
		return;
	}
	Ammo = FMath::Max(0, Ammo - 1);

	// Aceptamos el origen del cliente (mas preciso con latencia) solo si esta cerca y sin paredes en medio.
	FVector TraceStart = ServerEye;
	if (FVector::DistSquared(Start, ServerEye) < FMath::Square(200.f))
	{
		FCollisionQueryParams OcclusionParams(SCENE_QUERY_STAT(RLShotOrigin), false);
		OcclusionParams.AddIgnoredActor(this);
		OcclusionParams.AddIgnoredActor(Char);
		if (!GetWorld()->LineTraceTestByChannel(ServerEye, Start, ECC_Visibility, OcclusionParams))
		{
			TraceStart = Start;
		}
	}
	struct FPendingHit
	{
		float Damage = 0.f;
		bool bHead = false;
		FVector Location = FVector::ZeroVector;
	};
	TMap<AActor*, FPendingHit> HitsByActor;

	TArray<FVector_NetQuantize> Ends;
	TArray<bool> Impacts;
	const FRLWeaponStats& Stats = GetStats();
	for (const FVector& Dir : BuildShotDirections(Aim, Stats))
	{
		FHitResult Hit;
		const bool bHit = TraceShot(TraceStart, Dir, Hit);
		Ends.Add(Hit.ImpactPoint);
		Impacts.Add(bHit);

		AActor* HitActor = Hit.GetActor();
		if (!bHit || !HitActor || !HitActor->FindComponentByClass<URLHealthComponent>())
		{
			continue;
		}

		const bool bHead = Hit.GetComponent() && Hit.GetComponent()->ComponentHasTag(TEXT("Head"));
		FPendingHit& Pending = HitsByActor.FindOrAdd(HitActor);
		Pending.Damage += Stats.Damage * (bHead ? Stats.HeadshotMultiplier : 1.f);
		Pending.bHead |= bHead;
		Pending.Location = Hit.ImpactPoint;
	}

	for (const TPair<AActor*, FPendingHit>& Pair : HitsByActor)
	{
		URLHealthComponent* Health = Pair.Key->FindComponentByClass<URLHealthComponent>();
		const FRLDamageResult Result = Health->ApplyDamage(Pair.Value.Damage, Char->GetController());
		if (Result.Total() > 0.f)
		{
			Char->ClientConfirmHit(Pair.Value.Location, Result.Total(), Pair.Value.bHead,
				Result.ShieldDamage > 0.f, Result.bShieldBroken, Result.bKilled);
		}
	}

	MulticastShotFx(Muzzle->GetComponentLocation(), Ends, Impacts);
}

void ARLWeapon::MulticastShotFx_Implementation(FVector_NetQuantize Start, const TArray<FVector_NetQuantize>& Ends, const TArray<bool>& Impacts)
{
	ARLCharacter* Char = GetOwnerCharacter();
	if (Char && Char->IsLocallyControlled())
	{
		return; // El tirador ya dibujo sus propios efectos.
	}
	if (Char)
	{
		Char->OnWeaponFired();
	}
	for (int32 i = 0; i < Ends.Num(); ++i)
	{
		ARLShotFx::SpawnShot(GetWorld(), Start, Ends[i], Impacts.IsValidIndex(i) && Impacts[i], GetStats().AccentColor);
	}
}

// ---------------------------------------------------------------------------
// Recarga
// ---------------------------------------------------------------------------

void ARLWeapon::StartReload()
{
	if (bReloading || Ammo >= GetStats().MagazineSize || Reserve <= 0 || !bEquipped)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(AutoFireTimer);

	if (!HasAuthority())
	{
		// Prediccion local; el servidor confirma con la replicacion de bReloading.
		bReloading = true;
		GetWorldTimerManager().SetTimer(ClientReloadSafetyTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			bReloading = false;
		}), GetStats().ReloadTime + 0.75f, false);
	}
	ServerStartReload();
}

bool ARLWeapon::ConsumeServerShot(float Now)
{
	const float Interval = GetFireInterval();
	ServerShotBudget = FMath::Min(2.f, ServerShotBudget + (Now - LastBudgetTime) / Interval);
	LastBudgetTime = Now;
	if (ServerShotBudget < 0.95f)
	{
		return false;
	}
	ServerShotBudget -= 1.f;
	return true;
}

void ARLWeapon::RejectShot()
{
	const ARLCharacter* Char = GetOwnerCharacter();
	if (Char && !Char->IsLocallyControlled())
	{
		ClientSyncAmmo(Ammo, Reserve);
	}
}

void ARLWeapon::ClientSyncAmmo_Implementation(int32 InAmmo, int32 InReserve)
{
	Ammo = InAmmo;
	Reserve = InReserve;
}

void ARLWeapon::ServerStartReload_Implementation()
{
	if (!bEquipped)
	{
		if (ARLCharacter* Char = GetOwnerCharacter())
		{
			Char->EquipWeaponAuthority(this);
		}
	}
	if (bReloading || Ammo >= GetStats().MagazineSize || Reserve <= 0 || !bEquipped)
	{
		return;
	}
	bReloading = true;
	GetWorldTimerManager().SetTimer(ReloadTimer, this, &ARLWeapon::FinishReload, GetStats().ReloadTime, false);
}

void ARLWeapon::FinishReload()
{
	const int32 Needed = GetStats().MagazineSize - Ammo;
	const int32 Taken = FMath::Min(Needed, Reserve);
	Ammo += Taken;
	Reserve -= Taken;
	bReloading = false;
}

void ARLWeapon::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ARLCharacter* Char = GetOwnerCharacter();
	if (!Char || !Char->IsLocallyControlled() || !Char->IsAlive() || !bEquipped)
	{
		return;
	}
	if (ShotIndex > 0 && GetWorld()->GetTimeSeconds() - LastFireTime > RecoilResetDelay)
	{
		ShotIndex = 0;
	}

	const bool bHadManualLook = bManualLookSinceTick;
	bManualLookSinceTick = false;
	if (bTriggerHeld || bHadManualLook || AccumulatedRecoil.IsNearlyZero())
	{
		return;
	}

	const double MaxStep = GetStats().RecoilRecoverySpeed * DeltaSeconds;
	const FVector2D Recovery = -AccumulatedRecoil.GetClampedToMaxSize(MaxStep);
	AccumulatedRecoil += Char->AddRecoil(Recovery.Y, Recovery.X);
}

void ARLWeapon::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARLWeapon, WeaponIndex);
	DOREPLIFETIME(ARLWeapon, Ammo);
	DOREPLIFETIME(ARLWeapon, Reserve);
	DOREPLIFETIME(ARLWeapon, bReloading);
}
