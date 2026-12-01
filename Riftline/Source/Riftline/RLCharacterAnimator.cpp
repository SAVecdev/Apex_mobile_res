#include "RLCharacterAnimator.h"

#include "RLCharacter.h"
#include "RLCharacterMovementComponent.h"

#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	constexpr double RecentShotDuration = 0.25;

	ERLCharacterAnimation SelectAnimation(const ARLCharacter& Character,
		const URLCharacterMovementComponent& Movement, const FVector& Velocity, float Speed2D)
	{
		if (Movement.IsMantling())
		{
			return ERLCharacterAnimation::Mantle;
		}
		if (Movement.IsClimbing())
		{
			return ERLCharacterAnimation::Climb;
		}

		// Los proxies pueden no tener el estado de deslizamiento que predice el propietario.
		const bool bProxySlide = Character.GetLocalRole() == ROLE_SimulatedProxy
			&& Character.bIsCrouched && Speed2D > 450.f;
		if (Movement.IsSliding() || bProxySlide)
		{
			return ERLCharacterAnimation::Slide;
		}
		if (Movement.IsFalling())
		{
			return Velocity.Z > 0.0 ? ERLCharacterAnimation::Jump : ERLCharacterAnimation::Fall;
		}
		if (Character.bIsCrouched)
		{
			return Speed2D > 30.f ? ERLCharacterAnimation::CrouchMove : ERLCharacterAnimation::Crouch;
		}
		if (Speed2D > 500.f)
		{
			return ERLCharacterAnimation::Run;
		}
		if (Speed2D > 30.f)
		{
			return ERLCharacterAnimation::Walk;
		}

		const double SinceShot = Character.GetWorld()->GetTimeSeconds() - Character.GetLastShotTime();
		return Character.IsAiming() || SinceShot < RecentShotDuration
			? ERLCharacterAnimation::Aim : ERLCharacterAnimation::Idle;
	}
}

void URLCharacterAnimator::LoadSequences()
{
	if (!Sequences.IsEmpty())
	{
		return;
	}

	// Las rutas siguen el orden de ERLCharacterAnimation.
	static constexpr const TCHAR* Paths[] =
	{
		TEXT("/Game/Models/SK_RecruitAnimated/SK_RecruitAnimatedidle_001.SK_RecruitAnimatedidle_001"),
		TEXT("/Game/Models/SK_RecruitAnimated/SK_RecruitAnimatedThe_character_stands_in_a_combat_stance_holding_an_assault_rifl.SK_RecruitAnimatedThe_character_stands_in_a_combat_stance_holding_an_assault_rifl"),
		TEXT("/Game/Models/SK_RecruitAnimated/SK_RecruitAnimatedwalk_001.SK_RecruitAnimatedwalk_001"),
		TEXT("/Game/Models/SK_RecruitAnimated/SK_RecruitAnimatedrun_001.SK_RecruitAnimatedrun_001"),
		TEXT("/Game/Models/SK_RecruitAnimated/SK_RecruitAnimatedjump_001.SK_RecruitAnimatedjump_001"),
		TEXT("/Game/Models/SK_RecruitAnimated/SK_RecruitAnimatedfall_001.SK_RecruitAnimatedfall_001"),
		TEXT("/Game/Models/SK_RecruitAnimated/SK_RecruitAnimatedclimb_001.SK_RecruitAnimatedclimb_001"),
		nullptr, // Crouch usa el mismo clip que CrouchMove.
		TEXT("/Game/Models/SK_RecruitAnimated/SK_RecruitAnimatedThe_character_walks_forward_slowly_in_a_low_crouched_stance__kn.SK_RecruitAnimatedThe_character_walks_forward_slowly_in_a_low_crouched_stance__kn"),
		TEXT("/Game/Models/SK_RecruitAnimated/SK_RecruitAnimatedThe_character_performs_a_fast_feet-first_slide_on_the_ground__o.SK_RecruitAnimatedThe_character_performs_a_fast_feet-first_slide_on_the_ground__o"),
		TEXT("/Game/Models/SK_RecruitAnimated/SK_RecruitAnimatedThe_character_grabs_a_chest-high_ledge_in_front_with_both_hands.SK_RecruitAnimatedThe_character_grabs_a_chest-high_ledge_in_front_with_both_hands")
	};
	static_assert(UE_ARRAY_COUNT(Paths) == static_cast<int32>(ERLCharacterAnimation::Count));

	Sequences.Reserve(UE_ARRAY_COUNT(Paths));
	for (const TCHAR* Path : Paths)
	{
		Sequences.Add(Path ? LoadObject<UAnimSequence>(nullptr, Path) : nullptr);
	}
}

void URLCharacterAnimator::Update(const ARLCharacter& Character, ERLCharacterAnimation& ActiveAnimation)
{
	USkeletalMeshComponent* Mesh = Character.GetMesh();
	const URLCharacterMovementComponent* Movement = Character.GetRLMovement();
	if (!Mesh || !Mesh->GetSkeletalMeshAsset() || !Movement)
	{
		return;
	}

	const FVector Velocity = Character.GetVelocity();
	const float Speed2D = Velocity.Size2D();
	const ERLCharacterAnimation NextAnimation = SelectAnimation(Character, *Movement, Velocity, Speed2D);
	const bool bAnimationChanged = NextAnimation != ActiveAnimation;
	if (bAnimationChanged)
	{
		LoadSequences();
		const ERLCharacterAnimation Clip = NextAnimation == ERLCharacterAnimation::Crouch
			? ERLCharacterAnimation::CrouchMove : NextAnimation;
		UAnimSequence* Sequence = Sequences[static_cast<int32>(Clip)].Get();
		if (!Sequence)
		{
			Sequence = Sequences[static_cast<int32>(ERLCharacterAnimation::Idle)].Get();
		}

		ActiveAnimation = NextAnimation;
		if (!Sequence)
		{
			Mesh->Stop();
			return;
		}

		const bool bLoop = NextAnimation != ERLCharacterAnimation::Jump
			&& NextAnimation != ERLCharacterAnimation::Mantle
			&& NextAnimation != ERLCharacterAnimation::Slide;
		// PlayAnimation selecciona AnimationSingleNode.
		Mesh->PlayAnimation(Sequence, bLoop);
	}

	float ReferenceSpeed = 0.f;
	switch (NextAnimation)
	{
	case ERLCharacterAnimation::Walk:
		ReferenceSpeed = 180.f;
		break;
	case ERLCharacterAnimation::Run:
		ReferenceSpeed = 600.f;
		break;
	case ERLCharacterAnimation::CrouchMove:
		ReferenceSpeed = 150.f;
		break;
	default:
		break;
	}

	if (ReferenceSpeed > 0.f)
	{
		Mesh->SetPlayRate(FMath::Clamp(Speed2D / ReferenceSpeed, 0.5f, 1.6f));
	}
	else if (bAnimationChanged)
	{
		Mesh->SetPlayRate(NextAnimation == ERLCharacterAnimation::Crouch ? 0.f : 1.f);
	}
}
