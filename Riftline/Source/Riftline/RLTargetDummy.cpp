#include "RLTargetDummy.h"

#include "RLHealthComponent.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ARLTargetDummy::ARLTargetDummy()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(true);

	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->InitCapsuleSize(34.f, 88.f);
	Capsule->SetCollisionProfileName(TEXT("Pawn"));
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	RootComponent = Capsule;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	auto SetupHitbox = [](UStaticMeshComponent* Mesh)
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	};

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	BodyMesh->SetupAttachment(Capsule);
	if (Cylinder.Succeeded())
	{
		BodyMesh->SetStaticMesh(Cylinder.Object);
	}
	BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, -16.f));
	BodyMesh->SetRelativeScale3D(FVector(0.62f, 0.62f, 1.44f));
	SetupHitbox(BodyMesh);

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	HeadMesh->SetupAttachment(Capsule);
	if (Sphere.Succeeded())
	{
		HeadMesh->SetStaticMesh(Sphere.Object);
	}
	HeadMesh->SetRelativeLocation(FVector(0.f, 0.f, 66.f));
	HeadMesh->SetRelativeScale3D(FVector(0.4f));
	HeadMesh->ComponentTags.Add(TEXT("Head"));
	SetupHitbox(HeadMesh);

	Health = CreateDefaultSubobject<URLHealthComponent>(TEXT("Health"));
}

void ARLTargetDummy::BeginPlay()
{
	Super::BeginPlay();
	Origin = GetActorLocation();

	if (UMaterialInstanceDynamic* Mid = BodyMesh->CreateAndSetMaterialInstanceDynamic(0))
	{
		Mid->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.75f, 0.72f, 0.65f));
	}
	if (UMaterialInstanceDynamic* Mid = HeadMesh->CreateAndSetMaterialInstanceDynamic(0))
	{
		Mid->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.2f, 0.15f));
	}

	if (HasAuthority())
	{
		Health->OnDeath.AddUObject(this, &ARLTargetDummy::HandleDeath);
	}
}

void ARLTargetDummy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority() && StrafeDistance > 0.f && !bDown)
	{
		StrafeTime += DeltaSeconds;
		const float Period = (StrafeDistance * 2.f) / FMath::Max(1.f, StrafeSpeed);
		const float Phase = FMath::Sin(StrafeTime * 2.f * PI / Period);
		SetActorLocation(Origin + GetActorRightVector() * Phase * StrafeDistance);
	}
}

void ARLTargetDummy::HandleDeath(AController* Killer)
{
	bDown = true;
	ApplyDownState();
	GetWorldTimerManager().SetTimer(RespawnTimer, this, &ARLTargetDummy::Revive, RespawnDelay, false);
}

void ARLTargetDummy::Revive()
{
	Health->ResetToFull();
	bDown = false;
	ApplyDownState();
}

void ARLTargetDummy::OnRep_Down()
{
	ApplyDownState();
}

void ARLTargetDummy::ApplyDownState()
{
	const ECollisionEnabled::Type Collision = bDown ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly;
	BodyMesh->SetCollisionEnabled(Collision);
	HeadMesh->SetCollisionEnabled(Collision);
	BodyMesh->SetHiddenInGame(bDown);
	HeadMesh->SetHiddenInGame(bDown);
}

void ARLTargetDummy::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARLTargetDummy, bDown);
}
