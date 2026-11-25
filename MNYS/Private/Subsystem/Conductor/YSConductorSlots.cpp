// Fill out your copyright notice in the Description page of Project Settings.


#include "Subsystem/Conductor/YSConductorSlots.h"

#include "NavigationSystem.h"
#include "YSDeveloperSettings.h"
#include "Components/CapsuleComponent.h"
#include "Data/YSConductorTuning.h"
#include "GameFramework/Character.h"

void UYSConductorSlots::Update(TArray<FYSConductorMember>& Members, const TSet<const APawn*>& Locked, const FYSConductorFrame& Frame)
{
	if ( Frame.Tuning == nullptr )
	{
		return;
	}

	UpdateLocations(Members, Frame);

	if ( IsValid(Frame.Player) == false )
	{
		UpdateArrival(Members, Frame);
		return;
	}

	const FVector Center = Frame.Player->GetActorLocation();
	const bool bReassign = bHasReassignAnchor == false || FVector::Dist2D(ReassignAnchor, Center) > Frame.Tuning->ReassignDistance;

	if ( bReassign )
	{
		ReassignAnchor = Center;
		bHasReassignAnchor = true;
	}

	for ( FYSConductorMember& Member : Members )
	{
		if ( Locked.Contains(Member.Pawn.Get()) )
		{
			continue;
		}

		const bool bSlotClosed = Slots.IsValidIndex(Member.SlotIndex) && Slots[Member.SlotIndex].bOpen == false;

		if ( bReassign || bSlotClosed )
		{
			Release(Member);
		}
	}

	TArray<FYSConductorMember*> ByDistance;
	int32 UsedWeight = 0;

	for ( FYSConductorMember& Member : Members )
	{
		ByDistance.Add(&Member);
		UsedWeight += Member.SlotIndex != INDEX_NONE ? Member.Weight : 0;
	}

	ByDistance.Sort([Center](const FYSConductorMember& A, const FYSConductorMember& B)
	{
		return FVector::DistSquared2D(A.Pawn->GetActorLocation(), Center) < FVector::DistSquared2D(B.Pawn->GetActorLocation(), Center);
	});

	for ( FYSConductorMember* Member : ByDistance )
	{
		if ( Member->SlotIndex != INDEX_NONE )
		{
			continue;
		}

		Assign(*Member, UsedWeight, Frame.Tuning->SlotCapacity);
		UsedWeight += Member->SlotIndex != INDEX_NONE ? Member->Weight : 0;
	}

	UpdateArrival(Members, Frame);
}

void UYSConductorSlots::Release(FYSConductorMember& Member)
{
	for ( FYSConductorSlot& Slot : Slots )
	{
		if ( Slot.Occupant == Member.Pawn )
		{
			Slot.Occupant.Reset();
		}
	}

	Member.SlotIndex = INDEX_NONE;
	Member.ArrivedTime = -1.f;
}

bool UYSConductorSlots::GetWaitLocation(const FYSConductorMember& Member, const APawn* Player, float OuterBandRadius, FVector& OutLocation) const
{
	const APawn* Pawn = Member.Pawn.Get();

	if ( IsValid(Pawn) == false || IsValid(Player) == false )
	{
		return false;
	}

	if ( Slots.IsValidIndex(Member.SlotIndex) )
	{
		OutLocation = Slots[Member.SlotIndex].Location;
		return true;
	}

	const FVector Center = Player->GetActorLocation();
	const FVector Direction = (Pawn->GetActorLocation() - Center).GetSafeNormal2D();
	OutLocation = Center + (Direction.IsNearlyZero() ? FVector::ForwardVector : Direction) * OuterBandRadius;
	return false;
}

