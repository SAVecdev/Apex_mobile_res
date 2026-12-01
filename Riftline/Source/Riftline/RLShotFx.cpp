#include "RLShotFx.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ARLShotFx::ARLShotFx()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	InitialLifeSpan = 0.06f;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->SetGenerateOverlapEvents(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Mesh->SetStaticMesh(Cube.Object);
	}
}

void ARLShotFx::SetupVisual(const FVector& Scale, const FLinearColor& Color)
{
	Mesh->SetWorldScale3D(Scale);
	if (UMaterialInstanceDynamic* Mid = Mesh->CreateAndSetMaterialInstanceDynamic(0))
	{
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

void ARLShotFx::SpawnShot(UWorld* World, const FVector& Start, const FVector& End, bool bImpact, const FLinearColor& Color)
{
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const FVector Delta = End - Start;
	const float Length = Delta.Size();
	if (Length > 1.f)
	{
		// El cubo basico mide 100 uu: se escala a lo largo del eje X.
		const FVector Mid = Start + Delta * 0.5f;
		if (ARLShotFx* Tracer = World->SpawnActor<ARLShotFx>(Mid, Delta.Rotation(), Params))
		{
			Tracer->SetupVisual(FVector(Length / 100.f, 0.012f, 0.012f), Color);
		}
	}

	if (bImpact)
	{
		if (ARLShotFx* Spark = World->SpawnActor<ARLShotFx>(End, FRotator::ZeroRotator, Params))
		{
			Spark->SetupVisual(FVector(0.08f), FLinearColor(1.f, 0.85f, 0.4f));
			Spark->SetLifeSpan(0.1f);
		}
	}
}
