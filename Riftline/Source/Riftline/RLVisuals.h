#pragma once

#include "CoreMinimal.h"

class UMeshComponent;

/** Ayudas para pintar formas basicas con los materiales del proyecto (/Game/Materials). */
namespace RLVisuals
{
	/** Material opaco iluminado con el color indicado. */
	RIFTLINE_API void Paint(UMeshComponent* Mesh, const FLinearColor& Color);
	/** Material brillante sin iluminacion (trazadores, destellos). */
	RIFTLINE_API void PaintEmissive(UMeshComponent* Mesh, const FLinearColor& Color);
}