int32 UYSConductorSlots::ComputeWeight(const APawn* Pawn, int32 WeightOverride, const UYSConductorTuning& Tuning)
{
	const ACharacter* Character = Cast<ACharacter>(Pawn);

	if ( WeightOverride > 0 )
	{
		return WeightOverride;
	}

	if ( IsValid(Character) == false || IsValid(Character->GetCapsuleComponent()) == false )
	{
		return 1;
	}

	// 캡슐 지름이 대기 자리 사이 호 길이 몇 개를 덮는가.
	const float ArcLength = 2.f * UE_PI * Tuning.SlotRadius / FMath::Max(Tuning.SlotCount, 1);
	const float Diameter = Character->GetCapsuleComponent()->GetScaledCapsuleRadius() * 2.f;
	return FMath::Clamp(FMath::CeilToInt(Diameter / FMath::Max(ArcLength, 1.f)), 1, FMath::Max(Tuning.SlotCount, 1));
}

void UYSConductorSlots::UpdateLocations(TArray<FYSConductorMember>& Members, const FYSConductorFrame& Frame)
{
	if ( Slots.Num() != Frame.Tuning->SlotCount )
	{
		for ( FYSConductorMember& Member : Members )
		{
			Release(Member);
		}

		Slots.SetNum(Frame.Tuning->SlotCount);
	}

	if ( IsValid(Frame.Player) == false )
	{
		for ( FYSConductorSlot& Slot : Slots )
		{
			Slot.bOpen = false;
		}

		return;
	}

	const FVector Center = Frame.Player->GetActorLocation();
	const UNavigationSystemV1* NavSystem = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const FVector ProjectExtent(0.f, 0.f, GetDefault<UYSDeveloperSettings>()->NavProjectionMaxHeight);

	for ( int32 Index = 0; Index < Slots.Num(); ++Index )
	{
		const float Angle = 2.f * UE_PI * Index / Slots.Num();
		const FVector Desired = Center + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Frame.Tuning->SlotRadius;

		FNavLocation Projected;
		FYSConductorSlot& Slot = Slots[Index];
		Slot.bOpen = NavSystem != nullptr && NavSystem->ProjectPointToNavigation(Desired, Projected, ProjectExtent);
		Slot.Location = Slot.bOpen ? Projected.Location : Desired;
	}
}

void UYSConductorSlots::UpdateArrival(TArray<FYSConductorMember>& Members, const FYSConductorFrame& Frame)
{
	for ( FYSConductorMember& Member : Members )
	{
		const bool bArrived = Slots.IsValidIndex(Member.SlotIndex)
			&& FVector::Dist2D(Member.Pawn->GetActorLocation(), Slots[Member.SlotIndex].Location) <= Frame.Tuning->ArriveDistance;

		if ( bArrived == false )
		{
			Member.ArrivedTime = -1.f;
			continue;
		}

		if ( Member.IsWaiting() == false )
		{
			Member.ArrivedTime = Frame.Now;
		}
	}
}

void UYSConductorSlots::Assign(FYSConductorMember& Member, int32 UsedWeight, int32 Capacity)
{
	const int32 SlotCount = Slots.Num();
	const int32 Weight = FMath::Clamp(Member.Weight, 1, FMath::Max(SlotCount, 1));
	const APawn* Pawn = Member.Pawn.Get();

	if ( IsValid(Pawn) == false || SlotCount == 0 || UsedWeight + Weight > Capacity )
	{
		return;
	}

	int32 BestStart = INDEX_NONE;
	float BestDistance = TNumericLimits<float>::Max();

	for ( int32 Start = 0; Start < SlotCount; ++Start )
	{
		bool bFree = true;

		for ( int32 Offset = 0; Offset < Weight && bFree; ++Offset )
		{
			const FYSConductorSlot& Slot = Slots[(Start + Offset) % SlotCount];
			bFree = Slot.bOpen && Slot.Occupant.IsValid() == false;
		}

		const float Distance = FVector::DistSquared2D(Pawn->GetActorLocation(), Slots[Start].Location);

		if ( bFree && Distance < BestDistance )
		{
			BestStart = Start;
			BestDistance = Distance;
		}
	}

	if ( BestStart == INDEX_NONE )
	{
		return;
	}

	for ( int32 Offset = 0; Offset < Weight; ++Offset )
	{
		Slots[(BestStart + Offset) % SlotCount].Occupant = Member.Pawn;
	}

	Member.SlotIndex = BestStart;
	Member.ArrivedTime = -1.f;
}
