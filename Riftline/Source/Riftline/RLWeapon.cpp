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
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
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
	bReplicates = true;
	SetReplicatingMovement(false);
	bOnlyRelevantToOwner = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* CubeMesh = Cube.Succeeded() ? Cube.Object : nullptr;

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
			// Modelo en primera persona compacto (las piezas se definen a escala 1).
			Root->SetRelativeScale3D(FVector(0.45f));
		}
	}
}

void ARLWeapon::ApplyVisuals()
{
	// Proporciones distintas por arma para distinguirlas a simple vista.
	const bool bShotgun = GetStats().Pellets > 1;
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

	const FRLWeaponStats& Stats = GetStats();
	RLVisuals::Paint(BodyMesh, Stats.BodyColor);
	RLVisuals::Paint(BarrelMesh, Stats.BodyColor * 0.6f);
	RLVisuals::Paint(MagMesh, Stats.AccentColor);
	RLVisuals::Paint(SightMesh, Stats.AccentColor);
}

void ARLWeapon::OnRep_WeaponIndex()
{
	ApplyVisuals();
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
	const ARLCharacter* Char = GetOwnerCharacter();
	if (!Char)
	{
		return Stats.HipSpread;
	}

	const bool bAiming = Char->IsAiming();
	float Spread = bAiming ? Stats.AdsSpread : Stats.HipSpread;

	const float Speed = Char->GetVelocity().Size2D();
	const float MoveFactor = FMath::Clamp(Speed / 600.f, 0.f, 1.f);
	Spread += Stats.MovingSpreadBonus * MoveFactor * (bAiming ? 0.4f : 1.f);

	if (Char->IsAirborne())
	{
		Spread += Stats.AirSpreadBonus;
	}
	else if (Char->bIsCrouched && !Char->IsSliding())
	{
		Spread *= 0.8f;
	}

	return Spread + Bloom;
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
		StopFire();
		StartReload();
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastFireTime < GetFireInterval() - 0.005f)
	{
		return;
	}
	LastFireTime = Now;

	const FRLWeaponStats& Stats = GetStats();
	FVector EyeLocation;
	FRotator EyeRotation;
	Char->GetAimPoint(EyeLocation, EyeRotation);

	const float SpreadRad = FMath::DegreesToRadians(GetCurrentSpread());
	const FVector Aim = EyeRotation.Vector();
	const FVector MuzzleLocation = Muzzle->GetComponentLocation();

	TArray<FVector_NetQuantizeNormal> Directions;
	for (int32 i = 0; i < FMath::Max(1, Stats.Pellets); ++i)
	{
		const FVector Dir = SpreadRad > 0.f ? FMath::VRandCone(Aim, SpreadRad) : Aim;
		Directions.Add(Dir);

		FHitResult Hit;
		const bool bHit = TraceShot(EyeLocation, Dir, Hit);
		ARLShotFx::SpawnShot(GetWorld(), MuzzleLocation, Hit.ImpactPoint, bHit, Stats.AccentColor);
	}

	if (!HasAuthority())
	{
		Ammo = FMath::Max(0, Ammo - 1);
	}
	Bloom = FMath::Min(Stats.BloomMax, Bloom + Stats.BloomPerShot);

	const float YawKick = FMath::FRandRange(-Stats.RecoilYaw, Stats.RecoilYaw);
	Char->AddRecoil(Stats.RecoilPitch * (Char->IsAiming() ? 0.7f : 1.f), YawKick);
	Char->OnWeaponFired();

	ServerFire(EyeLocation, Directions);

	if (!Stats.bAutomatic)
	{
		StopFire();
	}
}

void ARLWeapon::ServerFire_Implementation(FVector_NetQuantize Start, const TArray<FVector_NetQuantizeNormal>& Directions)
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

	const FRLWeaponStats& Stats = GetStats();
	if (!ConsumeServerShot(GetWorld()->GetTimeSeconds()))
	{
		RejectShot();
		return;
	}
	Ammo = FMath::Max(0, Ammo - 1);

	FVector ServerEye;
	FRotator ServerAim;
	Char->GetAimPoint(ServerEye, ServerAim);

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
	const FVector ServerAimDir = ServerAim.Vector();
	const float MaxAngleCos = FMath::Cos(FMath::DegreesToRadians(25.f));

	struct FPendingHit
	{
		float Damage = 0.f;
		bool bHead = false;
		FVector Location = FVector::ZeroVector;
	};
	TMap<AActor*, FPendingHit> HitsByActor;

	TArray<FVector_NetQuantize> Ends;
	TArray<bool> Impacts;
	const int32 NumShots = FMath::Min(Directions.Num(), FMath::Max(1, Stats.Pellets));
	for (int32 i = 0; i < NumShots; ++i)
	{
		const FVector Dir = FVector(Directions[i]).GetSafeNormal();
		if (Dir.IsNearlyZero() || FVector::DotProduct(Dir, ServerAimDir) < MaxAngleCos)
		{
			continue;
		}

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
	const ARLCharacter* Char = GetOwnerCharacter();
	if (Char && Char->IsLocallyControlled())
	{
		return; // El tirador ya dibujo sus propios efectos.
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
	StopFire();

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

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastFireTime > GetFireInterval() * 1.5f)
	{
		Bloom = FMath::FInterpConstantTo(Bloom, 0.f, DeltaSeconds, GetStats().BloomRecovery);
	}
}

void ARLWeapon::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARLWeapon, WeaponIndex);
	DOREPLIFETIME(ARLWeapon, Ammo);
	DOREPLIFETIME(ARLWeapon, Reserve);
	DOREPLIFETIME(ARLWeapon, bReloading);
}
