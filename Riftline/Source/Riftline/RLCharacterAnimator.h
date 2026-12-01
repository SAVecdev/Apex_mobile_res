#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RLCharacterAnimator.generated.h"

class ARLCharacter;
class UAnimSequence;

enum class ERLCharacterAnimation : uint8
{
	Idle,
	Aim,
	Walk,
	Run,
	Jump,
	Fall,
	Climb,
	Crouch,
	CrouchMove,
	Slide,
	Mantle,
	Count,
	None
};

/** Reproduce la animacion de cada personaje y comparte los clips durante la partida. */
UCLASS()
class RIFTLINE_API URLCharacterAnimator : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	void Update(const ARLCharacter& Character, ERLCharacterAnimation& ActiveAnimation);

private:
	void LoadSequences();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Sequences;
};
