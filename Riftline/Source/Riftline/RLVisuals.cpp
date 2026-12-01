#include "RLVisuals.h"

#include "Riftline.h"

#include "Components/MeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	UMaterialInterface* LoadBase(const TCHAR* Path)
	{
		UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Path);
		if (!Material)
		{
			UE_LOG(LogRiftline, Warning, TEXT("No se encontro el material %s (ejecuta Scripts/build_materials.py)"), Path);
		}
		return Material;
	}

	void PaintWith(UMeshComponent* Mesh, const TCHAR* Path, const FLinearColor& Color)
	{
		if (!Mesh)
		{
			return;
		}
		UMaterialInterface* Base = LoadBase(Path);
		if (!Base)
		{
			return;
		}
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, Mesh);
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		for (int32 i = 0; i < FMath::Max(1, Mesh->GetNumMaterials()); ++i)
		{
			Mesh->SetMaterial(i, Mid);
		}
	}
}

namespace RLVisuals
{
	void Paint(UMeshComponent* Mesh, const FLinearColor& Color)
	{
		PaintWith(Mesh, TEXT("/Game/Materials/M_RLSolid.M_RLSolid"), Color);
	}

	void PaintEmissive(UMeshComponent* Mesh, const FLinearColor& Color)
	{
		PaintWith(Mesh, TEXT("/Game/Materials/M_RLEmissive.M_RLEmissive"), Color);
	}
}
