// Fill out your copyright notice in the Description page of Project Settings.


#include "Subsystem/Conductor/YSConductorAttention.h"

#include "Data/YSConductorTuning.h"
#include "GameFramework/PlayerController.h"

void UYSConductorAttention::Update(TArray<FYSConductorMember>& Members, const FYSConductorFrame& Frame) const
{
	const UYSConductorTuning* Tuning = Frame.Tuning;
	const APlayerController* Controller = Frame.Controller;

	if ( Tuning == nullptr )
	{
		return;
	}

	int32 ViewportWidth = 0;
	int32 ViewportHeight = 0;

	if ( IsValid(Controller) )
	{
		Controller->GetViewportSize(ViewportWidth, ViewportHeight);
	}

	const FVector2D ScreenCenter(ViewportWidth * 0.5f, ViewportHeight * 0.5f);
	const float HalfDiagonal = FMath::Max(ScreenCenter.Size(), 1.f);

	for ( FYSConductorMember& Member : Members )
	{
		const APawn* Pawn = Member.Pawn.Get();

		FVector2D ScreenLocation = FVector2D::ZeroVector;
		const bool bProjected = IsValid(Controller) && Controller->ProjectWorldLocationToScreen(Pawn->GetActorLocation(), ScreenLocation, true);

		Member.bOnScreen = bProjected
			&& ScreenLocation.X >= 0.f && ScreenLocation.X <= ViewportWidth
			&& ScreenLocation.Y >= 0.f && ScreenLocation.Y <= ViewportHeight;

		if ( Frame.CurrentTarget == Pawn )
		{
			Member.LastTargetedTime = Frame.Now;
		}

		const bool bPlayerInRange = IsValid(Frame.Player)
			&& FVector::Dist2D(Frame.Player->GetActorLocation(), Pawn->GetActorLocation()) <= Tuning->Opening.LingerDistance;

		if ( bPlayerInRange == false )
		{
			Member.PlayerInRangeSince = -1.f;
		}
		else if ( Member.PlayerInRangeSince < 0.f )
		{
			Member.PlayerInRangeSince = Frame.Now;
		}

		const float Centered = Member.bOnScreen ? 1.f - FVector2D::Distance(ScreenLocation, ScreenCenter) / HalfDiagonal : 0.f;
		const float Hit = 1.f - (Frame.Now - Member.LastHitTime) / Tuning->AttentionFallTime;

		float Goal = FMath::Max(Centered * Tuning->ScreenCenterAttentionMax, FMath::Clamp(Hit, 0.f, 1.f));

		if ( Frame.CurrentTarget == Pawn || Frame.LockedTarget == Pawn )
		{
			Goal = 1.f;
		}

		if ( Goal > Member.Attention )
		{
			Member.Attention = FMath::Min(Goal, Member.Attention + Frame.DeltaTime / Tuning->AttentionRiseTime);
			continue;
		}

		Member.Attention = FMath::Max(Goal, Member.Attention - Frame.DeltaTime / Tuning->AttentionFallTime);
	}
}
